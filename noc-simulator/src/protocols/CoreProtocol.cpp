#include "CoreProtocol.h"
#include "FabricProtocol.h"
#include "coresim/api/CoreNodeIf.h"
#include "coresim/api/Dispatcher.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/CocNodeIf.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/api/Interleave.h"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <sstream>

namespace {
const std::vector<std::string> kKeys = {"workload", "corecfg", "cores",  "mem",    "memNs", "maxNs",  "mechanisms",
                                        "gateway",  "detail",  "percore", "coc",   "coccfg", "percoc", "hacfg", "perha", "l2cfg", "hbmcfg", "intlv", "dawcfg"};
const std::string kCorePrefix = "core.";
const std::string kCocPrefix = "coc.";
const std::string kHaPrefix = "ha.";
const std::string kL2bPrefix = "l2b.";
const std::string kHbmPrefix = "hbm.";
const std::string kDawPrefix = "daw.";
} // namespace

CoreWorkloadSpec CoreWorkloadSpec::parse(const std::string &text) {
    CoreWorkloadSpec s;
    s.kv = parseKv(text, kKeys, "CoreProtocol", {kCorePrefix, kCocPrefix, kHaPrefix, kL2bPrefix, kHbmPrefix, kDawPrefix});
    if (!s.kv.count("workload")) throw std::runtime_error("CoreProtocol: missing key 'workload'");
    const std::string coc = s.str("coc", "off");
    if (coc != "on" && coc != "off") throw std::runtime_error("CoreProtocol: coc must be on or off");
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
    os << std::filesystem::path(str("workload", "")).stem().string() << "_cores" << num("cores", 0) << "_"
       << str("mem", "tlm");
    if (!haEnabled()) os << num("memNs", 50);
    if (!dawEnabled()) os << "_modulo";
    for (const auto &e : kv)
        if (e.first.compare(0, kDawPrefix.size(), kDawPrefix) == 0) os << "_daw-" << e.first.substr(kDawPrefix.size()) << e.second;
    if (kv.count("mechanisms")) os << "_mech-" << str("mechanisms", "");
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
    std::string s = os.str();
    for (char &c : s)
        if (c == ',' || c == '/' || c == ' ' || c == '=') c = '-';
    return s;
}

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
    const coresim::AddressMap &amap = *amapPtr;
    std::map<fabric::GlobalPortId, std::uint32_t> haIndex;
    for (std::size_t i = 0; i < mems.size(); i++) haIndex[mems[i]] = static_cast<std::uint32_t>(i);

    NodeSet nodes(fab);
    std::vector<coresim::ICoreNode *> coreNodes;
    for (std::size_t i = 0; i < cores.size(); i++) {
        coresim::ICoreNode *cn = nullptr;
        auto &e = nodes.adopt(coresim::createCoreNode(params, static_cast<std::uint32_t>(i), amap, &cn));
        nodes.bind(e, *cores[i][0]);
        nodes.bind(e, *cores[i][1]);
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
        for (const ring::LinkDef &l : mrf->topology().links) {
            if (!l.ioPort) continue;
            const int die = l.die[l.topSide];
            memsim::ICocNode *cn = nullptr;
            auto &e = nodes.adopt(memsim::createCocNode(cp, static_cast<std::uint32_t>(cocNodes.size()), &cn, intlv));
            for (std::uint32_t p : l.ports[l.topSide]) nodes.bind(e, *fab.port(fabric::GlobalPortId{die, p}));
            nodes.bind(e, *fab.port(fabric::GlobalPortId{die, *l.ioPort}));
            cocNodes.push_back(cn);
        }
        if (cocNodes.empty())
            throw std::runtime_error("CoreProtocol: coc=on needs system links with an IO port (link ... io=<port>)");
    }
    nodes.finalize(kernel);

    coresim::RoundRobinDispatcher disp(table, coreNodes, /*pauseAfterWarmup=*/table.hasWarmup());
    disp.start();
    const fabric::Tick limit = fabric::nsToTicks(spec.num("maxNs", 1e7));
    int steps = 0;
    fabric::Tick measureStart = 0;
    double warmupNs = 0;
    bool warmupDrained = false;
    if (disp.hasWarmup()) {
        kernel.runUntil([&] { return ++steps % 64 == 0 && disp.warmupDone() && !nodes.busy() && fab.quiescent(); },
                        limit);
        warmupDrained = disp.warmupDone() && !nodes.busy() && fab.quiescent();
        if (warmupDrained) {
            measureStart = kernel.now();
            warmupNs = fabric::ticksToNs(measureStart);
            for (auto *c : coreNodes) c->resetCounters();
            for (auto *c : cocNodes) c->resetCounters();
            for (auto *h : haNodes) h->resetCounters();
            if (intlv) *intlvCtr = memsim::IntlvCounters(*intlv);
            fab.resetStats();
            disp.startMeasured();
        }
    }
    if (!disp.hasWarmup() || warmupDrained) {
        kernel.runUntil([&] { return ++steps % 64 == 0 && disp.done() && !nodes.busy() && fab.quiescent(); }, limit);
    }

    CoreRunResult res;
    res.drained = disp.done() && !nodes.busy() && fab.quiescent();
    fabric::Stats &s = res.stats;
    const double ns = fabric::ticksToNs(kernel.now() - measureStart);
    s.set("simulatedNs", ns);
    if (disp.hasWarmup()) {
        s.set("warmupNs", warmupNs);
        s.set("warmupBlocks", static_cast<double>(disp.warmupTotal()));
    }
    s.set("drained", res.drained ? 1 : 0);
    s.set("cores", static_cast<double>(coreNodes.size()));
    s.set("memories", static_cast<double>(memPorts.size()));
    s.set("tasks", static_cast<double>(table.tasks.size()));
    s.set("blocksTotal", static_cast<double>(disp.hasWarmup() ? disp.measuredTotal() : disp.total()));
    s.set("blocksDispatched", static_cast<double>(disp.dispatched()));
    s.set("bytesReadExpected", static_cast<double>(table.measuredReadBytes()));
    s.set("bytesWrittenExpected", static_cast<double>(table.measuredWriteBytes()));
    // tlm / cycle memories answer after a fixed latency with unlimited
    // bandwidth (all back pressure comes from the NoC); mem=ha models the HA.
    s.set("memoryBandwidthModelled", haNodes.empty() ? 0 : 1);
    coresim::CoreCounters total;
    for (auto *c : coreNodes) total.merge(c->counters());
    total.write(s, "");
    const double coreCycles = ns * params.num("core_ghz", 1.5);
    s.set("cubeUtilization", coreCycles > 0 ? static_cast<double>(total.cubeBusyCycles) /
                                                  (coreCycles * static_cast<double>(coreNodes.size()))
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
    s.set("inFlightAtEnd", static_cast<double>(fab.inFlight()));
    fab.collectStats(s);
    if (spec.num("percore", 0) != 0)
        for (auto *c : coreNodes) c->collectStats(s, "core" + std::to_string(c->coreId()) + "_");
    if (spec.num("percoc", 0) != 0)
        for (auto *c : cocNodes) c->collectStats(s, "coc" + std::to_string(c->cocId()) + "_");
    if (spec.num("perha", 0) != 0)
        for (auto *h : haNodes) h->collectStats(s, "ha" + std::to_string(h->haId()) + "_");
    if (spec.num("detail", 0) != 0 && !resultsDir.empty()) fab.writeDetail(resultsDir, name);
    if (!res.drained)
        std::cerr << ">>> WARNING: " << name << " did not finish before maxNs (" << disp.completed() << "/"
                  << disp.total() << " blocks, " << fab.inFlight() << " transactions in flight)" << std::endl;
    return res;
}

CoreRunResult runCoreWorkload(fabric::Fabric &fab, const CoreWorkloadSpec &spec, const std::string &resultsDir,
                              const std::string &name) {
    return runCoreWorkload(fab, spec, coresim::TaskTable::load(spec.str("workload", "")), spec.coreParams(), resultsDir,
                           name);
}

void runMultiRingCoreExperiment(const std::string &systemPath, const CoreWorkloadSpec &spec, int repeat,
                                const std::string &resultsDir) {
    auto topo = ring::MultiDieTopology::load(systemPath);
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
