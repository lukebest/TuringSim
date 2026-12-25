#include "CoreProtocol.h"
#include "FabricProtocol.h"
#include "coresim/api/CoreNodeIf.h"
#include "coresim/StimCore.h"
#include "coresim/api/Dispatcher.h"
#include "dio3d/Dio3d.h"
#include "endpoints/Endpoints.h"
#include "fabric/CalibTrace.h"
#include "fabric/FlitTrace.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/CocNodeIf.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/api/Interleave.h"
#include <cstdio>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <tuple>
#include <fstream>
#include <map>

namespace {
const std::vector<std::string> kKeys = {"workload", "stim",     "corecfg", "cores",  "mem",     "memNs",  "maxNs",  "mechanisms",
                                        "gateway",  "detail",  "percore", "coc",    "coccfg", "percoc", "hacfg",
                                        "perha",    "l2cfg",   "hbmcfg",  "intlv",  "dawcfg", "dfw",    "bwSampleNs",
                                        "haExclude", "haProxy", "pgVringBoost", "sllcPackMode", "trace",  "traceDir", "traceWindowNs", "waveStartNs",
                                        "stimBypassBiu", "stimIncludeSys", "calibTrace"};
const std::string kCorePrefix = "core.";
const std::string kCocPrefix = "coc.";
const std::string kHaPrefix = "ha.";
const std::string kL2bPrefix = "l2b.";
const std::string kHbmPrefix = "hbm.";
const std::string kDawPrefix = "daw.";
const std::string kDfwPrefix = "dfw.";
} // namespace

CoreWorkloadSpec CoreWorkloadSpec::parse(const std::string &text) {
    CoreWorkloadSpec s;
    s.kv = parseKv(text, kKeys, "CoreProtocol",
                   {kCorePrefix, kCocPrefix, kHaPrefix, kL2bPrefix, kHbmPrefix, kDawPrefix, kDfwPrefix});
    const bool hasWorkload = s.kv.count("workload") != 0;
    const bool hasStim = s.kv.count("stim") != 0;
    if (!hasWorkload && !hasStim)
        throw std::runtime_error("CoreProtocol: needs 'workload' or 'stim'");
    if (hasWorkload && hasStim)
        throw std::runtime_error("CoreProtocol: 'workload' and 'stim' are mutually exclusive");
    const std::string coc = s.str("coc", "off");
    if (coc != "on" && coc != "off") throw std::runtime_error("CoreProtocol: coc must be on or off");
    const std::string tr = s.str("trace", s.kv.count("stim") ? "on" : "off");
    if (tr != "on" && tr != "off") throw std::runtime_error("CoreProtocol: trace must be on or off");
    const std::string bypass = s.str("stimBypassBiu", "off");
    if (bypass != "on" && bypass != "off") throw std::runtime_error("CoreProtocol: stimBypassBiu must be on or off");
    const std::string incSys = s.str("stimIncludeSys", "off");
    if (incSys != "on" && incSys != "off") throw std::runtime_error("CoreProtocol: stimIncludeSys must be on or off");
    const std::string calTr = s.str("calibTrace", "off");
    if (calTr != "on" && calTr != "off") throw std::runtime_error("CoreProtocol: calibTrace must be on or off");
    const std::string haProxy = s.str("haProxy", "auto");
    if (haProxy != "auto" && haProxy != "off") throw std::runtime_error("CoreProtocol: haProxy must be auto or off");
    if (s.kv.count("pgVringBoost")) {
        const std::string pb = s.str("pgVringBoost", "");
        if (pb != "0" && pb != "1" && pb != "true" && pb != "false")
            throw std::runtime_error("CoreProtocol: pgVringBoost must be 0, 1, true or false");
    }
    if (s.kv.count("sllcPackMode")) {
        const std::string pm = s.str("sllcPackMode", "");
        if (pm != "0" && pm != "1" && pm != "2" && pm != "3")
            throw std::runtime_error("CoreProtocol: sllcPackMode must be 0, 1, 2 or 3");
    }
    const std::string dfw = s.str("dfw", "off");
    if (dfw != "on" && dfw != "off") throw std::runtime_error("CoreProtocol: dfw must be on or off");
    if (!s.dfwEnabled())
        for (const auto &e : s.kv)
            if (e.first.compare(0, kDfwPrefix.size(), kDfwPrefix) == 0)
                throw std::runtime_error("CoreProtocol: '" + e.first + "' needs dfw=on");
    const std::string intlv = s.str("intlv", "daw");
    if (intlv != "daw" && intlv != "modulo") throw std::runtime_error("CoreProtocol: intlv must be daw or modulo");
    if (!s.dawEnabled())
        for (const auto &e : s.kv)
            if (e.first == "dawcfg" || e.first.compare(0, kDawPrefix.size(), kDawPrefix) == 0)
                throw std::runtime_error("CoreProtocol: '" + e.first + "' needs intlv=daw");
    const std::string mem = s.str("mem", "tlm");
    if (mem != "tlm" && mem != "cycle" && mem != "ha") throw std::runtime_error("CoreProtocol: mem must be tlm, cycle or ha");
    if (!s.haEnabled())
        for (const auto &e : s.kv)
            if (e.first == "hacfg" || e.first == "l2cfg" || e.first == "hbmcfg" ||
                e.first.compare(0, kHaPrefix.size(), kHaPrefix) == 0 ||
                e.first.compare(0, kL2bPrefix.size(), kL2bPrefix) == 0 ||
                e.first.compare(0, kHbmPrefix.size(), kHbmPrefix) == 0)
                throw std::runtime_error("CoreProtocol: '" + e.first + "' needs mem=ha");
    return s;
}

bool CoreWorkloadSpec::cocEnabled() const { return str("coc", "off") == "on"; }

bool CoreWorkloadSpec::dawEnabled() const { return str("intlv", "daw") == "daw"; }

bool CoreWorkloadSpec::dfwEnabled() const { return str("dfw", "off") == "on"; }

bool CoreWorkloadSpec::lockSensor() const {
    const auto it = kv.find("dfw.locksensor");
    return it != kv.end() && it->second != "0";
}

int CoreWorkloadSpec::lockWatermark(int i) const {
    static const int dflt[3] = {50, 75, 90};
    const auto it = kv.find("dfw.lk" + std::to_string(i + 1));
    if (it == kv.end()) return dflt[i];
    const int pct = std::stoi(it->second);
    if (!(pct >= 1 && pct <= 99)) throw std::runtime_error("CoreProtocol: dfw.lk" + std::to_string(i + 1) + " must be 1..99");
    return pct;
}

srcfc_dfw::Params CoreWorkloadSpec::dfwParams(double coreGHz) const {
    srcfc_dfw::Params p{};
    if (!dfwEnabled()) return p;
    // v3 defaults (wq_at_dbid=true for MoonSim DBID writes; lpred=2, ltmo=64ns, ltmode=1, lsize=2).
    p.enabled = true;
    p.wq_at_dbid = true;
    p.mark_reset_l15 = true;
    p.hold_div = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::llround(32.0 * coreGHz)));
    p.ltmo_cycles = static_cast<std::uint32_t>(std::llround(64.0 * coreGHz));
    p.ltmode = 1;
    p.lsize = 2;
    auto parseU32 = [&](const std::string &k, const std::string &v) -> std::uint32_t {
        try {
            const long long x = std::stoll(v);
            if (x < 0) throw std::runtime_error("negative");
            return static_cast<std::uint32_t>(x);
        } catch (const std::exception &) {
            throw std::runtime_error("CoreProtocol: bad dfw." + k + " value: " + v);
        }
    };
    for (const auto &e : kv) {
        if (e.first.compare(0, kDfwPrefix.size(), kDfwPrefix) != 0) continue;
        const std::string k = e.first.substr(kDfwPrefix.size());
        const std::string &v = e.second;
        if (k == "priv") p.priv = parseU32(k, v);
        else if (k == "pool") p.pool = parseU32(k, v);
        else if (k == "gate") p.gate = parseU32(k, v);
        else if (k == "hold") p.hold = parseU32(k, v);
        else if (k == "hold_div") p.hold_div = std::max<std::uint32_t>(1, parseU32(k, v));
        else if (k == "t1") p.t1 = parseU32(k, v);
        else if (k == "t2") p.t2 = parseU32(k, v);
        else if (k == "t3") p.t3 = parseU32(k, v);
        else if (k == "wwin") p.wwin = parseU32(k, v);
        else if (k == "wtot") p.wtot = parseU32(k, v);
        else if (k == "wbusy") p.wbusy = parseU32(k, v);
        else if (k == "wq_at_dbid") p.wq_at_dbid = (parseU32(k, v) != 0);
        else if (k == "lwin") p.lwin = parseU32(k, v);
        else if (k == "lfloor") p.lfloor = parseU32(k, v);
        else if (k == "lpool") p.lpool = parseU32(k, v);
        else if (k == "lpred") {
            const std::uint32_t lp = parseU32(k, v);
            if (lp == 1) p.mark_reset_l15 = false;
            else if (lp == 2) p.mark_reset_l15 = true;
            else throw std::runtime_error("CoreProtocol: dfw.lpred must be 1 or 2, got " + v);
        } else if (k == "ltmo") {
            try {
                const double ns = std::stod(v);
                p.ltmo_cycles = ns > 0.0 ? static_cast<std::uint32_t>(std::llround(ns * coreGHz)) : 0u;
            } catch (const std::exception &) {
                throw std::runtime_error("CoreProtocol: bad dfw.ltmo value: " + v);
            }
        } else if (k == "ltmo_cycles") p.ltmo_cycles = parseU32(k, v);
        else if (k == "ltmode") p.ltmode = parseU32(k, v);
        else if (k == "lsize") p.lsize = parseU32(k, v);
        else if (k == "l15open") p.l15_open = parseU32(k, v);
        else if (k == "lt") p.lat_target = parseU32(k, v);
        else if (k == "px") p.pool_max = parseU32(k, v);
        else if (k == "pf") p.pool_floor = parseU32(k, v);
        else if (k == "pg") p.pool_grow = parseU32(k, v);
        else if (k == "ps") p.pool_step = parseU32(k, v);
        else if (k == "pi") p.pool_int = std::max<std::uint32_t>(1, parseU32(k, v));
        else if (k == "wt") p.wlat_target = parseU32(k, v);
        else if (k == "wx") p.wtot_max = parseU32(k, v);
        else if (k == "lookahead") p.lookahead = std::max<std::uint32_t>(1, parseU32(k, v));
        else if (k == "merge") p.merge_max = parseU32(k, v);
        else if (k == "rmw") p.merge_wait = parseU32(k, v);
        else if (k == "rmt") p.merge_tmo = parseU32(k, v);
        else if (k == "balance") p.balance = parseU32(k, v);
        else if (k == "rdrot") p.rd_rot = parseU32(k, v);
        else if (k == "rdsh") p.rd_shift = parseU32(k, v);
        else if (k == "wrrot") p.wr_rot = parseU32(k, v);
        else if (k == "wrsh") p.wr_shift = parseU32(k, v);
        else if (k == "lcred") p.lcred = parseU32(k, v);
        else if (k == "lborrow") p.lborrow = parseU32(k, v);
        else if (k == "lgate") p.lgate = parseU32(k, v);
        else if (k == "l15free") p.l15_free = parseU32(k, v) != 0;
        else if (k == "wcnt") p.wcnt = parseU32(k, v);
        else if (k == "wlow") p.wlow = parseU32(k, v);
        else if (k == "wgate") p.wgate = parseU32(k, v);
        else if (k == "wtmo") p.wgate_tmo = parseU32(k, v);
        else if (k == "wcap") p.wq_cap = parseU32(k, v);
        else if (k == "ra") p.read_ahead = parseU32(k, v);
        else if (k == "wroff") p.wr_off_with_reads = parseU32(k, v) != 0;
        else if (k == "wskip") p.write_skip = parseU32(k, v);
        else if (k == "wdefer") p.wr_defer_reads = parseU32(k, v);
        else if (k == "wrfirst") p.wr_first = parseU32(k, v) != 0;
        else if (k == "fair") p.fair_slack = parseU32(k, v);
        else if (k == "fairwin") p.fair_window = parseU32(k, v);
        else if (k == "wmerge") p.wmerge_max = parseU32(k, v);
        else if (k == "wmw") p.wmerge_wait = parseU32(k, v);
        else if (k == "wmt") p.wmerge_tmo = parseU32(k, v);
        else if (k == "wgroup") p.wgroup = parseU32(k, v);
        else if (k == "wgrmix") p.wgroup_mixed = parseU32(k, v) != 0;
        else if (k == "wgt") p.wgroup_tmo = parseU32(k, v);
        else if (k == "stagmod") p.stagger_mod = parseU32(k, v);
        else if (k == "stagcyc") p.stagger_cycles = parseU32(k, v);
        else if (k == "rds") p.rd_serial = parseU32(k, v);
        else if (k == "rrate") p.rate_steer = parseU32(k, v) != 0;
        else if (k == "wdeferg") p.wr_defer_global = parseU32(k, v);
        else if (k == "noalloc") p.no_alloc = parseU32(k, v);
        else if (k == "warmonly") p.warm_only = parseU32(k, v) != 0;
        else if (k == "postwarm") p.post_warm = parseU32(k, v) != 0;
        else if (k == "auto") p.auto_mode = parseU32(k, v) != 0;
        else if (k == "cellcred") p.cell_cred = parseU32(k, v);
        else if (k == "locksensor") p.lock_sensor = parseU32(k, v) != 0;
        else if (k == "lk1" || k == "lk2" || k == "lk3") {
            const std::uint32_t pct = parseU32(k, v);
            if (pct < 1 || pct > 99) throw std::runtime_error("CoreProtocol: dfw." + k + " must be 1..99");
        }
        else throw std::runtime_error("CoreProtocol: unknown dfw parameter: dfw." + k);
    }
    return p;
}

memsim::MemParams CoreWorkloadSpec::dawParams() const {
    memsim::MemParams p;
    if (kv.count("dawcfg")) p = memsim::MemParams::load(kv.at("dawcfg"));
    for (const auto &e : kv)
        if (e.first.compare(0, kDawPrefix.size(), kDawPrefix) == 0) p.set(e.first.substr(kDawPrefix.size()), e.second);
    return p;
}

bool CoreWorkloadSpec::haEnabled() const { return str("mem", "tlm") == "ha"; }

memsim::MemParams CoreWorkloadSpec::haParams() const {
    memsim::MemParams p;
    if (kv.count("hacfg")) p = memsim::MemParams::load(kv.at("hacfg"));
    if (kv.count("l2cfg")) {
        const memsim::MemParams l2 = memsim::MemParams::load(kv.at("l2cfg"));
        for (const auto &e : l2.values()) p.set(kL2bPrefix + e.first, e.second);
    }
    if (kv.count("hbmcfg")) {
        const memsim::MemParams hbm = memsim::MemParams::load(kv.at("hbmcfg"));
        for (const auto &e : hbm.values()) p.set(kHbmPrefix + e.first, e.second);
    }
    for (const auto &e : kv) {
        if (e.first.compare(0, kHaPrefix.size(), kHaPrefix) == 0) p.set(e.first.substr(kHaPrefix.size()), e.second);
        if (e.first.compare(0, kL2bPrefix.size(), kL2bPrefix) == 0) p.set(e.first, e.second);
        if (e.first.compare(0, kHbmPrefix.size(), kHbmPrefix) == 0) p.set(e.first, e.second);
    }
    return p;
}

memsim::MemParams CoreWorkloadSpec::cocParams() const {
    memsim::MemParams p;
    if (kv.count("coccfg")) p = memsim::MemParams::load(kv.at("coccfg"));
    for (const auto &e : kv)
        if (e.first.compare(0, kCocPrefix.size(), kCocPrefix) == 0) p.set(e.first.substr(kCocPrefix.size()), e.second);
    return p;
}

double CoreWorkloadSpec::num(const std::string &k, double def) const {
    auto it = kv.find(k);
    if (it == kv.end()) return def;
    try {
        return std::stod(it->second);
    } catch (const std::exception &) {
        throw std::runtime_error("CoreProtocol: '" + k + "' is not a number: " + it->second);
    }
}

std::string CoreWorkloadSpec::str(const std::string &k, const std::string &def) const {
    auto it = kv.find(k);
    return it == kv.end() ? def : it->second;
}

coresim::CoreParams CoreWorkloadSpec::coreParams() const {
    coresim::CoreParams p;
    if (kv.count("corecfg")) p = coresim::CoreParams::load(kv.at("corecfg"));
    for (const auto &e : kv)
        if (e.first.compare(0, kCorePrefix.size(), kCorePrefix) == 0) p.set(e.first.substr(kCorePrefix.size()), e.second);
    return p;
}

std::string CoreWorkloadSpec::tag() const {
    std::ostringstream os;
    const std::string stem = str("stim", "").empty() ? str("workload", "") : str("stim", "");
    os << std::filesystem::path(stem).stem().string() << "_cores" << num("cores", 0) << "_" << str("mem", "tlm");
    if (!haEnabled()) os << num("memNs", 50);
    if (!dawEnabled()) os << "_modulo";
    for (const auto &e : kv)
        if (e.first.compare(0, kDawPrefix.size(), kDawPrefix) == 0) os << "_daw-" << e.first.substr(kDawPrefix.size()) << e.second;
    if (kv.count("mechanisms")) os << "_mech-" << str("mechanisms", "");
    if (kv.count("pgVringBoost")) os << "_pgboost" << str("pgVringBoost", "");
    if (kv.count("sllcPackMode")) os << "_sllcpack" << str("sllcPackMode", "");
    for (const auto &e : kv)
        if (e.first.compare(0, kCorePrefix.size(), kCorePrefix) == 0)
            os << "_" << e.first.substr(kCorePrefix.size()) << e.second;
    for (const auto &e : kv)
        if (e.first.compare(0, kHaPrefix.size(), kHaPrefix) == 0)
            os << "_" << e.first.substr(kHaPrefix.size()) << e.second;
    for (const auto &e : kv)
        if (e.first.compare(0, kL2bPrefix.size(), kL2bPrefix) == 0) os << "_l2b-" << e.first.substr(kL2bPrefix.size()) << e.second;
    for (const auto &e : kv)
        if (e.first.compare(0, kHbmPrefix.size(), kHbmPrefix) == 0) os << "_hbm-" << e.first.substr(kHbmPrefix.size()) << e.second;
    if (cocEnabled()) {
        os << "_coc";
        for (const auto &e : kv)
            if (e.first.compare(0, kCocPrefix.size(), kCocPrefix) == 0)
                os << "_" << e.first.substr(kCocPrefix.size()) << e.second;
    }
    if (dfwEnabled()) {
        os << "_dfw";
        for (const auto &e : kv)
            if (e.first.compare(0, kDfwPrefix.size(), kDfwPrefix) == 0)
                os << "_dfw-" << e.first.substr(kDfwPrefix.size()) << e.second;
    }
    std::string s = os.str();
    for (char &c : s)
        if (c == ',' || c == '/' || c == ' ' || c == '=') c = '-';
    // The statistics file is "statistics_CoreProtocol_<fabric>_<tag>", and a single path
    // component cannot exceed 255 bytes. Past that, keep the workload and a hash of the rest.
    if (s.size() > 150) {
        const std::size_t h = std::hash<std::string>{}(s);
        const std::size_t cut = s.find('_');
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%zx", h);
        s = s.substr(0, cut == std::string::npos ? s.size() : cut) + "_" + buf;
    }
    return s;
}


namespace {

// One row of the BIU-output stimulus (cycle,node,type,addr,size).
struct StimEntry {
    int die = -1, ring = -1, cs = -1, type = 0;
    std::uint64_t addr = 0;
    std::uint32_t size = 0;
    long long cycle = 0;
    std::uint32_t seq = 0xffffffffu;   // optional 6th column: the internal transaction id
};

std::vector<StimEntry> loadStimulus(const std::string &path, bool includeSys) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("CoreProtocol: cannot open stim file " + path);
    std::vector<StimEntry> out;
    std::size_t nonBiu = 0;
    std::uint32_t nextSysTag = 0x80000000u;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> c;
        std::stringstream ss(line);
        std::string tok;
        while (std::getline(ss, tok, ',')) c.push_back(tok);
        if (c.size() < 5) throw std::runtime_error("CoreProtocol: bad stim line: " + line);
        StimEntry e;
        e.cycle = std::stoll(c[0]);
        std::stringstream ns(c[1]);
        std::vector<int> n;
        std::string t;
        while (std::getline(ns, t, '.')) n.push_back(std::stoi(t));
        if (n.size() < 4) throw std::runtime_error("CoreProtocol: bad stim node: " + c[1]);
        e.die = n[1]; e.ring = n[2]; e.cs = n[3];
        e.type = std::stoi(c[2]);
        e.addr = std::stoull(c[3], nullptr, 0);
        e.size = static_cast<std::uint32_t>(std::stoul(c[4]));
        if (c.size() > 5 && !c[5].empty()) e.seq = static_cast<std::uint32_t>(std::stoul(c[5], nullptr, 0));
        // axiid 0xffffffff marks a non-BIU access (system / page-table path, SMMU/PTW).
        // Skip unless stimIncludeSys=on, in which case assign unique non-colliding tags.
        if (c.size() > 5 && e.seq == 0xffffffffu) {
            if (!includeSys) {
                ++nonBiu;
                continue;
            }
            e.seq = nextSysTag++;
            ++nonBiu;
        }
        out.push_back(e);
    }
    if (nonBiu) {
        std::cerr << "[stim] " << (includeSys ? "included " : "skipped ") << nonBiu
                  << " non-BIU row(s) (axiid 0xffffffff)" << std::endl;
    }
    return out;
}

// (die, ring, cs) -> device port, from the manyring ConnectDev attachments.
std::map<std::tuple<int, int, int>, std::uint32_t> buildNodePortMap(const ring::MultiDieTopology &topo) {
    std::map<std::tuple<int, int, int>, std::uint32_t> m;
    for (const auto &d : topo.dies) {
        if (!d.mr) continue;
        for (const auto &dev : d.mr->devices)
            for (const auto &leg : dev.legs) {
                const auto &ni = leg[0];
                if (ni.ring < 0 || ni.cs < 0) continue;
                m[{d.id, ni.ring, ni.cs}] = dev.portId;
            }
    }
    return m;
}

} // namespace

CoreRunResult runCoreWorkload(fabric::Fabric &fab, const CoreWorkloadSpec &spec, const coresim::TaskTable &table,
                              const coresim::CoreParams &params, const std::string &resultsDir,
                              const std::string &name) {
    using namespace endpoints;
    // Grid fabrics have one Core port per node and stamp no cbusy.
    auto *mrf = dynamic_cast<ring::MultiRingFabric *>(&fab);
    if (!mrf) throw std::runtime_error("CoreProtocol: runs on MultiRing fabrics only, not on " + fab.name());
    fabric::SimKernel kernel;
    fab.elaborate(kernel);

    auto reqPorts = fab.portsWithRole(fabric::Role::Requester);
    auto memPorts = fab.portsWithRole(fabric::Role::Memory);
    if (spec.kv.count("haExclude")) {
        std::set<std::uint32_t> excl;
        std::istringstream ss(spec.str("haExclude", ""));
        std::string tok;
        while (std::getline(ss, tok, ',')) {
            if (!tok.empty()) excl.insert(static_cast<std::uint32_t>(std::stoul(tok, nullptr, 0)));
        }
        memPorts.erase(std::remove_if(memPorts.begin(), memPorts.end(),
                                      [&](fabric::NocPort *p) { return excl.count(p->info().id.port) != 0; }),
                       memPorts.end());
    }
    if (reqPorts.empty() || memPorts.empty())
        throw std::runtime_error("CoreProtocol: fabric " + fab.name() + " has no requester or memory ports");

    // A core owns the two CA ports (die, 2k) and (die, 2k+1).
    std::map<std::pair<int, std::uint32_t>, std::vector<fabric::NocPort *>> groups;
    for (auto *p : reqPorts) groups[{p->info().id.die, p->info().id.port >> 1}].push_back(p);
    std::vector<std::vector<fabric::NocPort *>> cores;
    for (auto &g : groups) {
        if (g.second.size() != 2)
            throw std::runtime_error("CoreProtocol: core at " + g.second.front()->info().name + " has " +
                                     std::to_string(g.second.size()) +
                                     " requester ports, an AI core needs 2 (grid fabrics are not supported)");
        cores.push_back(g.second);
    }
    const int maxCores = static_cast<int>(spec.num("cores", 0));
    if (maxCores > 0 && maxCores < static_cast<int>(cores.size())) cores.resize(maxCores);

    std::vector<fabric::GlobalPortId> mems;
    for (auto *p : memPorts) mems.push_back(p->info().id);
    std::sort(mems.begin(), mems.end());
    // DAW (docs/external_impl/08_interleaving.md): one Interleaver for the
    // whole run, haId = index into the sorted HA ports. Every lookup of the
    // cores is recorded for the intlv* (IntlvPerf) statistics.
    std::shared_ptr<const memsim::Interleaver> intlv;
    auto intlvCtr = std::make_shared<memsim::IntlvCounters>();
    const std::uint64_t granule = static_cast<std::uint64_t>(params.num("interleave", 512));
    std::unique_ptr<coresim::AddressMap> amapPtr;
    if (spec.dawEnabled()) {
        intlv = memsim::makeInterleaver(spec.dawParams(), static_cast<int>(mems.size()));
        if (intlv->granule() != granule)
            throw std::runtime_error("CoreProtocol: core interleave must equal the DAW interleave_log_size granule");
        *intlvCtr = memsim::IntlvCounters(*intlv);
        amapPtr = std::make_unique<coresim::AddressMap>(mems, granule, [intlv, intlvCtr](std::uint64_t a) {
            const memsim::DawResult d = intlv->daw(a);
            intlvCtr->record(d);
            return static_cast<std::size_t>(d.haId);
        });
    } else {
        amapPtr = std::make_unique<coresim::AddressMap>(mems, granule);
    }
    if (intlv && intlv->top3dioRoute()) {
        mrf->setTopLinkSelect([intlv](int topDie, std::uint64_t addr, int &link, int &member) {
            try {
                const memsim::DawResult d = intlv->daw(addr, topDie);
                link = d.cobSuperPipeId;
                member = d.ioPortId;
                return true;
            } catch (const std::out_of_range &) {
                return false;
            }
        });
        for (const auto &lnk : mrf->links()) {
            if (auto *dio = dynamic_cast<dio3d::Dio3d *>(lnk.get())) {
                dio->setBottomPortSelect([intlv](const fabric::Transaction &txn, int numTargets) -> int {
                    if (numTargets <= 1) return 0;
                    if (txn.channel == fabric::Channel::REQ || txn.channel == fabric::Channel::SNP) {
                        if (txn.addr == 0) return -1;
                        try {
                            return intlv->daw(txn.addr, txn.src.die).ioPortId % numTargets;
                        } catch (const std::out_of_range &) {
                            return -1;
                        }
                    }
                    return static_cast<int>(txn.subChannel) % numTargets;
                });
            }
        }
    } else {
        mrf->setTopLinkSelect({});
    }
    const coresim::AddressMap &amap = *amapPtr;
    std::map<fabric::GlobalPortId, std::uint32_t> haIndex;
    for (std::size_t i = 0; i < mems.size(); i++) haIndex[mems[i]] = static_cast<std::uint32_t>(i);

    srcfc_dfw::Params dfw = spec.dfwParams(params.num("core_ghz", 1.5));
    if (dfw.enabled && dfw.auto_mode) {
        // Load-adaptive source flow control.  No workload-shape fingerprinting:
        // the policy only distinguishes semantic traffic phases (pure read,
        // pure write, mixed read/write; warmed or cold), never request size,
        // stride, or a named case.
        //   - adjacent request coalescing, no batching wait.  A 64 B request
        //     already amortises well at 512 B; larger requests are capped at
        //     256 B so a merged request never doubles the transaction width.
        uint32_t mergeMax = 256;
        bool mergeSet = false;
        bool anyRead = false, anyWrite = false;
        for (const auto &q : table.tasks) {
            if (q.warmup) continue;
            if (!mergeSet) {
                mergeMax = q.reqSize <= 64 ? 512u : 256u;
                mergeSet = true;
            }
            anyRead |= q.readBytes() > 0;
            anyWrite |= q.writeBytes() > 0;
        }
        const bool mixedRW = anyRead && anyWrite;
        dfw.merge_max = mergeMax;
        dfw.merge_wait = 0;
        dfw.merge_tmo = 0;
        dfw.wmerge_max = 512;
        // Cold write-only streams batch to full write groups; a warmed stream
        // already has its address state and must not hold writes behind a timer.
        dfw.wmerge_wait = table.hasWarmup() ? 0u : 512u;
        dfw.wmerge_tmo = table.hasWarmup() ? 0u : 20000u;
        //   - read window: 8 x priv + pool = 640 beats > the production
        //     read_ostd_64b (512 beats = 32 KiB/core); only extreme injection
        //     (deep ROB / large outstanding budget) reaches it.
        dfw.priv = 32;
        dfw.pool = 384;
        //   - lock-table feedback: writes are gated by the COC lock-table
        //     watermark and always keep a small anti-starvation floor.
        dfw.lock_sensor = true;
        dfw.wcnt = 128;
        dfw.wlow = 16;
        dfw.wgate = 2;
        dfw.wwin = 0;
        if (mixedRW) {
            // Mixed read/write phase: the shared COC/HBM path already receives
            // natural backpressure from both directions, so an independent 3DIO
            // read window and write lock-table gate over-constrain the phase.
            // Leave the 3DIO window open but keep the L1.5 classifier window,
            // which protects the COC from mispredicted local hits.
            dfw.mixed_open_dio = true;
            dfw.lock_sensor = false;
            dfw.wcnt = 0;
            dfw.wlow = 0;
            if (!table.hasWarmup()) {
                // Cold streaming phase: treat reads as non-allocating and group
                // writes by home target so DRAM row locality is preserved without
                // polluting L2 with one-use read lines.
                dfw.no_alloc = 1;
                dfw.wgroup = 128;
                dfw.wgroup_mixed = true;
                dfw.wgroup_tmo = 2000;
            }
        }
    }
    if (dfw.enabled && dfw.no_alloc == 3) dfw.no_alloc = table.hasWarmup() ? 2u : 1u;
    if (dfw.enabled && (dfw.wr_defer_global || dfw.fair_slack || dfw.cell_cred)) dfw.global = std::make_shared<srcfc_dfw::Global>();
    if (dfw.enabled) {
        for (const auto &lnk : mrf->links()) {
            if (auto *dio = dynamic_cast<dio3d::Dio3d *>(lnk.get())) dio->setDfwParams(dfw);
        }
    }
    auto makeLinkGroupFn = [&](int coreDie) -> coresim::ICoreNode::LinkGroupFn {
        // Map each destination memory die to the number of distinct links on
        // the first hop leaving coreDie (handles multiple bottom dies).
        std::map<int, std::size_t> nLinksByMemDie;
        for (const fabric::GlobalPortId &mp : mems) {
            if (nLinksByMemDie.count(mp.die)) continue;
            std::size_t nLinks = 8;
            if (coreDie != mp.die) {
                const int next = mrf->topology().nextHop(coreDie, mp.die);
                const auto &gws = mrf->gateways(coreDie, next);
                std::vector<const fabric::DieLink *> uniq;
                for (const ring::Bridge *g : gws) {
                    const fabric::DieLink *l = &g->gateway()->link();
                    if (std::find(uniq.begin(), uniq.end(), l) == uniq.end()) uniq.push_back(l);
                }
                if (!uniq.empty()) nLinks = uniq.size();
            }
            nLinksByMemDie[mp.die] = nLinks;
        }
        const bool useDaw = spec.dawEnabled();
        return [useDaw, intlv, mems, granule, nLinksByMemDie, coreDie](std::uint64_t addr) -> std::uint32_t {
            if (useDaw && intlv->top3dioRoute()) {
                try {
                    return static_cast<std::uint32_t>(intlv->daw(addr, coreDie).cobSuperPipeId);
                } catch (const std::out_of_range &) {
                }
            }
            const std::size_t idx = useDaw ? (static_cast<std::size_t>(intlv->daw(addr).haId) % mems.size())
                                           : static_cast<std::size_t>((addr / granule) % mems.size());
            const fabric::GlobalPortId &dst = mems[idx];
            const auto it = nLinksByMemDie.find(dst.die);
            const std::size_t nLinks = it != nLinksByMemDie.end() ? it->second : 8;
            const std::size_t g = (dst.port + static_cast<std::uint32_t>(dst.die) * 7u) % nLinks;
            return static_cast<std::uint32_t>(g % 8u);
        };
    };
    auto makeLaneGroupFn = [&](int coreDie) -> coresim::ICoreNode::LinkGroupFn {
        const bool useDaw = spec.dawEnabled();
        return [useDaw, intlv, coreDie](std::uint64_t addr) -> std::uint32_t {
            if (useDaw && intlv && intlv->top3dioRoute()) {
                try {
                    return static_cast<std::uint32_t>(intlv->daw(addr, coreDie).cobLocalPipeId);
                } catch (const std::out_of_range &) {
                }
            }
            return static_cast<std::uint32_t>((addr >> 12) & 3u);
        };
    };

    double wave1Ns = 0.0, wave2Ns = 0.0;
    const std::string waveStr = spec.str("waveStartNs", "");
    if (!waveStr.empty()) {
        const auto sep = waveStr.find(':');
        if (sep == std::string::npos)
            throw std::runtime_error("CoreProtocol: waveStartNs must be '<w1>:<w2>', got: " + waveStr);
        wave1Ns = std::stod(waveStr.substr(0, sep));
        wave2Ns = std::stod(waveStr.substr(sep + 1));
    }

    NodeSet nodes(fab);
    std::vector<coresim::ICoreNode *> coreNodes;
    // stim=<csv>: replay a recorded BIU-output request stream instead of running a
    // workload. Rows are grouped by the core that owns the port they name.
    const bool stimMode = spec.kv.count("stim") != 0;
    const bool stimBypassBiu = spec.str("stimBypassBiu", "off") == "on";
    const bool stimIncludeSys = spec.str("stimIncludeSys", "off") == "on";
    std::vector<std::vector<coresim::StimCore::Row>> stimRows;
    std::vector<coresim::StimCore *> stimCores;
    if (stimMode) {
        const std::vector<StimEntry> entries = loadStimulus(spec.str("stim", ""), stimIncludeSys);
        const auto nodePorts = buildNodePortMap(mrf->topology());
        // Key by (die, port): top dies reuse the same local port ids, so a map on the
        // port alone silently sends every request to whichever die was inserted last.
        std::map<std::pair<int, std::uint32_t>, std::size_t> portToCore;
        for (std::size_t k = 0; k < cores.size(); ++k) {
            portToCore[{cores[k][0]->info().id.die, cores[k][0]->info().id.port}] = k;
            portToCore[{cores[k][1]->info().id.die, cores[k][1]->info().id.port}] = k;
        }
        stimRows.resize(cores.size());
        int stimDbg = 0;
        std::size_t unmatched = 0;
        for (const StimEntry &e : entries) {
            auto np = nodePorts.find({e.die, e.ring, e.cs});
            if (np == nodePorts.end()) { ++unmatched; continue; }
            auto pc = portToCore.find({e.die, np->second});
            if (pc == portToCore.end()) { ++unmatched; continue; }
            const double ghz = mrf->topology().dies.at(static_cast<std::size_t>(e.die)).nocGHz;
            coresim::MemOp op;
            op.kind = e.type == 1 ? coresim::MemOp::Kind::Write : coresim::MemOp::Kind::Read;
            op.addr = e.addr;
            op.size = e.size;
            op.partial = false;
            op.stimTag = e.seq;
            op.chan = static_cast<int>(np->second & 1u);
            if (stimDbg < 3) {
                std::cerr << "[stim-dbg] axiid=" << e.seq << " node=d" << e.die << " r" << e.ring << " c" << e.cs
                          << " -> port 0x" << std::hex << np->second << std::dec << " core " << pc->second
                          << " cycle=" << e.cycle << std::endl;
                ++stimDbg;
            }
            stimRows[pc->second].push_back({fabric::nsToTicks(static_cast<double>(e.cycle) / ghz), op});
        }
        if (unmatched)
            throw std::runtime_error("CoreProtocol: " + std::to_string(unmatched) +
                                     " stim row(s) name a node this topology does not have");
    }
    for (std::size_t i = 0; i < cores.size(); i++) {
        if (stimMode) {
            auto &e = nodes.adopt(std::make_unique<coresim::StimCore>(
                "stim" + std::to_string(i), static_cast<std::uint32_t>(i), coresim::CoreConfig::from(params), amap,
                std::move(stimRows[i]), stimBypassBiu));
            nodes.bind(e, *cores[i][0]);
            nodes.bind(e, *cores[i][1]);
            stimCores.push_back(static_cast<coresim::StimCore *>(&e));
            continue;
        }
        coresim::ICoreNode *cn = nullptr;
        coresim::CoreParams cp = params;
        if (wave2Ns > 0.0) {
            const double ghz = cp.num("core_ghz", 1.5);
            const int coreDie = cores[i][0]->info().id.die;
            const int half = coreDie >= 7 ? 1 : 0;
            const int localDieIdx = half ? (coreDie - 8) : (coreDie - 1);
            const int coreInDie = static_cast<int>(i % 10);
            if (wave1Ns > 0.0) {
                const double w1 = wave1Ns + half * 48.0 + localDieIdx * 4.0;
                cp.set("boot_probe_cycles",
                       std::to_string(std::max<int>(1, static_cast<int>(std::llround(w1 * ghz)))));
                cp.set("boot_probe_addr", "0x9080000000");
            }
            // Stagger kernel launch across top dies (~160 ns spread, matching ESL 3852..4075 ns).
            const double w2 = wave2Ns + half * 120.0 + localDieIdx * 8.0 + coreInDie * 1.0;
            cp.set("kick_latency", std::to_string(std::max<int>(1, static_cast<int>(std::llround(w2 * ghz)))));
        }
        auto &e = nodes.adopt(coresim::createCoreNode(cp, static_cast<std::uint32_t>(i), amap, &cn));
        nodes.bind(e, *cores[i][0]);
        nodes.bind(e, *cores[i][1]);
        if (dfw.enabled)
            cn->configureDfw(dfw, makeLinkGroupFn(cores[i][0]->info().id.die), static_cast<std::uint32_t>(i),
                             dfw.cell_cred ? makeLaneGroupFn(cores[i][0]->info().id.die)
                                           : coresim::ICoreNode::LinkGroupFn{});
        coreNodes.push_back(cn);
    }
    const std::string mem = spec.str("mem", "tlm");
    const double memNs = spec.num("memNs", 50);
    std::vector<memsim::IHaNode *> haNodes;
    const memsim::MemParams hp = spec.haEnabled() ? spec.haParams() : memsim::MemParams();
    for (auto *mp : memPorts) {
        if (mem == "ha") {
            memsim::IHaNode *hn = nullptr;
            nodes.bind(nodes.adopt(memsim::createHaNode(hp, haIndex.at(mp->info().id), &hn, intlv)), *mp);
            haNodes.push_back(hn);
        } else if (mem == "tlm") {
            nodes.bind(nodes.add<FixedLatencyMemory>("mem_" + mp->info().name, memNs), *mp);
        } else if (mem == "cycle") {
            const double ghz = mp->info().nocDomain.ghz();
            nodes.bind(nodes.add<CycleMemory>("mem_" + mp->info().name, ghz, static_cast<int>(std::llround(memNs * ghz))),
                       *mp);
        } else {
            throw std::runtime_error("CoreProtocol: mem must be tlm, cycle or ha");
        }
    }
    // One COC per link with a TOP IO port: its TOP gateway bridges, then the IO port.
    std::vector<memsim::ICocNode *> cocNodes;
    if (spec.cocEnabled()) {
        const memsim::MemParams cp = spec.cocParams();
        const bool enableProxy = spec.str("haProxy", "auto") != "off" && spec.haEnabled() &&
                                 hp.flag("p_strict_order_en", false) && intlv && intlv->memDieNum() == 2 &&
                                 mems.size() == 188;
        // Exact ESL 188-HA hha_home_remote_map_list bijection (die0 <-> die7):
        //   die0 ports94[i] (haId 0..93) <-> die7 proxyForDie0[i]
        //   die7 ports94[i] (haId 94..187) <-> die0 ports94[i]
        // Loaded from ha_table_file when provided, else embedded fallback.
        static constexpr std::uint32_t kDie7ProxyForDie0Ha[94] = {
            0x25d, 0x258, 0x257, 0x23c, 0x25b, 0x248, 0x25f, 0x25e, 0x259, 0x25c, 0x256, 0x25a, 0x251, 0x24d,
            0x252, 0x250, 0x24f, 0x249, 0x253, 0x22b, 0x24c, 0x24a, 0x24e, 0x24b, 0x245, 0x241, 0x244, 0x23e,
            0x243, 0x230, 0x247, 0x23f, 0x246, 0x23d, 0x240, 0x242, 0x235, 0x234, 0x239, 0x238, 0x236, 0x231,
            0x23b, 0x23a, 0x233, 0x212, 0x232, 0x237, 0x229, 0x228, 0x227, 0x224, 0x225, 0x22c, 0x22d, 0x22e,
            0x22f, 0x226, 0x22a, 0x21e, 0x21d, 0x203, 0x21c, 0x219, 0x223, 0x222, 0x21b, 0x221, 0x21a, 0x220,
            0x218, 0x21f, 0x211, 0x20f, 0x217, 0x20c, 0x214, 0x216, 0x210, 0x215, 0x20e, 0x20d, 0x213, 0x206,
            0x205, 0x20b, 0x208, 0x200, 0x20a, 0x204, 0x209, 0x201, 0x202, 0x207};
        std::map<fabric::GlobalPortId, fabric::GlobalPortId> proxyMap;
        if (enableProxy) {
            const int bot1 = mems[94].die;
            const auto &extProxy = intlv->die7ProxyForDie0Ha();
            for (int i = 0; i < 94; ++i) {
                const fabric::GlobalPortId d0 = mems[static_cast<std::size_t>(i)];
                const std::uint32_t p7 = extProxy.size() == 94 ? extProxy[static_cast<std::size_t>(i)]
                                                               : kDie7ProxyForDie0Ha[i];
                const fabric::GlobalPortId d7{bot1, p7};
                proxyMap[d0] = d7;
                proxyMap[d7] = d0;
            }
        }
        for (const ring::LinkDef &l : mrf->topology().links) {
            if (!l.ioPort) continue;
            const int die = l.die[l.topSide];
            const int botDie = l.die[1 - l.topSide];
            memsim::ICocNode *cn = nullptr;
            auto &e = nodes.adopt(
                memsim::createCocNode(cp, static_cast<std::uint32_t>(cocNodes.size()), &cn, intlv, die));
            for (std::uint32_t p : l.ports[l.topSide]) nodes.bind(e, *fab.port(fabric::GlobalPortId{die, p}));
            nodes.bind(e, *fab.port(fabric::GlobalPortId{die, *l.ioPort}));
            if (dfw.enabled) cn->setDfwEnabled(true);
            if (dfw.enabled && (spec.lockSensor() || dfw.lock_sensor)) {
                const int t1 = spec.lockWatermark(0), t2 = spec.lockWatermark(1), t3 = spec.lockWatermark(2);
                if (!(t1 < t2 && t2 < t3)) throw std::runtime_error("CoreProtocol: dfw.lk1 < dfw.lk2 < dfw.lk3 required");
                cn->setDfwLockLevel(true, t1, t2, t3);
            }
            if (enableProxy) {
                cn->setProxyRouter(botDie, [proxyMap](const fabric::GlobalPortId &home) -> fabric::GlobalPortId {
                    auto it = proxyMap.find(home);
                    return it != proxyMap.end() ? it->second : fabric::GlobalPortId{};
                });
            }
            cocNodes.push_back(cn);
        }
        if (cocNodes.empty())
            throw std::runtime_error("CoreProtocol: coc=on needs system links with an IO port (link ... io=<port>)");
    }
    nodes.finalize(kernel);

    // Optional ESL-compatible flit trace (flit.csv, pkg.csv, exc.csv).
    std::unique_ptr<fabric::FlitTrace> flitTrace;
    if (spec.str("trace", spec.kv.count("stim") ? "on" : "off") == "on") {
        std::string dir = spec.str("traceDir", "");
        if (dir.empty()) dir = (std::filesystem::path(resultsDir.empty() ? "." : resultsDir) / "trace").string();
        double w0 = -1.0, w1 = -1.0;
        const std::string win = spec.str("traceWindowNs", "");
        if (!win.empty()) {
            const auto pos = win.find(':');
            if (pos == std::string::npos)
                throw std::runtime_error("CoreProtocol: traceWindowNs must be '<start>:<end>', got: " + win);
            w0 = std::stod(win.substr(0, pos));
            w1 = std::stod(win.substr(pos + 1));
        }
        flitTrace = std::make_unique<fabric::FlitTrace>(dir, w0, w1);
        if (intlv) {
            flitTrace->setRouteLookup([intlv](std::uint64_t addr) -> fabric::TraceRouteInfo {
                fabric::TraceRouteInfo info;
                try {
                    const memsim::DawResult d = intlv->daw(addr);
                    info.valid = true;
                    info.haId = d.haId;
                    info.haPipeId = d.haPipId;
                    info.partitionId = d.partitionId;
                    info.cobSuperPipeId = d.cobSuperPipeId;
                    info.cobRingPortIdx = d.cobRingPortIdx;
                    info.cocLocalSetId = d.cocLocalSetId;
                    info.hhaBank = d.hhaBank;
                    info.l3tCqId = d.l3tCqId;
                    info.ioPortId = d.ioPortId;
                } catch (const std::exception &) {
                }
                return info;
            });
        }
        mrf->setFlitTrace(flitTrace.get());
    }

    std::unique_ptr<fabric::CalibTrace> calibTrace;
    if (spec.str("calibTrace", "off") == "on") {
        std::string dir = spec.str("traceDir", "");
        if (dir.empty()) dir = (std::filesystem::path(resultsDir.empty() ? "." : resultsDir) / "trace").string();
        double w0 = -1.0, w1 = -1.0;
        const std::string win = spec.str("traceWindowNs", "");
        if (!win.empty()) {
            const auto pos = win.find(':');
            if (pos == std::string::npos)
                throw std::runtime_error("CoreProtocol: traceWindowNs must be '<start>:<end>', got: " + win);
            w0 = std::stod(win.substr(0, pos));
            w1 = std::stod(win.substr(pos + 1));
        }
        calibTrace = std::make_unique<fabric::CalibTrace>(dir, w0, w1);
    }

    // Optional measured-window trace: completion bytes per top die (sorted die id).
    // Reading counters does not change scheduling, so statistics stay bit-identical.
    struct BwSnap {
        fabric::Tick tick = 0;
        std::vector<std::int64_t> rd;
        std::vector<std::int64_t> wr;
    };
    std::vector<BwSnap> bwSnaps;
    const double bwSampleNs = spec.num("bwSampleNs", 0);
    const fabric::Tick bwStep = bwSampleNs > 0 ? std::max<fabric::Tick>(1, fabric::nsToTicks(bwSampleNs)) : 0;
    fabric::Tick bwNext = 0;
    std::vector<int> bwDieIds;
    std::vector<std::vector<coresim::ICoreNode *>> bwGroups;
    if (bwStep != 0) {
        std::map<int, std::vector<coresim::ICoreNode *>> byDie;
        for (std::size_t i = 0; i < coreNodes.size(); ++i) {
            const int die = cores[i][0]->info().id.die;
            byDie[die].push_back(coreNodes[i]);
        }
        for (auto &kv : byDie) {
            bwDieIds.push_back(kv.first);
            bwGroups.push_back(std::move(kv.second));
        }
    }
    auto takeBw = [&](fabric::Tick now) {
        BwSnap s;
        s.tick = now;
        s.rd.resize(bwGroups.size(), 0);
        s.wr.resize(bwGroups.size(), 0);
        for (std::size_t g = 0; g < bwGroups.size(); ++g) {
            std::int64_t rd = 0, wr = 0;
            for (auto *c : bwGroups[g]) {
                const coresim::CoreCounters &ct = c->counters();
                rd += ct.bytesRead;
                wr += ct.bytesWritten;
            }
            s.rd[g] = rd;
            s.wr[g] = wr;
        }
        if (!bwSnaps.empty() && bwSnaps.back().tick == now) bwSnaps.back() = std::move(s);
        else bwSnaps.push_back(std::move(s));
    };

    std::unique_ptr<coresim::RoundRobinDispatcher> disp;
    if (!stimMode) {
        disp = std::make_unique<coresim::RoundRobinDispatcher>(table, coreNodes, /*pauseAfterWarmup=*/table.hasWarmup());
        disp->start();
    }
    const fabric::Tick limit = fabric::nsToTicks(spec.num("maxNs", 1e7));
    int steps = 0;
    fabric::Tick measureStart = 0;
    double warmupNs = 0;
    bool warmupDrained = false;
    if (disp && disp->hasWarmup()) {
        kernel.runUntil([&] { return ++steps % 64 == 0 && disp->warmupDone() && !nodes.busy() && fab.quiescent(); },
                        limit);
        warmupDrained = disp->warmupDone() && !nodes.busy() && fab.quiescent();
        if (warmupDrained) {
            measureStart = kernel.now();
            warmupNs = fabric::ticksToNs(measureStart);
            for (auto *c : coreNodes) c->resetCounters();
            for (auto *c : cocNodes) c->resetCounters();
            for (auto *h : haNodes) h->resetCounters();
            if (intlv) *intlvCtr = memsim::IntlvCounters(*intlv);
            fab.resetStats();
            disp->startMeasured();
        }
    }
    if (stimMode) {
        const fabric::Tick progStep = fabric::nsToTicks(5000.0);
        fabric::Tick nextProg = progStep;
        kernel.runUntil(
            [&] {
                if (++steps % 64 != 0) return false;
                const fabric::Tick now = kernel.now();
                if (now >= nextProg) {
                    std::size_t inj = 0, pend = 0;
                    for (auto *sc : stimCores) {
                        inj += sc->injected();
                        pend += sc->pending();
                    }
                    std::cerr << "[progress] t=" << fabric::ticksToNs(now)
                              << "ns stimInj=" << inj << " stimPend=" << pend
                              << " inFlight=" << fab.inFlight() << std::endl;
                    while (nextProg <= now) nextProg += progStep;
                }
                return !nodes.busy() && fab.quiescent();
            },
            limit);
    } else if (!disp->hasWarmup() || warmupDrained) {
        if (bwStep != 0) {
            bwNext = measureStart + bwStep;
            takeBw(measureStart);
        }
        kernel.runUntil(
            [&] {
                if (bwStep != 0) {
                    const fabric::Tick now = kernel.now();
                    if (now >= bwNext) {
                        takeBw(now);
                        while (bwNext <= now) bwNext += bwStep;
                    }
                }
                return ++steps % 64 == 0 && disp->done() && !nodes.busy() && fab.quiescent();
            },
            limit);
        if (bwStep != 0) takeBw(kernel.now());
    }
    if (bwStep != 0 && !resultsDir.empty() && !bwSnaps.empty()) {
        std::ofstream out(std::filesystem::path(resultsDir) / "group_bw.csv");
        out << "# measured-window completion bytes. g0..g" << (bwDieIds.empty() ? 0 : bwDieIds.size() - 1)
            << " = top dies";
        for (std::size_t g = 0; g < bwDieIds.size(); ++g) out << (g == 0 ? " " : ",") << bwDieIds[g];
        out << ".\n";
        out << "# t_ns is time since the measured segment started. Bandwidth = delta bytes / delta ns (GB/s).\n";
        out << "t_ns";
        for (std::size_t g = 0; g < bwGroups.size(); ++g) out << " g" << g << "_rd g" << g << "_wr";
        out << "\n";
        out.setf(std::ios::fixed);
        out.precision(3);
        for (const BwSnap &s : bwSnaps) {
            out << fabric::ticksToNs(s.tick - measureStart);
            for (std::size_t g = 0; g < bwGroups.size(); ++g) out << " " << s.rd[g] << " " << s.wr[g];
            out << "\n";
        }
    }

    CoreRunResult res;
    res.drained = (disp ? disp->done() : true) && !nodes.busy() && fab.quiescent();
    fabric::Stats &s = res.stats;
    const double ns = fabric::ticksToNs(kernel.now() - measureStart);
    s.set("simulatedNs", ns);
    if (disp && disp->hasWarmup()) {
        s.set("warmupNs", warmupNs);
        s.set("warmupBlocks", static_cast<double>(disp->warmupTotal()));
    }
    s.set("drained", res.drained ? 1 : 0);
    s.set("cores", static_cast<double>(stimMode ? stimCores.size() : coreNodes.size()));
    s.set("memories", static_cast<double>(memPorts.size()));
    s.set("tasks", static_cast<double>(table.tasks.size()));
    s.set("blocksTotal", disp ? static_cast<double>(disp->hasWarmup() ? disp->measuredTotal() : disp->total()) : 0.0);
    s.set("blocksDispatched", disp ? static_cast<double>(disp->dispatched()) : 0.0);
    s.set("bytesReadExpected", static_cast<double>(table.measuredReadBytes()));
    s.set("bytesWrittenExpected", static_cast<double>(table.measuredWriteBytes()));
    // tlm / cycle memories answer after a fixed latency with unlimited
    // bandwidth (all back pressure comes from the NoC); mem=ha models the HA.
    s.set("memoryBandwidthModelled", haNodes.empty() ? 0 : 1);
    coresim::CoreCounters total;
    for (auto *c : coreNodes) total.merge(c->counters());
    if (stimMode) {
        for (auto *sc : stimCores) total.merge(sc->counters());
    }
    total.write(s, "");
    const double coreCycles = ns * params.num("core_ghz", 1.5);
    s.set("cubeUtilization",
          (coreCycles > 0 && !coreNodes.empty())
              ? static_cast<double>(total.cubeBusyCycles) / (coreCycles * static_cast<double>(coreNodes.size()))
              : 0.0);
    if (!cocNodes.empty()) {
        s.set("cocNodes", static_cast<double>(cocNodes.size()));
        memsim::CocCounters cocTotal;
        for (auto *c : cocNodes) cocTotal.merge(c->counters());
        cocTotal.write(s, "coc");
    }
    if (!haNodes.empty()) {
        s.set("haNodes", static_cast<double>(haNodes.size()));
        memsim::HaCounters haTotal;
        for (auto *h : haNodes) haTotal.merge(h->counters());
        haTotal.write(s, "ha");
    }
    if (intlv) intlvCtr->write(s, "intlv");
    if (stimMode) {
        std::size_t inj = 0, pend = 0, resp = 0;
        for (auto *sc : stimCores) {
            inj += sc->injected();
            pend += sc->pending();
            resp += sc->responses().size();
        }
        s.set("stimCores", static_cast<double>(stimCores.size()));
        s.set("stimInjected", static_cast<double>(inj));
        s.set("stimPending", static_cast<double>(pend));
        s.set("stimResponses", static_cast<double>(resp));
    }
    s.set("inFlightAtEnd", static_cast<double>(fab.inFlight()));
    fab.collectStats(s);
    {
        // The issue-gap histogram is recorded whether or not flow control is on, so a
        // throttled run can be compared with the open one. The rest is dfw state.
        coresim::DfwCoreStats dfwTotal;
        for (auto *c : coreNodes) dfwTotal.merge(c->dfwStats());
        if (dfw.enabled) {
            dfwTotal.write(s);
            std::uint64_t l15Marked = 0;
            for (auto *c : cocNodes) l15Marked += c->dfwL15BeatsMarked();
            s.set("dfwL15BeatsMarked", static_cast<double>(l15Marked));
            if (spec.lockSensor() || dfw.lock_sensor)
                for (int lv = 0; lv < 4; ++lv) {
                    std::uint64_t n = 0;
                    for (auto *c : cocNodes) n += c->dfwLockLevelCount(lv);
                    s.set("dfwLockLv" + std::to_string(lv), static_cast<double>(n));
                }
        } else {
            for (int i = 0; i < 8; ++i)
                s.set("dfwIssueGap" + std::to_string(i), static_cast<double>(dfwTotal.issueGapHist[i]));

        }
    }
    if (spec.num("percore", 0) != 0)
        for (auto *c : coreNodes) c->collectStats(s, "core" + std::to_string(c->coreId()) + "_");
    if (spec.num("percoc", 0) != 0)
        for (auto *c : cocNodes) c->collectStats(s, "coc" + std::to_string(c->cocId()) + "_");
    if (spec.num("perha", 0) != 0)
        for (auto *h : haNodes) h->collectStats(s, "ha" + std::to_string(h->haId()) + "_");
    if (spec.num("detail", 0) != 0 && !resultsDir.empty()) fab.writeDetail(resultsDir, name);
    if (!res.drained) {
        std::cerr << ">>> WARNING: " << name << " did not finish before maxNs (";
        if (disp) std::cerr << disp->completed() << "/" << disp->total() << " blocks";
        else std::cerr << "stimulus mode, stimPend=" << (s.has("stimPending") ? s.get("stimPending") : 0.0);
        std::cerr << ", inFlight=" << fab.inFlight();
        if (!haNodes.empty()) {
            std::cerr << ", haRxFull=" << (s.has("haRxFull") ? s.get("haRxFull") : 0.0)
                      << ", haPqFull=" << (s.has("haPqFull") ? s.get("haPqFull") : 0.0)
                      << ", haLockFull=" << (s.has("haLockFull") ? s.get("haLockFull") : 0.0)
                      << ", haMergeFull=" << (s.has("haMergeFull") ? s.get("haMergeFull") : 0.0);
        }
        std::cerr << ", sllcTxBlk=" << (s.has("sllcTxBlockedCycles") ? s.get("sllcTxBlockedCycles") : 0.0)
                  << ", dio3dTxBlk=" << (s.has("dio3dTxBlockedCycles") ? s.get("dio3dTxBlockedCycles") : 0.0)
                  << ")" << std::endl;
    }
    if (flitTrace) {
        mrf->setFlitTrace(nullptr);
        flitTrace->flush();
    }
    if (calibTrace) {
        calibTrace->flush();
    }
    return res;
}

CoreRunResult runCoreWorkload(fabric::Fabric &fab, const CoreWorkloadSpec &spec, const std::string &resultsDir,
                              const std::string &name) {
    if (spec.kv.count("stim")) {
        coresim::TaskTable empty;
        return runCoreWorkload(fab, spec, empty, spec.coreParams(), resultsDir, name);
    }
    return runCoreWorkload(fab, spec, coresim::TaskTable::load(spec.str("workload", "")), spec.coreParams(), resultsDir,
                           name);
}

void runMultiRingCoreExperiment(const std::string &systemPath, const CoreWorkloadSpec &spec, int repeat,
                                const std::string &resultsDir) {
    auto topo = ring::MultiDieTopology::load(systemPath);
    if (spec.kv.count("pgVringBoost")) {
        const std::string pb = spec.str("pgVringBoost", "");
        topo->detour.pgVringBoost = (pb == "1" || pb == "true");
    }
    if (spec.kv.count("sllcPackMode")) {
        topo->sllc.txPldPackMode = std::stoi(spec.str("sllcPackMode", ""));
    }
    ring::Mechanisms mech;
    mech.apply(topo->mechanisms);
    if (spec.kv.count("mechanisms")) mech.apply(spec.str("mechanisms", ""));
    const std::string gw = spec.str("gateway", "interleave");
    if (gw != "interleave" && gw != "nearest") throw std::runtime_error("CoreProtocol: gateway must be interleave or nearest");
    ring::MultiRingFabric fab(topo, mech, gw == "nearest" ? ring::GatewaySelect::Nearest : ring::GatewaySelect::Interleave);
    std::string name = "CoreProtocol_" + fab.name() + "_" + spec.tag();
    if (repeat > 0) name += "_Repeat" + std::to_string(repeat);
    std::cerr << ">>> RUNNING " << name << " (mechanisms: " << mech.str() << ")" << std::endl;
    CoreRunResult r = runCoreWorkload(fab, spec, resultsDir, name);
    writeStats(resultsDir, name, r.stats);
}
