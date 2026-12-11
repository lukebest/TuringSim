#include "FabricProtocol.h"
#include "GraphFabric.h"
#include "Utils.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <sstream>

namespace {
const std::vector<std::string> kKeys = {"rate",  "requests", "read",  "size",       "outstanding", "mem",   "memNs",
                                        "reqGHz", "requesters", "maxNs", "mechanisms", "gateway",     "detail",
                                        "memports"};
}

std::map<std::string, std::string> parseKv(const std::string &text, const std::vector<std::string> &keys,
                                           const std::string &who, const std::vector<std::string> &prefixes) {
    std::map<std::string, std::string> kv;
    std::istringstream in(text);
    std::string tok;
    while (in >> tok) {
        auto eq = tok.find('=');
        if (eq == std::string::npos) throw std::runtime_error(who + ": expected key=value, got '" + tok + "'");
        std::string k = tok.substr(0, eq), v = tok.substr(eq + 1);
        bool known = std::find(keys.begin(), keys.end(), k) != keys.end();
        for (const auto &p : prefixes)
            if (k.size() > p.size() && k.compare(0, p.size(), p) == 0) known = true;
        if (!known) throw std::runtime_error(who + ": unknown key '" + k + "'");
        kv[k] = v;
    }
    return kv;
}

FabricTrafficSpec FabricTrafficSpec::parse(const std::string &text) {
    FabricTrafficSpec s;
    s.kv = parseKv(text, kKeys, "FabricProtocol");
    return s;
}

double FabricTrafficSpec::num(const std::string &k, double def) const {
    auto it = kv.find(k);
    if (it == kv.end()) return def;
    try {
        return std::stod(it->second);
    } catch (const std::exception &) {
        throw std::runtime_error("FabricProtocol: '" + k + "' is not a number: " + it->second);
    }
}

std::string FabricTrafficSpec::str(const std::string &k, const std::string &def) const {
    auto it = kv.find(k);
    return it == kv.end() ? def : it->second;
}

std::string FabricTrafficSpec::tag() const {
    std::ostringstream os;
    os << "rate" << num("rate", 0.05) << "_req" << num("requests", 100) << "_read" << num("read", 1.0) << "_"
       << str("mem", "tlm");
    if (kv.count("memports")) os << "_hot" << num("memports", 0);
    if (kv.count("size")) os << "_sz" << num("size", 64);
    if (kv.count("mechanisms")) os << "_mech-" << str("mechanisms", "");
    std::string s = os.str();
    for (char &c : s)
        if (c == ',' || c == '/' || c == ' ') c = '-';
    return s;
}

FabricRunResult runFabricTraffic(fabric::Fabric &fab, const FabricTrafficSpec &spec, std::uint64_t seed,
                                 const std::string &resultsDir, const std::string &name) {
    using namespace endpoints;
    fabric::SimKernel kernel;
    fab.elaborate(kernel);

    auto reqPorts = fab.portsWithRole(fabric::Role::Requester);
    auto memPorts = fab.portsWithRole(fabric::Role::Memory);
    if (reqPorts.empty() || memPorts.empty())
        throw std::runtime_error("FabricProtocol: fabric " + fab.name() + " has no requester or memory ports");
    const int maxReq = static_cast<int>(spec.num("requesters", 0));
    if (maxReq > 0 && maxReq < static_cast<int>(reqPorts.size())) reqPorts.resize(maxReq);

    std::vector<fabric::GlobalPortId> mems;
    for (auto *p : memPorts) mems.push_back(p->info().id);
    // memports=N: hot spot, every requester targets only the first N memories.
    const int hot = static_cast<int>(spec.num("memports", 0));
    if (hot > 0 && hot < static_cast<int>(mems.size())) mems.resize(hot);
    TargetPicker pick = [mems](std::mt19937_64 &rng, const fabric::GlobalPortId &) {
        return mems[std::uniform_int_distribution<std::size_t>(0, mems.size() - 1)(rng)];
    };

    NodeSet nodes(fab);
    RequestStats rstats;
    const double reqGHz = spec.num("reqGHz", 0);
    for (std::size_t i = 0; i < reqPorts.size(); i++) {
        SyntheticRequester::Params p;
        p.ghz = reqGHz > 0 ? reqGHz : reqPorts[i]->info().nocDomain.ghz();
        p.rate = spec.num("rate", 0.05);
        p.readFraction = spec.num("read", 1.0);
        p.maxRequests = static_cast<std::int64_t>(spec.num("requests", 100));
        p.size = static_cast<std::uint32_t>(spec.num("size", 64));
        p.outstanding = static_cast<int>(spec.num("outstanding", 16));
        p.seed = seed * 1000003ull + i;
        auto &r = nodes.add<SyntheticRequester>("req_" + reqPorts[i]->info().name, p, pick, rstats);
        nodes.bind(r, *reqPorts[i]);
    }
    const std::string mem = spec.str("mem", "tlm");
    const double memNs = spec.num("memNs", 50);
    for (auto *mp : memPorts) {
        if (mem == "tlm") {
            nodes.bind(nodes.add<FixedLatencyMemory>("mem_" + mp->info().name, memNs), *mp);
        } else if (mem == "cycle") {
            const double ghz = mp->info().nocDomain.ghz();
            nodes.bind(nodes.add<CycleMemory>("mem_" + mp->info().name, ghz,
                                              static_cast<int>(std::llround(memNs * ghz))),
                       *mp);
        } else {
            throw std::runtime_error("FabricProtocol: mem must be tlm or cycle");
        }
    }
    nodes.finalize(kernel);

    const fabric::Tick limit = fabric::nsToTicks(spec.num("maxNs", 1e7));
    // Check for completion only every few steps; the predicate walks all nodes.
    int steps = 0;
    kernel.runUntil([&] { return ++steps % 64 == 0 && !nodes.busy() && fab.quiescent(); }, limit);

    FabricRunResult res;
    res.drained = !nodes.busy() && fab.quiescent();
    fabric::Stats &s = res.stats;
    s.set("simulatedNs", fabric::ticksToNs(kernel.now()));
    s.set("drained", res.drained ? 1 : 0);
    s.set("requesters", static_cast<double>(reqPorts.size()));
    s.set("memories", static_cast<double>(memPorts.size()));
    rstats.write(s);
    const double done = static_cast<double>(rstats.readsDone + rstats.writesDone);
    const double ns = fabric::ticksToNs(kernel.now());
    s.set("throughputRequestsPerNs", ns > 0 ? done / ns : 0.0);
    s.set("inFlightAtEnd", static_cast<double>(fab.inFlight()));
    fab.collectStats(s);
    if (spec.num("detail", 0) != 0 && !resultsDir.empty()) fab.writeDetail(resultsDir, name);
    if (!res.drained)
        std::cerr << ">>> WARNING: " << name << " did not drain before maxNs (" << fab.inFlight()
                  << " transactions in flight)" << std::endl;
    return res;
}

void writeStats(const std::string &dir, const std::string &name, const fabric::Stats &s) {
    std::string file = (std::filesystem::path(dir) / ("statistics_" + name)).string();
    std::ofstream out = utils::getFileStream(file);
    s.write(out);
    std::cerr << ">>> Created file " << file << std::endl;
}

FabricProtocol::FabricProtocol(const FabricTrafficSpec &spec, const Graph &g, const RoutingAlgorithmCreator &algoc,
                               const ArbiterCreator &arbc, int repeat, const std::string &resultsDir)
    : spec_(spec), g_(g), algoc_(algoc), arbc_(arbc), repeat_(repeat), dir_(resultsDir) {
    // Ring-only keys keep the spec portable across topologies; on a grid they
    // have no meaning (they still distinguish the run name).
    if (spec_.kv.count("mechanisms") || spec_.kv.count("gateway"))
        std::cerr << ">>> NOTE: mechanisms/gateway are ignored on grid topology " << g_.getName() << std::endl;
    auto algo = algoc_(g_);
    auto arb = arbc_(*algo);
    name_ = "FabricProtocol_" + g_.getName() + "_" + algo->getName() + "_" + arb->getName() + "_" + spec_.tag();
    if (repeat_ > 0) name_ += "_Repeat" + std::to_string(repeat_);
}

void FabricProtocol::run() {
    GraphFabric fab(g_, algoc_, arbc_, GraphFabric::Params{});
    result_ = runFabricTraffic(fab, spec_, 42 + repeat_, dir_, name_);
}

void FabricProtocol::writeMetrics() { writeStats(dir_, name_, result_.stats); }

void runMultiRingExperiment(const std::string &systemPath, const FabricTrafficSpec &spec, int repeat,
                            const std::string &resultsDir) {
    auto topo = ring::MultiDieTopology::load(systemPath);
    ring::Mechanisms mech;
    mech.apply(topo->mechanisms);
    if (spec.kv.count("mechanisms")) mech.apply(spec.str("mechanisms", ""));
    const std::string gw = spec.str("gateway", "interleave");
    if (gw != "interleave" && gw != "nearest")
        throw std::runtime_error("FabricProtocol: gateway must be interleave or nearest");
    ring::MultiRingFabric fab(topo, mech, gw == "nearest" ? ring::GatewaySelect::Nearest : ring::GatewaySelect::Interleave);
    std::string name = "FabricProtocol_" + fab.name() + "_" + spec.tag();
    if (repeat > 0) name += "_Repeat" + std::to_string(repeat);
    std::cerr << ">>> RUNNING " << name << " (mechanisms: " << mech.str() << ")" << std::endl;
    FabricRunResult r = runFabricTraffic(fab, spec, 42 + repeat, resultsDir, name);
    writeStats(resultsDir, name, r.stats);
}
