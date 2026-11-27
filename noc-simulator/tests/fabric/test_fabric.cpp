// End-to-end tests of the composable fabric layer on the DV200 multi-ring
// fabric and on the legacy grid engine (GraphFabric).
#include "DijkstraRouting.h"
#include "FabricProtocol.h"
#include "GraphFabric.h"
#include "MinimumAverageArbiter.h"
#include "StripedMesh.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "test_main.h"
#include "test_paths.h"

using namespace fabric;
using endpoints::makeTxn;

namespace {

std::shared_ptr<const ring::MultiDieTopology> dv200() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    return t;
}

// Records deliveries; optionally echoes nothing.
struct Probe : TlmEndpoint {
    using TlmEndpoint::TlmEndpoint;
    std::vector<std::pair<TxnPtr, Tick>> got;
    void onReceive(TxnPtr t, Tick now) override { got.push_back({std::move(t), now}); }
};

// Sends one transaction at `when` from `src` to `dst` on an idle fabric and
// returns the delivery time minus the send time (ns).
double oneShotNs(Fabric &fab, SimKernel &k, NocPort &src, NocPort &dst, Channel ch, std::uint32_t size,
                 Tick when) {
    endpoints::NodeSet nodes(fab);
    auto &a = nodes.add<Probe>("a");
    auto &b = nodes.add<Probe>("b");
    nodes.bind(a, src);
    nodes.bind(b, dst);
    nodes.finalize(k);
    auto t = makeTxn(ch, endpoints::ReadNoSnp, src.info().id, dst.info().id, 1, size);
    a.submit(t, when);
    k.runUntil([&] { return !b.got.empty(); }, when + nsToTicks(100000));
    CHECK_EQ(b.got.size(), std::size_t(1));
    CHECK(b.got[0].first->injected >= when);
    return ticksToNs(b.got[0].second - when);
}

} // namespace

TEST(kernel_two_phase_and_events) {
    SimKernel k;
    struct C : Clocked {
        std::vector<std::string> *log;
        std::string n;
        void evaluate(Cycle c) override { log->push_back(n + "e" + std::to_string(c)); }
        void commit(Cycle c) override { log->push_back(n + "c" + std::to_string(c)); }
    };
    std::vector<std::string> log;
    auto d1 = k.addDomain("a", 1.0), d2 = k.addDomain("b", 0.5);
    C a, b;
    a.log = b.log = &log;
    a.n = "A";
    b.n = "B";
    k.addClocked(d1, &a);
    k.addClocked(d2, &b);
    k.scheduleAt(nsToTicks(2), [&] { log.push_back("ev"); });
    k.runUntil(nsToTicks(2));
    // t=0: both domains; t=1: A only; t=2: event first, then both
    std::vector<std::string> want = {"Ae0", "Be0", "Ac0", "Bc0", "Ae1", "Ac1", "ev", "Ae2", "Be1", "Ac2", "Bc1"};
    CHECK(log == want);
    // same period -> same domain
    CHECK_EQ(k.addDomain("c", 1.0).id, d1.id);
}

TEST(dv200_zero_load_latency_same_ring) {
    // AIC 0x0 (ring0 CS0) -> COC 0x44 (ring0 CS5) on a top die, REQ.
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    SimKernel k;
    fab.elaborate(k);
    NocPort *src = fab.port(GlobalPortId{1, 0x0});
    NocPort *dst = fab.port(GlobalPortId{1, 0x44});
    CHECK(src && dst);
    const auto &mr = *dv200()->die(1).mr;
    const auto &rp = mr.rings[0][0];
    int linkSum = 0;
    for (int cs = 0; cs < 5; cs++) linkSum += rp.linkLatency[cs][1]; // CW hops 0->5
    auto aic = mr.portConfigs.begin()->second; // any; read the two configs below
    const auto &ps = (*mr.portConfigs.at(mr.device(0x0)->cfgPath))[Channel::REQ];
    const auto &pd = (*mr.portConfigs.at(mr.device(0x44)->cfgPath))[Channel::REQ];
    (void)aic;
    const double period = 1.0 / 2.5; // ns
    double ns = oneShotNs(fab, k, *src, *dst, Channel::REQ, 0, 0);
    // send -> bridge consumes on the next edge (1) -> share buffer inLatency ->
    // input head + injection (1) -> links -> eject; the ejected flit is ready
    // outLatency - 1 cycles later (reference tryWayToLocal) and the bridge
    // drains it in the same cycle.
    double expectCycles = 1 + ps.inLatency + 1 + linkSum + (pd.outLatency - 1);
    double gotCycles = ns / period;
    CHECK(std::abs(gotCycles - expectCycles) < 0.01);
    std::cout << "   same-ring REQ: " << gotCycles << " cycles (links " << linkSum << ")" << std::endl;
}

TEST(dv200_zero_load_cross_ring_and_cross_die) {
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    SimKernel k;
    fab.elaborate(k);
    // top die 1 AIC -> bottom HA (3DIO + H/V rings) and back
    NocPort *aic = fab.port(GlobalPortId{1, 0x0});
    NocPort *ha = fab.port(GlobalPortId{0, 0x210});
    CHECK(aic && ha);
    double ns = oneShotNs(fab, k, *aic, *ha, Channel::REQ, 0, 0);
    const auto &io = dv200()->dio3d;
    CHECK(ns > io.transitCycles(Channel::REQ) / io.ghz); // at least the 3DIO transit
    CHECK(ns < 400);
    std::cout << "   AIC->HA REQ: " << ns << " ns" << std::endl;
}

TEST(dv200_conservation_under_load) {
    // Every request completes, all flits are returned (no leak), with every
    // mechanism enabled.
    auto spec = FabricTrafficSpec::parse("rate=1 requests=40 read=0.6 size=256 outstanding=32 memports=8 maxNs=2000000");
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms());
    auto r = runFabricTraffic(fab, spec, 7, "", "t");
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("readsCompleted") + r.stats.get("writesCompleted"), 120.0 * 40);
    CHECK_EQ(r.stats.get("leakedFlits"), 0.0);
    CHECK_EQ(r.stats.get("inFlightAtEnd"), 0.0);
    // congestion actually exercised the mechanisms
    CHECK(r.stats.get("die0_EjectFailures") > 0);
    CHECK(r.stats.get("die0_L1SwapEntries") > 0);
}

TEST(dv200_3dio_stats_consistent) {
    // Every die crossing goes through a 3DIO: flits in = flits out, the
    // transit never beats the zero-load figure, buffers drain.
    auto spec = FabricTrafficSpec::parse("rate=1 requests=20 read=0.6 size=256 outstanding=32 memports=8 maxNs=2000000");
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms());
    auto r = runFabricTraffic(fab, spec, 5, "", "t");
    CHECK(r.drained);
    const Stats &s = r.stats;
    const auto &io = dv200()->dio3d;
    CHECK_EQ(s.get("dio3dInstances"), 48.0);
    CHECK_EQ(s.get("interDieLinks"), 48.0);
    CHECK(s.get("dio3dTransactions") > 0);
    double flits = 0;
    for (Channel ch : {Channel::REQ, Channel::RSP, Channel::SNP, Channel::DAT}) {
        const std::string n = channelName(ch);
        CHECK_EQ(s.get("dio3dFlitsIn_" + n), s.get("dio3dFlitsOut_" + n));
        flits += s.get("dio3dFlitsOut_" + n);
        if (s.get("dio3dFlitsOut_" + n) > 0) CHECK(s.get("averageDio3dTransitCycles_" + n) >= io.transitCycles(ch));
    }
    CHECK(flits >= s.get("dio3dTransactions"));
    CHECK_EQ(s.get("dio3dDatBytes"), std::floor(s.get("dio3dDatBytes") / 128) * 128); // 256 B = 2 full flits
    CHECK(s.get("dio3dTopRxPeak") <= io.creditWindow(dio3d::Top, Channel::REQ));
    CHECK(s.get("dio3dBotRxPeak") <= io.creditWindow(dio3d::Bottom, Channel::REQ));
}

TEST(dv200_mechanisms_off_is_plain_ring) {
    auto spec = FabricTrafficSpec::parse("rate=1 requests=30 read=0.6 size=256 outstanding=32 memports=8 maxNs=2000000");
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    auto r = runFabricTraffic(fab, spec, 7, "", "t");
    CHECK(r.drained);
    for (int d = 0; d <= 6; d++) {
        const std::string p = "die" + std::to_string(d) + "_";
        for (const char *k : {"ItagIssued", "EtagTags", "L1SwapEntries", "L2SwapEntries", "CbusyMarks", "LeafTagsSet"})
            CHECK_EQ(r.stats.get(p + k), 0.0);
    }
    CHECK_EQ(r.stats.get("staticSlotFlits"), 0.0);
    CHECK_EQ(r.stats.get("leakedFlits"), 0.0);
}

TEST(dv200_deterministic) {
    auto spec = FabricTrafficSpec::parse("rate=0.5 requests=20 read=0.7 size=128 memports=16 maxNs=2000000");
    double a, b;
    {
        ring::MultiRingFabric fab(dv200(), ring::Mechanisms());
        a = runFabricTraffic(fab, spec, 3, "", "t").stats.get("averageReadLatencyNs");
    }
    {
        ring::MultiRingFabric fab(dv200(), ring::Mechanisms());
        b = runFabricTraffic(fab, spec, 3, "", "t").stats.get("averageReadLatencyNs");
    }
    CHECK_EQ(a, b);
}

TEST(composability_tlm_vs_cycle_memory) {
    // The same memory behaviour as a TLM node and as a cycle-accurate node
    // must give the same zero-load end-to-end latency.
    auto run = [](const char *mem) {
        auto spec = FabricTrafficSpec::parse(std::string("rate=0.002 requests=5 outstanding=1 requesters=4 memNs=40 mem=") + mem);
        ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
        auto r = runFabricTraffic(fab, spec, 11, "", "t");
        CHECK(r.drained);
        return r.stats;
    };
    Stats tlm = run("tlm"), cyc = run("cycle");
    CHECK_EQ(tlm.get("readsCompleted"), cyc.get("readsCompleted"));
    // memNs=40 at 1.8 GHz = 72 cycles = 40 ns exactly; at most one fabric
    // cycle of edge alignment difference per transaction.
    double diff = std::abs(tlm.get("averageReadLatencyNs") - cyc.get("averageReadLatencyNs"));
    std::cout << "   tlm " << tlm.get("averageReadLatencyNs") << " ns, cycle " << cyc.get("averageReadLatencyNs")
              << " ns" << std::endl;
    CHECK(diff <= 1.0);
}

TEST(composability_mixed_nodes) {
    // Cycle-accurate requesters + half TLM / half cycle memories on one fabric.
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms());
    SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    endpoints::RequestStats st;
    auto mems = fab.portsWithRole(Role::Memory);
    std::vector<GlobalPortId> ids;
    for (auto *m : mems) ids.push_back(m->info().id);
    auto pick = [ids](std::mt19937_64 &rng, const GlobalPortId &) {
        return ids[std::uniform_int_distribution<std::size_t>(0, ids.size() - 1)(rng)];
    };
    int i = 0;
    for (auto *p : fab.portsWithRole(Role::Requester)) {
        endpoints::SyntheticRequester::Params rp;
        rp.ghz = 1.5; // AIC clock, different from the 2.5 GHz top NoC
        rp.rate = 0.05;
        rp.maxRequests = 10;
        rp.readFraction = 0.5;
        rp.seed = i++;
        nodes.bind(nodes.add<endpoints::SyntheticRequester>("r" + std::to_string(i), rp, pick, st), *p);
    }
    for (std::size_t m = 0; m < mems.size(); m++) {
        if (m % 2) nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("m" + std::to_string(m), 30.0), *mems[m]);
        else nodes.bind(nodes.add<endpoints::CycleMemory>("m" + std::to_string(m), 1.8, 54), *mems[m]);
    }
    nodes.finalize(k);
    int steps = 0;
    k.runUntil([&] { return ++steps % 64 == 0 && !nodes.busy() && fab.quiescent(); }, nsToTicks(1e6));
    CHECK_EQ(st.readsDone + st.writesDone, std::int64_t(120 * 10));
}

TEST(multi_clock_link_crossing) {
    // A DAT transfer from a top die to the bottom die crosses three clock
    // domains (2.5 GHz top NoC, 2.5 GHz 3DIO, 1.8 GHz bottom NoC). The total
    // time must be at least the sum of the static parts in their own clocks.
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    SimKernel k;
    fab.elaborate(k);
    NocPort *aic = fab.port(GlobalPortId{1, 0x2});
    NocPort *ha = fab.port(GlobalPortId{0, 0x230});
    double ns = oneShotNs(fab, k, *aic, *ha, Channel::DAT, 512, nsToTicks(3.3));
    // 3DIO: first flit after the DAT transit, then one 128 B flit per cycle.
    const auto &io = dv200()->dio3d;
    double linkNs = (io.transitCycles(Channel::DAT) + 512.0 / 128 - 1) / io.ghz;
    CHECK(ns > linkNs);
    std::cout << "   512B DAT top->bottom: " << ns << " ns (link part " << linkNs << " ns)" << std::endl;
}

TEST(topology_swap_same_traffic) {
    // The same FabricProtocol spec on the multi-ring chip and on grid
    // topologies of the existing deflection engine.
    const std::string text = "rate=0.1 requests=20 read=0.7 size=128 maxNs=2000000";
    auto spec = FabricTrafficSpec::parse(text);
    RoutingAlgorithmCreator algoc = [](const Graph &g) { return std::make_unique<DijkstraRouting>(g); };
    ArbiterCreator arbc = [](RoutingAlgorithm &a) { return std::make_unique<MinimumAverageArbiter>(a); };
    // Mesh is all MeshCore, so it has no memory ports. StripedMesh keeps
    // the core/memory stripe the traffic generator needs.
    StripedMesh striped(8, 8);
    for (const Graph *g : {static_cast<const Graph *>(&striped)}) {
        GraphFabric fab(*g, algoc, arbc, GraphFabric::Params{});
        auto r = runFabricTraffic(fab, spec, 5, "", "t");
        CHECK(r.drained);
        CHECK_EQ(r.stats.get("readsCompleted") + r.stats.get("writesCompleted"), 20.0 * g->cores.size());
    }
    ring::MultiRingFabric ringFab(dv200(), ring::Mechanisms());
    auto r = runFabricTraffic(ringFab, spec, 5, "", "t");
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("readsCompleted") + r.stats.get("writesCompleted"), 20.0 * 120);
}

TEST(graph_fabric_matches_request_protocol_latency) {
    // One packet core -> MC on an idle mesh through GraphFabric takes exactly
    // the hop count + 1 cycles of the existing engine (delivery = arrival + 1).
    StripedMesh mesh(6, 6);
    RoutingAlgorithmCreator algoc = [](const Graph &g) { return std::make_unique<DijkstraRouting>(g); };
    ArbiterCreator arbc = [](RoutingAlgorithm &a) { return std::make_unique<MinimumAverageArbiter>(a); };
    GraphFabric fab(mesh, algoc, arbc, GraphFabric::Params{});
    SimKernel k;
    fab.elaborate(k);
    NocPort *src = fab.port(GlobalPortId{0, static_cast<std::uint32_t>(mesh.cores[0])});
    NocPort *dst = fab.port(GlobalPortId{0, static_cast<std::uint32_t>(mesh.memoryControllers.back())});
    double ns = oneShotNs(fab, k, *src, *dst, Channel::REQ, 0, 0);
    auto a = mesh.coordinates[mesh.cores[0]], b = mesh.coordinates[mesh.memoryControllers.back()];
    int hops = std::abs(a.first - b.first) + std::abs(a.second - b.second);
    // staging edge + injection + hops (Mesh sets ejectionLatency = 0)
    CHECK(ns >= hops);
    CHECK(ns <= hops + 3);
}
