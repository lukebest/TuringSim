#ifndef MEMSIM_API_INTERLEAVE_H
#define MEMSIM_API_INTERLEAVE_H

// Address interleaving shared by every node (docs/external_impl/08_interleaving.md).
//
// One Interleaver per simulation; cores, COCs, HHAs, L2Buffers and HBM
// channels all call it (doc 2.3: one implementation, no per-node copies of
// the bit tricks), so one PA yields the same IDs everywhere. Two serial
// levels (doc 2.2):
//   daw(pa)     DAW: home HHA, its DMC/pipe, COC local pipe / bank, 3DIO port
//   hhaPipe(pa) / hhaLocal(pa) / l2Ram(pa) / l2Bank(...) / dramAddr(pa)
//               inside the HHA: protocol queue = DMC channel, L2 instance
//               de-interleave and bank, channel-local DRAM address
// The functions are pure and thread-safe; distribution statistics are kept
// by the caller in IntlvCounters (IntlvPerf, doc 5.1).
//
// Not modelled (doc scope notes): L3TAG CQ / HHA_host (not on the AI Core
// path, 2.2), asymmetric / D2D RM banks (off in the reference, 3.8), BIU /
// MTE granularity (no effect on PA -> HHA, 3.11), DAW mode 2 (its zhuque
// matrix is not given by the doc), COC set / bank / channel (the COC model
// has no tag cache or SNP channel), address-based 3DIO selection (fabric
// routing ignores addresses).
#include "fabric/Stats.h"
#include "memsim/api/MemParams.h"
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace memsim {

class InterleaveConfig;

// PA with the interleave over `ways` removed: ((pa >> log) / ways << log) |
// offset (TL2Txn.cpp:37-44). ways <= 1 leaves pa unchanged.
inline std::uint64_t deinterleaveAddr(std::uint64_t pa, std::uint64_t ways, int log) {
    if (ways <= 1) return pa;
    const std::uint64_t mask = (std::uint64_t(1) << log) - 1;
    return ((pa >> log) / ways << log) | (pa & mask);
}

// getV200InterleaveInfo outputs (doc 3.1 / 3.4).
struct DawResult {
    int haId = 0;            // home HHA (index into the sorted HA ports)
    int haPipId = 0;         // DMC / pipe the DAW picks (symIdDMC)
    int dmcChannel = 0;      // global DMC channel (haId * dmcPerHha + symIdDMC)
    std::uint64_t perm = 0;  // permuted address (mode 4)
    int symIdDMC = 0, symIdBA = 0, asymId = 0;
    int partitionId = 0;     // HA partition (0..15)
    int cobSuperPipeId = 0;  // COC super pipe (0..7)
    int cobRingPortIdx = 0;  // COC ring port index (0..15)
    int ioPortId = 0;        // 3DIO IO port (0..1)
    int cobLocalPipeId = 0;  // COC local pipe (0..3)
    int cobLocalBankId = 0;  // DAW bank group (not the COC's internal bank, doc 3.9)
    int cocLocalSetId = 0;   // COC local set (0..63)
    int hhaBank = 0;         // HHA peekAddrBank (0..7)
    int l3tCqId = 0;         // L3T SelectCQ mode 1 (0..3)
};

class Interleaver {
  public:
    // `hhaNum` = number of HA ports of the topology.
    Interleaver(const MemParams &params, int hhaNum);
    ~Interleaver();
    Interleaver(const Interleaver &) = delete;
    Interleaver &operator=(const Interleaver &) = delete;

    int hhaNum() const { return hhaNum_; }
    int intlvLog() const { return intlvLog_; }
    std::uint64_t granule() const { return std::uint64_t(1) << intlvLog_; }
    int mode() const;
    int memDieNum() const;
    // True when the top-die 3DIO link comes from the partition butterfly.
    bool top3dioRoute() const;
    // Largest cobLocalPipeId daw() can return (COC lanes must exceed it).
    int maxCobLocalPipeId() const;
    const InterleaveConfig &config() const { return *cfg_; }

    // COC REQ-over-SNP channel selector (doc 08 §3.9): a[bit] ^ a[bit+stride] ^ ...
    static int cocChannelBit(std::uint64_t pa, int channelIntlvBit = 10, int xorLoopCnt = 3, int stride = 5) {
        int ch = 0;
        for (int i = 0; i < xorLoopCnt; ++i) ch ^= static_cast<int>((pa >> (channelIntlvBit + i * stride)) & 1ULL);
        return ch;
    }

    // DAW, group A 3DIO view. Throws std::out_of_range for an address outside
    // the MSD window(s).
    DawResult daw(std::uint64_t pa) const;
    // Same IDs, with the top-die 3DIO view. When top_3dio_route is set and
    // topDie is in top_3dio_group_b_dies, cobSuperPipeId / ioPortId /
    // cobRingPortIdx / cobLocalPipeId follow the mirrored butterfly. Other
    // fields, and every group A die, match daw(pa).
    DawResult daw(std::uint64_t pa, int topDie) const;

    // Linearizes `pa` using chip_addr_offset and the matching MSD window.
    std::uint64_t linearize(std::uint64_t pa) const;

    // Optional external 188-HA tables (empty when not configured via ha_table_file).
    const std::vector<std::uint32_t> &die7ProxyForDie0Ha() const;
    const std::vector<std::uint32_t> &haPortsDie0() const;
    const std::vector<std::uint32_t> &haPortsDie1() const;

    // Bit-exact L2Buf peekAddrBank (09 §6.2, TL2Buf.cpp:2472-2505).
    static int peekAddrBank(std::uint64_t addr) {
        const std::uint64_t x = ((addr >> 10) << 3) | ((addr >> 6) & 0x7ULL);
        const int pq = static_cast<int>((addr >> 9) & 1ULL);
        int b0 = 0, b1 = 0;
        for (int i = 0; i <= 10; i += 2) b0 ^= static_cast<int>((x >> i) & 1ULL);
        for (int i = 1; i <= 11; i += 2) b1 ^= static_cast<int>((x >> i) & 1ULL);
        return (pq << 2) | (b0 | (b1 << 1));
    }

    // HHA protocol queue (= DMC channel, 1:1 in the reference): (pa>>9) % pipes
    // (hha_manage_l2_txn.cpp:149-160).
    int hhaPipe(std::uint64_t pa, int pipes) const {
        return static_cast<int>((linearize(pa) >> intlvLog_) % static_cast<std::uint64_t>(pipes));
    }
    // PA with the interleave over `ways` removed: ((pa>>9)/ways<<9) | offset.
    std::uint64_t deinterleave(std::uint64_t pa, std::uint64_t ways) const {
        return deinterleaveAddr(linearize(pa), ways, intlvLog_);
    }
    // HHA-local address (one HHA of hhaNum): index of the L2 tag / directory.
    std::uint64_t hhaLocal(std::uint64_t pa) const { return deinterleave(pa, static_cast<std::uint64_t>(hhaNum_)); }
    // L2Buffer instance address m_ramAddr (TL2Txn.cpp:37-44): l2BufNum = one
    // L2Buffer per HHA (G_L2 devCnt), buffer_multiple_interleave_log_size = 0.
    std::uint64_t l2Ram(std::uint64_t pa) const { return deinterleave(pa, static_cast<std::uint64_t>(hhaNum_)); }
    // L2Buffer bank (TL2Txn.cpp:108-121): X = ram >> bankLog, bank interleave
    // X ^ X / phyBanks, else the plain slice.
    static int l2Bank(std::uint64_t ram, int bankLog, int phyBanks, bool interleave) {
        const std::uint64_t x = ram >> bankLog, n = static_cast<std::uint64_t>(phyBanks);
        return static_cast<int>((interleave ? x ^ (x / n) : x) % n);
    }
    // Address inside one DMC channel of an HHA with `channels` channels: the
    // HHA and channel interleave removed, so the DRAM sees contiguous rows.
    std::uint64_t dramAddr(std::uint64_t pa, int channels) const {
        return deinterleave(pa, static_cast<std::uint64_t>(hhaNum_) * static_cast<std::uint64_t>(channels));
    }

  private:
    std::unique_ptr<InterleaveConfig> cfg_;
    int hhaNum_, intlvLog_;
    std::uint64_t msdWindowBase_ = 0;
};

std::shared_ptr<const Interleaver> makeInterleaver(const MemParams &params, int hhaNum);

// IntlvPerf (doc 5.1): distribution of the DAW IDs over the requests the
// caller recorded. Cv = stddev / mean over all possible values, Imbalance =
// max / mean (1 = perfectly even).
struct IntlvCounters {
    std::int64_t calls = 0;
    std::vector<std::int64_t> haId, haPipId, ioPortId, cobLocalPipeId, cobLocalBankId;

    IntlvCounters() = default;
    explicit IntlvCounters(const Interleaver &i)
        : haId(static_cast<std::size_t>(i.hhaNum()), 0), haPipId(2, 0), ioPortId(2, 0),
          cobLocalPipeId(static_cast<std::size_t>(i.maxCobLocalPipeId() + 1), 0), cobLocalBankId(2, 0) {}

    void record(const DawResult &d) {
        auto inc = [](std::vector<std::int64_t> &h, int v) {
            if (v >= static_cast<int>(h.size())) h.resize(static_cast<std::size_t>(v) + 1, 0);
            h[static_cast<std::size_t>(v)]++;
        };
        calls++;
        inc(haId, d.haId);
        inc(haPipId, d.haPipId);
        inc(ioPortId, d.ioPortId);
        inc(cobLocalPipeId, d.cobLocalPipeId);
        inc(cobLocalBankId, d.cobLocalBankId);
    }

    struct Balance {
        double cv = 0, imbalance = 0;
        std::int64_t min = 0, max = 0;
    };
    static Balance balance(const std::vector<std::int64_t> &h) {
        Balance b;
        if (h.empty()) return b;
        double sum = 0, sq = 0;
        b.min = h[0];
        for (std::int64_t v : h) {
            sum += static_cast<double>(v);
            sq += static_cast<double>(v) * static_cast<double>(v);
            if (v < b.min) b.min = v;
            if (v > b.max) b.max = v;
        }
        const double n = static_cast<double>(h.size()), mean = sum / n;
        if (mean <= 0) return b;
        b.cv = std::sqrt(std::max(0.0, sq / n - mean * mean)) / mean;
        b.imbalance = static_cast<double>(b.max) / mean;
        return b;
    }

    void merge(const IntlvCounters &o) {
        auto add = [](std::vector<std::int64_t> &a, const std::vector<std::int64_t> &b) {
            if (b.size() > a.size()) a.resize(b.size(), 0);
            for (std::size_t i = 0; i < b.size(); i++) a[i] += b[i];
        };
        calls += o.calls;
        add(haId, o.haId);
        add(haPipId, o.haPipId);
        add(ioPortId, o.ioPortId);
        add(cobLocalPipeId, o.cobLocalPipeId);
        add(cobLocalBankId, o.cobLocalBankId);
    }

    void write(fabric::Stats &s, const std::string &p) const {
        s.set(p + "Calls", static_cast<double>(calls));
        auto put = [&](const std::string &name, const std::vector<std::int64_t> &h) {
            const Balance b = balance(h);
            s.set(p + name + "Cv", b.cv);
            s.set(p + name + "Imbalance", b.imbalance);
            s.set(p + name + "Min", static_cast<double>(b.min));
            s.set(p + name + "Max", static_cast<double>(b.max));
        };
        put("HaId", haId);
        put("HaPipId", haPipId);
        put("IoPortId", ioPortId);
        put("CobLocalPipeId", cobLocalPipeId);
        put("CobLocalBankId", cobLocalBankId);
    }
};

} // namespace memsim

#endif
