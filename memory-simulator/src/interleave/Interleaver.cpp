#include "memsim/api/Interleave.h"
#include "memsim/interleave/DawModes.h"
#include "memsim/interleave/InterleaveConfig.h"
#include <cstdio>
#include <stdexcept>
#include <string>

namespace memsim {

Interleaver::Interleaver(const MemParams &params, int hhaNum)
    : cfg_(std::make_unique<InterleaveConfig>(InterleaveConfig::from(params, hhaNum))), hhaNum_(hhaNum),
      intlvLog_(cfg_->intlvLog), msdWindowBase_(cfg_->msdWindowBase) {}

Interleaver::~Interleaver() = default;

int Interleaver::mode() const { return cfg_->mode; }

int Interleaver::memDieNum() const { return cfg_->memDieNum; }

bool Interleaver::top3dioRoute() const { return cfg_->top3dioRoute; }

// Every mode builds the COC local pipe from two bits ({symIdDMC&1, ioPortId}
// or symIdBA&3 or two address XORs), so it never exceeds 3.
int Interleaver::maxCobLocalPipeId() const { return 3; }

const std::vector<std::uint32_t> &Interleaver::die7ProxyForDie0Ha() const { return cfg_->die7ProxyForDie0Ha; }
const std::vector<std::uint32_t> &Interleaver::haPortsDie0() const { return cfg_->haPortsDie0; }
const std::vector<std::uint32_t> &Interleaver::haPortsDie1() const { return cfg_->haPortsDie1; }

std::uint64_t Interleaver::linearize(std::uint64_t pa) const {
    const std::uint64_t chipAddr = cfg_->chipAddrOffset ? (pa & (cfg_->chipAddrOffset - 1)) : pa;
    if (cfg_->multiWindow) {
        for (const MsdWindow &w : cfg_->msdWindows)
            if (chipAddr >= w.base && (chipAddr - w.base) < w.size) return chipAddr - w.base;
        return chipAddr;
    }
    return chipAddr >= msdWindowBase_ ? (chipAddr - msdWindowBase_) : chipAddr;
}

DawResult Interleaver::daw(std::uint64_t pa) const {
    const std::uint64_t chipAddr = cfg_->chipAddrOffset ? (pa & (cfg_->chipAddrOffset - 1)) : pa;
    std::uint64_t lin = 0;
    int lowBitsOverride = -1;
    if (cfg_->multiWindow) {
        bool matched = false;
        for (const MsdWindow &w : cfg_->msdWindows) {
            if (chipAddr >= w.base && (chipAddr - w.base) < w.size) {
                lin = chipAddr - w.base;
                lowBitsOverride = w.lowBits;
                matched = true;
                break;
            }
        }
        if (!matched) {
            char hex[32];
            std::snprintf(hex, sizeof hex, "%llx", static_cast<unsigned long long>(pa));
            throw std::out_of_range(std::string("interleaver: address 0x") + hex + " does not match any MSD window");
        }
    } else {
        if (chipAddr < cfg_->msdWindowBase) {
            char hex[32];
            std::snprintf(hex, sizeof hex, "%llx", static_cast<unsigned long long>(pa));
            throw std::out_of_range(std::string("interleaver: address 0x") + hex + " is below msd_window_base");
        }
        lin = chipAddr - cfg_->msdWindowBase;
        const int limitShift = cfg_->ipolyClip ? (cfg_->msdSizeMsb + 1) : cfg_->msdSizeMsb;
        if (limitShift < 64 && (lin >> limitShift) != 0) {
            char hex[32];
            std::snprintf(hex, sizeof hex, "%llx", static_cast<unsigned long long>(pa));
            throw std::out_of_range(std::string("interleaver: address 0x") + hex +
                                    " is outside the MSD window (msd_size_msb=" + std::to_string(cfg_->msdSizeMsb) + ")");
        }
    }
    DawResult d;
    switch (cfg_->mode) {
    case 1: d = intlv::dawMode1(*cfg_, lin); break;
    case 3: d = intlv::dawMode3(*cfg_, lin); break;
    default: d = intlv::dawMode4(*cfg_, lin, lowBitsOverride); break;
    }
    // COC local set id (0..63).
    int cocSet = 0;
    if (cfg_->cocSetMode == 5) {
        // 09_interleaving.md §5.3: 6-row matrix on A = pa >> 8 (mode 5).
        static constexpr int kCocSetRows[6][10] = {
            {0, 8, 9, 10, 15, 18, 22, 23, -1, -1},
            {1, 8, 12, 13, 14, 18, 21, -1, -1, -1},
            {2, 9, 13, 14, 15, 19, 22, -1, -1, -1},
            {4, 9, 10, 12, 13, 17, 18, 19, 20, 23},
            {5, 9, 10, 11, 15, 18, 20, 21, 22, -1},
            {6, 10, 11, 12, 16, 19, 21, 22, 23, -1},
        };
        const std::uint64_t a256 = pa >> 8;
        for (int row = 0; row < 6; ++row) {
            int v = 0;
            for (int bitIdx : kCocSetRows[row]) {
                if (bitIdx < 0) break;
                v ^= static_cast<int>((a256 >> bitIdx) & 1ULL);
            }
            cocSet |= v << row;
        }
    } else {
        for (int b = 0; b < 6; ++b) {
            const int v = static_cast<int>(((pa >> (14 + b)) ^ (pa >> (20 + b)) ^ (pa >> (26 + b))) & 1ULL);
            cocSet |= v << b;
        }
    }
    d.cocLocalSetId = cocSet;
    // HHA peekAddrBank (0..7, doc 08 §3.7): remove pipe bit (bit 9) before computing
    // X = currInterAddr >> 6 so bankLo is independent of pqId = (pa >> 9) & 1.
    const std::uint64_t pipeRemoved = (((pa >> cfg_->intlvLog) >> 1) << cfg_->intlvLog) |
                                      (pa & ((std::uint64_t(1) << cfg_->intlvLog) - 1));
    const std::uint64_t x = pipeRemoved >> 6;
    const int bankLo = static_cast<int>((x ^ (x >> 1) ^ (x >> 2) ^ (x >> 3)) & 3ULL);
    const int pqId = static_cast<int>((pa >> cfg_->intlvLog) & 1ULL);
    d.hhaBank = (pqId << 2) | bankLo;
    // L3T SelectCQ mode 1 (0..3, doc 08 §3.10): even/odd bit parity over pa[47:7].
    int evenP = 0, oddP = 0;
    for (int b = 7; b < 48; b += 2) evenP ^= static_cast<int>((pa >> b) & 1ULL);
    for (int b = 8; b < 48; b += 2) oddP ^= static_cast<int>((pa >> b) & 1ULL);
    d.l3tCqId = (evenP << 1) | oddP;
    return d;
}

DawResult Interleaver::daw(std::uint64_t pa, int topDie) const {
    DawResult d = daw(pa);
    // Mode 1 picks the 3DIO port from address XORs, not from the partition butterfly.
    if (!cfg_->top3dioRoute || cfg_->mode == 1) return d;
    bool remapped = false;
    if (cfg_->memDieNum == 2 && !cfg_->remotePairedHaId.empty() && d.haId >= 0 &&
        d.haId < static_cast<int>(cfg_->remotePairedHaId.size())) {
        const int perDie = cfg_->hhaNum / 2;
        const int homeMemDie = d.haId < perDie ? 0 : 1;
        const int topDomain = topDie >= 8 ? 1 : 0; // domain 0: top 1..6 <-> die 0, domain 1: top 8..13 <-> die 7
        if (topDomain != homeMemDie) {
            const int localHa = cfg_->remotePairedHaId[static_cast<std::size_t>(d.haId)];
            if (localHa >= 0 && !cfg_->haToPartition.empty() &&
                localHa < static_cast<int>(cfg_->haToPartition.size())) {
                d.partitionId = cfg_->haToPartition[static_cast<std::size_t>(localHa)];
                remapped = true;
            }
        }
    }
    bool groupB = false;
    for (int die : cfg_->top3dioGroupBDies)
        if (die == topDie) {
            groupB = true;
            break;
        }
    if (!groupB && !remapped) return d;
    intlv::applyTop3dio(*cfg_, d, groupB);
    return d;
}

std::shared_ptr<const Interleaver> makeInterleaver(const MemParams &params, int hhaNum) {
    return std::make_shared<const Interleaver>(params, hhaNum);
}

} // namespace memsim
