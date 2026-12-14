#include "memsim/interleave/InterleaveConfig.h"
#include <cmath>
#include <filesystem>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace memsim {

namespace {

const std::string kRowPrefix = "ipoly_bit_config_";

const std::set<std::string> kKeys = {
    "interleave_log_size", "hha_intlv_mode", "hha_intlv_mod_bits", "zhuque_en", "cob_intlv_vh_seperate",
    "HApartitionNum", "mem_die_num", "port_partition_map", "top_3dio_route", "top_3dio_group_b_dies",
    "ipoly_clip", "coc_set_interleave_mode",
    "chip_addr_offset", "msd_size_msb", "msd_window_cnt", "msd_window_base", "msd_window_size",
    "dmc_per_hha", "intlv_seed", "ha_table_file",
};
// Parsed but unused by TDaw (doc 3.2): accepted, ignored.
const std::set<std::string> kInformational = {"hha_intlv_hash_opt"};

// daw.cfg ipoly_bit_config, parameter_AI_top/daw.cfg:29-50 == parameter_AI_bottom/daw.cfg:16-37 (doc 3.4).
const std::vector<std::vector<int>> kDv200Rows = {
    {0, 8, 12, 13, 14, 18, 21, 23},
    {1, 9, 13, 14, 15, 19, 22},
    {2, 8, 10, 12, 13, 15, 16, 18, 20, 21},
    {3, 8, 9, 11, 12, 16, 17, 18, 19, 22, 23},
    {4, 8, 9, 10, 14, 17, 19, 20, 21},
    {5, 9, 10, 11, 15, 18, 20, 21, 22},
    {6, 10, 11, 12, 16, 19, 21, 22, 23},
    {7, 11, 12, 13, 17, 20, 22, 23},
};

int intOf(const MemParams &p, const std::string &k, int def, int lo, int hi) {
    const double v = p.num(k, def);
    if (v < lo || v > hi || v != std::floor(v))
        throw std::runtime_error("daw param '" + k + "' must be an integer in [" + std::to_string(lo) + ", " +
                                 std::to_string(hi) + "]");
    return static_cast<int>(v);
}

std::uint64_t parseUint64(const std::string &k, const std::string &s) {
    std::size_t used = 0;
    unsigned long long v = 0;
    try {
        if (s.empty() || s[0] == '-') throw std::invalid_argument(s);
        v = std::stoull(s, &used, 0);
    } catch (const std::exception &) {
        used = 0;
    }
    if (used != s.size()) throw std::runtime_error("daw param '" + k + "' must be an unsigned integer: " + s);
    return static_cast<std::uint64_t>(v);
}

std::uint64_t uint64Of(const MemParams &p, const std::string &k, std::uint64_t def) {
    const std::string s = p.str(k, "");
    if (s.empty()) return def;
    return parseUint64(k, s);
}

std::vector<std::uint64_t> uint64ListOf(const MemParams &p, const std::string &k) {
    const std::string text = p.str(k, "");
    if (text.empty()) return {};
    std::vector<std::uint64_t> out;
    std::istringstream in(text);
    std::string tok;
    while (std::getline(in, tok, ',')) out.push_back(parseUint64(k, tok));
    return out;
}

std::vector<int> intListOf(const MemParams &p, const std::string &k) {
    const std::string text = p.str(k, "");
    if (text.empty()) return {};
    std::vector<int> out;
    std::istringstream in(text);
    std::string tok;
    while (std::getline(in, tok, ',')) {
        std::size_t used = 0;
        int v = 0;
        try {
            v = std::stoi(tok, &used, 0);
        } catch (const std::exception &) {
            used = 0;
        }
        if (used != tok.size()) throw std::runtime_error("daw table '" + k + "' must be an integer list: " + tok);
        out.push_back(v);
    }
    return out;
}

int msbOf(std::uint64_t v) {
    int b = 0;
    while (v >>= 1) b++;
    return b;
}

void buildRemotePairedHaIds(InterleaveConfig &c) {
    if (c.memDieNum != 2 || c.hhaNum <= 0) return;
    const int perDie = c.hhaNum / 2;
    if (perDie <= 0) return;
    static constexpr std::uint32_t kDie7ProxyForDie0Ha[94] = {
        0x25d, 0x258, 0x257, 0x23c, 0x25b, 0x248, 0x25f, 0x25e, 0x259, 0x25c, 0x256, 0x25a, 0x251, 0x24d,
        0x252, 0x250, 0x24f, 0x249, 0x253, 0x22b, 0x24c, 0x24a, 0x24e, 0x24b, 0x245, 0x241, 0x244, 0x23e,
        0x243, 0x230, 0x247, 0x23f, 0x246, 0x23d, 0x240, 0x242, 0x235, 0x234, 0x239, 0x238, 0x236, 0x231,
        0x23b, 0x23a, 0x233, 0x212, 0x232, 0x237, 0x229, 0x228, 0x227, 0x224, 0x225, 0x22c, 0x22d, 0x22e,
        0x22f, 0x226, 0x22a, 0x21e, 0x21d, 0x203, 0x21c, 0x219, 0x223, 0x222, 0x21b, 0x221, 0x21a, 0x220,
        0x218, 0x21f, 0x211, 0x20f, 0x217, 0x20c, 0x214, 0x216, 0x210, 0x215, 0x20e, 0x20d, 0x213, 0x206,
        0x205, 0x20b, 0x208, 0x200, 0x20a, 0x204, 0x209, 0x201, 0x202, 0x207};
    const std::vector<std::uint32_t> *proxy = nullptr;
    std::vector<std::uint32_t> fallbackProxy;
    if (static_cast<int>(c.die7ProxyForDie0Ha.size()) == perDie) {
        proxy = &c.die7ProxyForDie0Ha;
    } else if (c.usePortPartitionMap && c.hhaNum == 188 && c.die7ProxyForDie0Ha.empty()) {
        fallbackProxy.assign(std::begin(kDie7ProxyForDie0Ha), std::end(kDie7ProxyForDie0Ha));
        proxy = &fallbackProxy;
    } else {
        return;
    }
    std::vector<std::uint32_t> ports1;
    if (static_cast<int>(c.haPortsDie1.size()) == perDie) {
        ports1 = c.haPortsDie1;
    } else if (c.usePortPartitionMap && c.hhaNum == 188 && c.haPortsDie1.empty()) {
        ports1.reserve(94);
        for (std::uint32_t p = 0x200u; p <= 0x25fu; ++p)
            if (p != 0x254u && p != 0x255u) ports1.push_back(p);
    } else {
        return;
    }
    if (c.usePortPartitionMap && c.hhaNum == 188 && c.haToPartition.empty()) {
        c.haToPartition.resize(188);
        for (int i = 0; i < 94; ++i) {
            const int part = static_cast<int>((ports1[static_cast<std::size_t>(i)] - 0x200u) / 6u);
            c.haToPartition[static_cast<std::size_t>(i)] = part;
            c.haToPartition[static_cast<std::size_t>(94 + i)] = part;
        }
    }
    std::unordered_map<std::uint32_t, int> portToIdx1;
    portToIdx1.reserve(static_cast<std::size_t>(perDie));
    for (int j = 0; j < perDie; ++j) {
        if (!portToIdx1.emplace(ports1[static_cast<std::size_t>(j)], j).second)
            throw std::runtime_error("daw table 'ha_ports_die1' has duplicate port");
    }
    c.remotePairedHaId.assign(static_cast<std::size_t>(c.hhaNum), -1);
    for (int i = 0; i < perDie; ++i) {
        const auto it = portToIdx1.find((*proxy)[static_cast<std::size_t>(i)]);
        if (it == portToIdx1.end())
            throw std::runtime_error("daw table 'die7_proxy_for_die0' entry not in ha_ports_die1");
        const int j = it->second;
        if (c.remotePairedHaId[static_cast<std::size_t>(perDie + j)] >= 0)
            throw std::runtime_error("daw table 'die7_proxy_for_die0' is not a bijection");
        c.remotePairedHaId[static_cast<std::size_t>(i)] = perDie + j;
        c.remotePairedHaId[static_cast<std::size_t>(perDie + j)] = i;
    }
}

void loadHaTables(InterleaveConfig &c, const MemParams &p, const std::string &rawPath) {
    std::filesystem::path fpath(rawPath);
    if (fpath.is_relative() && !p.originDir().empty()) {
        std::filesystem::path candidate = std::filesystem::path(p.originDir()) / fpath;
        if (std::filesystem::exists(candidate)) fpath = candidate;
    }
    const MemParams tbl = MemParams::load(fpath.string());
    static const std::set<std::string> kTblKeys = {
        "ha_to_partition", "ha_ports_die0", "ha_ports_die1", "die7_proxy_for_die0",
    };
    for (const auto &kv : tbl.values())
        if (!kTblKeys.count(kv.first))
            throw std::runtime_error("unknown daw table key '" + kv.first + "' in " + fpath.string());

    if (tbl.has("ha_to_partition")) {
        c.haToPartition = intListOf(tbl, "ha_to_partition");
        if (static_cast<int>(c.haToPartition.size()) != c.hhaNum)
            throw std::runtime_error("daw table 'ha_to_partition' size " + std::to_string(c.haToPartition.size()) +
                                     " != hhaNum " + std::to_string(c.hhaNum));
        for (int v : c.haToPartition)
            if (v < 0 || v >= c.partitionNum)
                throw std::runtime_error("daw table 'ha_to_partition' value out of range: " + std::to_string(v));
    }
    const int perDie = c.memDieNum == 2 ? c.hhaNum / 2 : c.hhaNum;
    auto readPorts = [&](const std::string &k, std::vector<std::uint32_t> &dst) {
        if (!tbl.has(k)) return;
        const auto vals = uint64ListOf(tbl, k);
        if (static_cast<int>(vals.size()) != perDie)
            throw std::runtime_error("daw table '" + k + "' size " + std::to_string(vals.size()) +
                                     " != perDie " + std::to_string(perDie));
        dst.reserve(vals.size());
        for (std::uint64_t v : vals) dst.push_back(static_cast<std::uint32_t>(v));
    };
    readPorts("ha_ports_die0", c.haPortsDie0);
    readPorts("ha_ports_die1", c.haPortsDie1);
    readPorts("die7_proxy_for_die0", c.die7ProxyForDie0Ha);
    c.haTableFile = fpath.string();
}

std::vector<int> rowOf(const std::string &key, const std::string &text) {
    std::vector<int> r;
    std::istringstream in(text);
    std::string tok;
    while (std::getline(in, tok, ',')) {
        try {
            std::size_t used = 0;
            const int v = std::stoi(tok, &used);
            if (used != tok.size()) throw std::invalid_argument(tok);
            r.push_back(v);
        } catch (const std::exception &) {
            throw std::runtime_error("daw param '" + key + "' must be a comma-separated bit list: " + text);
        }
    }
    return r;
}

int ceilLog2(int v) {
    int b = 0;
    while ((1 << b) < v) b++;
    return b;
}

} // namespace

InterleaveConfig InterleaveConfig::from(const MemParams &p, int hhaNum) {
    std::vector<std::vector<int>> rows;
    for (const auto &kv : p.values()) {
        if (kv.first.compare(0, kRowPrefix.size(), kRowPrefix) == 0) {
            int out = -1;
            try {
                std::size_t used = 0;
                out = std::stoi(kv.first.substr(kRowPrefix.size()), &used);
                if (used != kv.first.size() - kRowPrefix.size()) out = -1;
            } catch (const std::exception &) {
            }
            if (out < 0 || out >= 64) throw std::runtime_error("unknown daw param '" + kv.first + "'");
            if (static_cast<int>(rows.size()) <= out) rows.resize(static_cast<std::size_t>(out) + 1);
            rows[static_cast<std::size_t>(out)] = rowOf(kv.first, kv.second);
            continue;
        }
        if (!kKeys.count(kv.first) && !kInformational.count(kv.first))
            throw std::runtime_error("unknown daw param '" + kv.first + "'");
    }
    InterleaveConfig c;
    c.intlvLog = intOf(p, "interleave_log_size", c.intlvLog, 5, 20);
    c.mode = intOf(p, "hha_intlv_mode", c.mode, 1, 4);
    if (c.mode == 2)
        throw std::runtime_error("daw param 'hha_intlv_mode': mode 2 (IPoly 1-level) is not modelled "
                                 "(its zhuque permutation matrix is not given by the doc)");
    c.modBits = intOf(p, "hha_intlv_mod_bits", c.modBits, 0, 32);
    c.zhuque = p.flag("zhuque_en", c.zhuque);
    c.cobVhSeparate = p.flag("cob_intlv_vh_seperate", c.cobVhSeparate);
    c.partitionNum = intOf(p, "HApartitionNum", c.partitionNum, 1, 1 << 16);
    c.memDieNum = intOf(p, "mem_die_num", c.memDieNum, 1, 2);
    c.usePortPartitionMap = p.flag("port_partition_map", c.usePortPartitionMap);
    c.top3dioRoute = p.flag("top_3dio_route", c.top3dioRoute);
    c.top3dioGroupBDies = intListOf(p, "top_3dio_group_b_dies");
    for (int die : c.top3dioGroupBDies)
        if (die < 0 || die > 15)
            throw std::runtime_error("daw param 'top_3dio_group_b_dies' die id out of range: " + std::to_string(die));
    c.ipolyClip = p.flag("ipoly_clip", c.ipolyClip);
    c.cocSetMode = intOf(p, "coc_set_interleave_mode", c.cocSetMode, 0, 5);
    if (c.cocSetMode != 0 && c.cocSetMode != 5)
        throw std::runtime_error("daw param 'coc_set_interleave_mode' must be 0 or 5");
    c.chipAddrOffset = uint64Of(p, "chip_addr_offset", c.chipAddrOffset);
    if (c.chipAddrOffset != 0 && (c.chipAddrOffset & (c.chipAddrOffset - 1)) != 0)
        throw std::runtime_error("daw param 'chip_addr_offset' must be 0 or a power of two");

    const bool hasMulti = p.has("msd_window_cnt") || p.has("msd_window_size");
    const bool hasSingle = p.has("msd_size_msb");
    if (hasMulti && hasSingle)
        throw std::runtime_error("daw params: cannot mix 'msd_size_msb' with 'msd_window_cnt'/'msd_window_size'");

    c.dmcPerHha = intOf(p, "dmc_per_hha", c.dmcPerHha, 1, 64);
    c.seed = static_cast<std::uint64_t>(intOf(p, "intlv_seed", static_cast<int>(c.seed), 0, 1 << 30));

    if (hhaNum < 1) throw std::runtime_error("interleaver: needs at least one HHA");
    if (c.memDieNum == 2 && (hhaNum % 2 != 0))
        throw std::runtime_error("interleaver: mem_die_num=2 requires an even hhaNum");
    c.hhaNum = hhaNum;
    c.nWays = hhaNum;
    c.localHaBits = 0;
    while (c.nWays % 2 == 0) {
        c.nWays /= 2;
        c.localHaBits++;
    }
    if (c.dmcPerHha & (c.dmcPerHha - 1)) throw std::runtime_error("daw param 'dmc_per_hha' must be a power of two");
    c.dmcBits = ceilLog2(c.dmcPerHha);
    c.baBits = c.zhuque ? 4 : 5;
    if (c.mode == 1 && hhaNum != 96 && hhaNum != 192)
        throw std::runtime_error("daw mode 1 needs 96 or 192 HHAs (TDaw.cpp:341), got " + std::to_string(hhaNum));

    c.ipolyRows = rows.empty() ? kDv200Rows : rows;
    if (c.mode == 4) {
        if (c.ipolyRows.size() != 8)
            throw std::runtime_error("daw params: ipoly_bit_config needs exactly 8 rows (ipoly_bit_config_0..7)");
        c.ipoly = intlv::IPoly(c.ipolyRows);
    }

    if (hasMulti) {
        c.multiWindow = true;
        const auto bases = uint64ListOf(p, "msd_window_base");
        const auto sizes = uint64ListOf(p, "msd_window_size");
        if (bases.empty() || bases.size() != sizes.size())
            throw std::runtime_error("daw params: msd_window_base and msd_window_size must be non-empty lists of equal length");
        if (p.has("msd_window_cnt")) {
            const int cnt = intOf(p, "msd_window_cnt", static_cast<int>(bases.size()), 1, 64);
            if (cnt != static_cast<int>(bases.size()))
                throw std::runtime_error("daw param 'msd_window_cnt' does not match msd_window_base/size list length");
        }
        c.msdWindows.reserve(bases.size());
        for (std::size_t i = 0; i < bases.size(); ++i) {
            if (sizes[i] == 0)
                throw std::runtime_error("daw param 'msd_window_size' entry " + std::to_string(i) + " must be > 0");
            MsdWindow w;
            w.base = bases[i];
            w.size = sizes[i];
            w.sizeMsb = msbOf(sizes[i] - 1);
            w.sizeLsb = w.sizeMsb - ceilLog2(c.nWays) + 1;
            w.lowBits = w.sizeLsb - c.intlvLog;
            if (w.lowBits < 8)
                throw std::runtime_error("daw MSD window " + std::to_string(i) + " leaves too few bits for permutation");
            if (c.mode == 4) {
                if (!c.ipolyClip && c.ipoly.maxInputBit() >= w.lowBits)
                    throw std::runtime_error("daw MSD window " + std::to_string(i) + ": ipoly uses bit " +
                                             std::to_string(c.ipoly.maxInputBit()) + " >= lowBits " +
                                             std::to_string(w.lowBits));
                if (c.modBits >= w.lowBits)
                    throw std::runtime_error("daw param 'hha_intlv_mod_bits' exceeds MSD window " + std::to_string(i));
            }
            c.msdWindows.push_back(w);
        }
        c.msdSizeMsb = c.msdWindows[0].sizeMsb;
        c.msdWindowBase = c.msdWindows[0].base;
        c.sizeLsb = c.msdWindows[0].sizeLsb;
    } else {
        c.msdSizeMsb = intOf(p, "msd_size_msb", c.msdSizeMsb, 12, 62);
        c.msdWindowBase = uint64Of(p, "msd_window_base", c.msdWindowBase);
        c.sizeLsb = c.msdSizeMsb - ceilLog2(c.nWays) + 1;
        if (c.lowBits() < 8) throw std::runtime_error("daw param 'msd_size_msb' leaves too few bits for the permutation");
        if (c.mode == 4) {
            if (!c.ipolyClip && c.ipoly.maxInputBit() >= c.lowBits())
                throw std::runtime_error("daw params: ipoly_bit_config uses bit " + std::to_string(c.ipoly.maxInputBit()) +
                                         " but the MSD window leaves " + std::to_string(c.lowBits()) +
                                         " bits (sizeLsb - interleave_log_size)");
            if (c.modBits >= c.lowBits()) throw std::runtime_error("daw param 'hha_intlv_mod_bits' exceeds the window");
        }
    }

    const std::string tblPath = p.str("ha_table_file", "");
    if (!tblPath.empty()) loadHaTables(c, p, tblPath);
    buildRemotePairedHaIds(c);
    return c;
}

} // namespace memsim
