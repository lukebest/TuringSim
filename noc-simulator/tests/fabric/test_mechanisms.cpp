// P2 mechanism tests on small hand-written ring topologies. Each test builds
// a scenario that must trigger exactly one mechanism and checks its counters
// plus conservation (every request completes, no flit leaks).
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "test_main.h"
#include "test_paths.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <cstdio>

namespace fs = std::filesystem;
using namespace fabric;

namespace {

std::string portToml(const std::map<std::string, std::string> &over) {
    std::map<std::string, std::string> kv = {
        {"insertAfterRemoval", "true"}, {"shareBufferEn", "true"},  {"singleSplitEn", "false"},
        {"doubleSplitEn", "false"},     {"shareBufferDepth", "8"},  {"maxSplitNum", "1"},
        {"inLatency", "0"},             {"outLatency", "1"},        {"outputBufferDepth", "4"},
        {"itagThreshold", "64"},
    };
    for (auto &o : over) kv[o.first] = o.second;
    std::string s = "[common]\n";
    for (auto &e : kv) s += e.first + " = " + e.second + "\n";
    return s;
}

std::string rbrgToml() {
    return "[common]\ninsertAfterRemoval = true\nshareBufferEn = false\nsingleSplitEn = true\n"
           "splitBufferDepth = 4\nmaxSplitNum = 1\ninLatency = 0\noutLatency = 1\noutputBufferDepth = 4\n";
}

struct Dev {
    std::string kind; // AIC (requester) or HA (memory)
    unsigned port;
    int ring, cs;
    std::string cfg;
};

struct Scenario {
    int rings = 1, hRings = 1, csNum = 12;
    int etagReserveCycle = 0;
    bool halfRing = false;
    std::string swapMain;
    std::vector<std::string> extraRingLines;
    std::vector<std::string> extraManyringLines;
    std::vector<std::array<int, 4>> cps; // ringA csA ringB csB
    std::vector<Dev> devs;
    std::map<std::string, std::string> cfgs; // file name -> text

    std::string write(const std::string &tag) const {
        fs::path dir = fs::temp_directory_path() / ("noc_mech_" + tag);
        fs::remove_all(dir);
        fs::create_directories(dir / "ring_cfg");
        for (int r = 0; r < rings; r++) {
            std::ofstream f(dir / "ring_cfg" / ("Network_parameter" + std::to_string(r) + ".csv"));
            f << "CS_NUM " << csNum << "\nNode_list";
            for (int i = 0; i < csNum; i++) f << ' ' << i;
            if (halfRing) {
                f << "\nTopology HalfRing\n";
                for (int i = 0; i < csNum - 1; i++) f << "Link (CS " << i << " 1) (CS " << (i + 1) << " 0) 1\n";
            } else {
                f << "\nTopology FullRing\n";
                for (int i = 0; i < csNum; i++) f << "Link (CS " << i << " 1) (CS " << (i + 1) % csNum << " 0) 1\n";
            }
            for (const auto &l : extraRingLines) f << l << "\n";
        }
        std::ofstream(dir / "ring_cfg" / "Network_parameter_common.csv") << "etagReserveCycle " << etagReserveCycle << "\n";
        for (auto &c : cfgs) std::ofstream(dir / "ring_cfg" / c.first) << c.second;
        std::ofstream(dir / "ring_cfg" / "port_rb.toml") << rbrgToml();
        std::ofstream m(dir / "ring_cfg" / "manyring.csv");
        m << "sub_channel_cnt req 1 rsp 1 snp 1 dat 1\nring_cnt " << rings << "\nHring_cnt " << hRings << "\n";
        if (!swapMain.empty()) m << "swapMainRing " << swapMain << "\n";
        for (auto &cp : cps)
            m << "ConnectPoint " << cp[0] << ' ' << cp[1] << " UP " << cp[2] << ' ' << cp[3] << " UP port_rb.toml port_rb.toml\n";
        for (auto &d : devs) {
            m << "ConnectDev " << d.kind << ' ' << d.port;
            for (int c = 0; c < 4; c++) m << ' ' << d.ring << ' ' << d.cs << " UP";
            m << ' ' << d.cfg << "\n";
        }
        for (const auto &l : extraManyringLines) m << l << "\n";
        m.close();
        std::ofstream s(dir / "system.cfg");
        s << "die 0 tiny ring_cfg/manyring.csv 1.0 64 any\nrole AIC requester\nrole HA memory\n";
        return (dir / "system.cfg").string();
    }
};

// TLM memory that accepts one request every `gap` ns (models a slow device
// that back-pressures the fabric) and answers reads after `latency` ns.
struct SlowMemory : endpoints::FixedLatencyMemory {
    SlowMemory(std::string n, double latency, double gap) : FixedLatencyMemory(std::move(n), latency), gap_(gap) {}
    bool canAccept(const Transaction &) override { return kernel_->now() >= nextOk_; }
    void onReceive(TxnPtr t, Tick now) override {
        nextOk_ = now + nsToTicks(gap_);
        FixedLatencyMemory::onReceive(std::move(t), now);
    }
    double gap_;
    Tick nextOk_ = 0;
};

struct Result {
    Stats s;
    endpoints::RequestStats r;
    bool drained;
    std::int64_t expected;
};

Result run(const std::string &system, ring::Mechanisms mech, double rate, std::int64_t perReq, std::uint32_t size,
           double readFrac, std::map<unsigned, double> slowGapNs = {}) {
    auto topo = ring::MultiDieTopology::load(system);
    ring::MultiRingFabric fab(topo, mech);
    SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    Result res;
    auto mems = fab.portsWithRole(Role::Memory);
    std::vector<GlobalPortId> ids;
    for (auto *m : mems) ids.push_back(m->info().id);
    auto pick = [ids](std::mt19937_64 &rng, const GlobalPortId &) {
        return ids[std::uniform_int_distribution<std::size_t>(0, ids.size() - 1)(rng)];
    };
    int i = 0;
    auto reqs = fab.portsWithRole(Role::Requester);
    for (auto *p : reqs) {
        endpoints::SyntheticRequester::Params rp;
        rp.ghz = 1.0;
        rp.rate = rate;
        rp.maxRequests = perReq;
        rp.size = size;
        rp.readFraction = readFrac;
        rp.outstanding = 64;
        rp.seed = 100 + i++;
        nodes.bind(nodes.add<endpoints::SyntheticRequester>("r" + std::to_string(i), rp, pick, res.r), *p);
    }
    for (auto *m : mems) {
        auto it = slowGapNs.find(m->info().id.port);
        if (it != slowGapNs.end())
            nodes.bind(nodes.add<SlowMemory>("m" + m->info().name, 20.0, it->second), *m);
        else
            nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("m" + m->info().name, 20.0), *m);
    }
    nodes.finalize(k);
    int steps = 0;
    k.runUntil([&] { return ++steps % 32 == 0 && !nodes.busy() && fab.quiescent(); }, nsToTicks(5e6));
    res.drained = !nodes.busy() && fab.quiescent();
    fab.collectStats(res.s);
    res.expected = static_cast<std::int64_t>(reqs.size()) * perReq;
    return res;
}

void checkConserved(const Result &r) {
    if (!r.drained) {
        std::ostringstream os;
        r.s.write(os);
        std::fprintf(stderr, "not drained: done=%lld/%lld\n%s\n", (long long)(r.r.readsDone + r.r.writesDone),
                     (long long)r.expected, os.str().c_str());
    }
    CHECK(r.drained);
    CHECK_EQ(r.r.readsDone + r.r.writesDone, r.expected);
    CHECK_EQ(r.s.get("leakedFlits"), 0.0);
}

} // namespace

TEST(mech_itag_starvation) {
    // Requesters at CS1..5 all send clockwise to the memory at CS8. The
    // upstream CS1 always finds an empty slot and starves CS2..5 until they
    // i-tag a passing flit and take over its slot when it comes back.
    Scenario sc;
    sc.cfgs["aic.toml"] = portToml({{"itagThreshold", "4"}});
    sc.cfgs["ha.toml"] = portToml({{"outputBufferDepth", "8"}});
    for (int cs = 1; cs <= 5; cs++) sc.devs.push_back({"AIC", static_cast<unsigned>(cs), 0, cs, "aic.toml"});
    sc.devs.push_back({"HA", 0x200, 0, 8, "ha.toml"});
    auto sys = sc.write("itag");
    auto on = run(sys, ring::Mechanisms(), 1.0, 200, 64, 1.0);
    checkConserved(on);
    CHECK(on.s.get("die0_ItagIssued") > 0);
    CHECK(on.s.get("die0_ItagReplaced") > 0);
    // tags are either replaced or cancelled; at most one live tag per CS
    CHECK(on.s.get("die0_ItagReplaced") + on.s.get("die0_ItagCancelled") >= on.s.get("die0_ItagIssued") - 5);
    auto off = run(sys, ring::Mechanisms::none(), 1.0, 200, 64, 1.0);
    checkConserved(off);
    CHECK_EQ(off.s.get("die0_ItagIssued"), 0.0);
    // starvation relief: the worst request injection delay improves
    CHECK(on.r.injectDelayNs.max <= off.r.injectDelayNs.max);
}

TEST(mech_etag_reserve_window) {
    // A slow memory (1 request per 6 ns) with a 1-entry output buffer is hit
    // from both directions: ejection fails, flits tag the NI, and freed slots
    // are granted only inside the etagReserveCycle window.
    auto make = [](int window) {
        Scenario sc;
        sc.etagReserveCycle = window;
        sc.cfgs["aic.toml"] = portToml({});
        sc.cfgs["ha.toml"] = portToml({{"outputBufferDepth", "2"}});
        for (int cs : {1, 2, 3, 9, 10, 11}) sc.devs.push_back({"AIC", static_cast<unsigned>(cs), 0, cs, "aic.toml"});
        sc.devs.push_back({"HA", 0x200, 0, 6, "ha.toml"});
        return sc.write("etag" + std::to_string(window));
    };
    auto w0 = run(make(0), ring::Mechanisms(), 0.5, 60, 64, 1.0, {{0x200, 6.0}});
    auto w10 = run(make(10), ring::Mechanisms(), 0.5, 60, 64, 1.0, {{0x200, 6.0}});
    checkConserved(w0);
    checkConserved(w10);
    CHECK(w0.s.get("die0_EjectFailures") > 0);
    CHECK(w10.s.get("die0_EtagTags") > 0);
    CHECK(w10.s.get("die0_EtagGrants") > w0.s.get("die0_EtagGrants"));
    CHECK(w10.s.get("die0_EtagHits") > 0);
    // every tag ends: hit (consumed), or cleared by timeout
    CHECK(w10.s.get("die0_EtagTimeouts") + w10.s.get("die0_EtagHits") >= w10.s.get("die0_EtagTags") - 2);
}

TEST(mech_l1_swap_enter_exit) {
    // Memory NI with L1 swap enabled; a slow device drives its free output
    // slots below l1SwapOutBufferThLow (enter) and back above ThHigh (exit).
    Scenario sc;
    sc.cfgs["aic.toml"] = portToml({});
    sc.cfgs["ha.toml"] = portToml({{"outputBufferDepth", "4"},
                                    {"l1SwapEn", "true"},
                                    {"l1SwapDirection", "0"},
                                    {"l1SwapOutBufferThLow", "3"},
                                    {"l1SwapOutBufferThHigh", "5"}});
    for (int cs : {1, 2, 3, 9, 10, 11}) sc.devs.push_back({"AIC", static_cast<unsigned>(cs), 0, cs, "aic.toml"});
    sc.devs.push_back({"HA", 0x200, 0, 6, "ha.toml"});
    auto sys = sc.write("l1");
    auto r = run(sys, ring::Mechanisms(), 0.5, 60, 64, 1.0, {{0x200, 4.0}});
    checkConserved(r);
    CHECK(r.s.get("die0_L1SwapEntries") > 0);
    CHECK(r.s.get("die0_L1SwapCycles") > r.s.get("die0_L1SwapEntries"));
    auto off = run(sys, ring::Mechanisms::none(), 0.5, 60, 64, 1.0, {{0x200, 4.0}});
    checkConserved(off);
    CHECK_EQ(off.s.get("die0_L1SwapEntries"), 0.0);
}

TEST(mech_l2_swap_main_ring_detour) {
    // Rings: 0 = H (swap main ring), 1 and 2 = V. A slow memory on ring 1 with
    // egress-triggered L2 swap marks flits passing its CS that are bound for
    // ring 2 with targets on the main ring; they detour and still arrive.
    Scenario sc;
    sc.rings = 3;
    sc.hRings = 1;
    sc.swapMain = "0";
    sc.cps = {{0, 0, 1, 0}, {0, 6, 2, 0}};
    sc.cfgs["aic.toml"] = portToml({});
    sc.cfgs["hot.toml"] = portToml({{"outputBufferDepth", "2"},
                                     {"l2SwapEn", "true"},
                                     {"l2SwapEnterByIngress", "false"},
                                     {"l2SwapEnterByEgress", "true"},
                                     {"l2SwapInOutTh", "1"},
                                     {"l2SwapDuration", "20"}});
    sc.cfgs["ha.toml"] = portToml({{"outputBufferDepth", "8"}});
    for (int cs : {7, 8, 9, 10}) sc.devs.push_back({"AIC", static_cast<unsigned>(cs), 1, cs, "aic.toml"});
    sc.devs.push_back({"HA", 0x200, 1, 11, "hot.toml"});
    sc.devs.push_back({"HA", 0x201, 2, 5, "ha.toml"});
    auto sys = sc.write("l2");
    auto r = run(sys, ring::Mechanisms(), 0.5, 80, 64, 1.0, {{0x200, 10.0}});
    checkConserved(r);
    CHECK(r.s.get("die0_L2SwapEntries") > 0);
    CHECK(r.s.get("die0_L2SwapMarkedFlits") > 0);
}

TEST(mech_cbusy_marking) {
    // One requester reading 512 B from many memories: DAT floods its NI, which
    // has eject cbusy enabled, so delivered responses carry cbusy 3 (bottom
    // die level). With cbusy off they carry 0.
    Scenario sc;
    sc.cfgs["aic.toml"] = portToml({{"outputBufferDepth", "2"}, {"ejectCbusyEn", "true"}, {"ejectCbusyWindowSize", "16"}});
    sc.cfgs["ha.toml"] = portToml({{"outputBufferDepth", "8"}});
    sc.devs.push_back({"AIC", 0x0, 0, 0, "aic.toml"});
    for (int cs = 1; cs < 12; cs++) sc.devs.push_back({"HA", 0x200u + cs, 0, cs, "ha.toml"});
    auto sys = sc.write("cbusy");
    auto on = run(sys, ring::Mechanisms(), 1.0, 300, 512, 1.0, {});
    checkConserved(on);
    CHECK(on.s.get("die0_CbusyMarks") > 0);
    CHECK(on.r.cbusyHist.count(3) && on.r.cbusyHist.at(3) > 0);
    auto off = run(sys, ring::Mechanisms::none(), 1.0, 300, 512, 1.0, {});
    checkConserved(off);
    CHECK(off.r.cbusyHist.size() == 1 && off.r.cbusyHist.count(0));
}

TEST(mech_unsupported_keys_rejected) {
    Scenario sc;
    sc.cfgs["aic.toml"] = portToml({{"directConnect", "true"}});
    sc.cfgs["ha.toml"] = portToml({});
    sc.devs.push_back({"AIC", 0x0, 0, 0, "aic.toml"});
    sc.devs.push_back({"HA", 0x200, 0, 5, "ha.toml"});
    auto sys = sc.write("reject");
    CHECK_THROWS(ring::MultiRingFabric(ring::MultiDieTopology::load(sys), ring::Mechanisms()));

    // Push keys remain rejected (O14).
    Scenario pushSc;
    pushSc.cfgs["aic.toml"] = portToml({{"pushEn", "true"}});
    pushSc.cfgs["ha.toml"] = portToml({});
    pushSc.devs.push_back({"AIC", 0x0, 0, 0, "aic.toml"});
    pushSc.devs.push_back({"HA", 0x200, 0, 5, "ha.toml"});
    CHECK_THROWS(ring::MultiRingFabric(ring::MultiDieTopology::load(pushSc.write("reject_push")), ring::Mechanisms()));
}

TEST(mech_uturn_swap_and_limit) {
    // HalfRing with UturnConnect CS 6 (empty CS) + SlowMemory at CS 5 causing
    // ejection failures -> failed flits set canUturn and swap at CS 6 (<=3 times).
    Scenario sc;
    sc.halfRing = true;
    sc.csNum = 12;
    sc.extraRingLines = {"UturnConnect CS 6"};
    sc.cfgs["aic.toml"] = portToml({{"outputBufferDepth", "8"}});
    sc.cfgs["slow.toml"] = portToml({{"outputBufferDepth", "2"}});
    for (int cs : {1, 2, 3, 4}) sc.devs.push_back({"AIC", static_cast<unsigned>(cs), 0, cs, "aic.toml"});
    sc.devs.push_back({"HA", 0x200, 0, 5, "slow.toml"});
    auto sys = sc.write("uturn");

    ring::Mechanisms on = ring::Mechanisms::none();
    on.uturn = true;
    auto rOn = run(sys, on, 1.0, 40, 64, 1.0, {{0x200, 12.0}});
    checkConserved(rOn);
    CHECK(rOn.s.get("die0_UturnSwaps") > 0);
    CHECK(rOn.s.get("die0_UturnFlits") > 0);

    ring::Mechanisms off = ring::Mechanisms::none();
    auto rOff = run(sys, off, 1.0, 40, 64, 1.0, {{0x200, 12.0}});
    checkConserved(rOff);
    CHECK_EQ(rOff.s.get("die0_UturnSwaps"), 0.0);

    // UturnConnect on a CS that has a device attached must fail validation.
    Scenario bad = sc;
    bad.extraRingLines = {"UturnConnect CS 5"};
    CHECK_THROWS(ring::MultiRingFabric(ring::MultiDieTopology::load(bad.write("uturn_bad")), on));
}

TEST(mech_special_routing_and_special_route) {
    // Special_Routing overrides RingParams::routeDir; SpecialRoute overrides MultiRing::route
    // and Choice 0 marks a pair unreachable.
    Scenario sc;
    sc.csNum = 12;
    // Shortest path 0->2 on FullRing is CW (1); override to CC (0).
    sc.extraRingLines = {"Special_Routing CS 0 2 0"};
    sc.extraManyringLines = {
        "SpecialRoute REQ 0x0 0x201 Choice 1 Route 0 0 UP 0 0 4 UP 2",
        "SpecialRoute REQ 0x0 0x202 Choice 0",
    };
    sc.cfgs["p.toml"] = portToml({});
    sc.devs.push_back({"AIC", 0x0, 0, 0, "p.toml"});
    sc.devs.push_back({"HA", 0x200, 0, 2, "p.toml"});
    sc.devs.push_back({"HA", 0x201, 0, 4, "p.toml"});
    sc.devs.push_back({"HA", 0x202, 0, 6, "p.toml"});
    auto topo = ring::MultiDieTopology::load(sc.write("special_rt"));
    const ring::MultiRing &mr = *topo->die(0).mr;
    CHECK_EQ(mr.rings[0][0].routeDir[0][2], ring::CC);
    const ring::Route &r1 = mr.route(Channel::REQ, 0x0, 0x201);
    CHECK(r1.reachable);
    CHECK_EQ(r1.paths.size(), std::size_t(1));
    CHECK_EQ(r1.paths[0][0].dir, ring::R_CC);
    const ring::Route &r2 = mr.route(Channel::REQ, 0x0, 0x202);
    CHECK(!r2.reachable);
}

TEST(mech_vdetour_pg_partner) {
    // On dv200_12top/system.cfg, die0 D2D 0x00 is PG, so both NIs on PG ring 12 (0x00, 0x01)
    // remain enabled via 2x2 NIXbar (left_port_en=[true, true]) and trigger PG V-detour
    // (`hasPgPartner`) onto adjacent ring 14 via H8/H9, with the default 2:3 V-ring weighting
    // (40% on PG ring 12, 60% on twin ring 13 0x02/0x03):
    // - ha2ha (pct=22): no sameVgroup gate -> 40 flits on PG ring 12 -> floor(40*22/100) = 8 detoured flits.
    // - ha2top (pct=44): gated on sameVgroup (peer V-ring 26/27 right half matches Group B top11, not Group A top8).
    auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    CHECK(topo->detour.enabled[0]);
    CHECK_EQ(topo->detour.ha2haPct[0], 22);
    CHECK_EQ(topo->detour.ha2topPct[0], 44);
    CHECK_EQ(topo->detour.vringDetour3dioMap.at(0x101u), 0x103u);

    auto runDetour = [&](bool enableDetour, int dstDie, std::uint32_t preferDstPort) {
        ring::Mechanisms m = ring::Mechanisms::none();
        m.detour = enableDetour;
        ring::MultiRingFabric fab(topo, m);
        SimKernel k;
        fab.elaborate(k);
        endpoints::NodeSet nodes(fab);
        struct Probe : TlmEndpoint {
            using TlmEndpoint::TlmEndpoint;
            std::size_t got = 0;
            void onReceive(TxnPtr, Tick) override { got++; }
            bool busy() const override { return pendingSends() > 0; }
        };
        NocPort *srcPort = nullptr;
        NocPort *dstPort = nullptr;
        const ring::MultiRing &bmr = *topo->die(0).mr;
        for (NocPort *p : fab.portsWithRole(Role::Memory)) {
            if (p->info().id.die != 0) continue;
            const auto *d = bmr.device(p->info().id.port);
            if (d && !d->legs.empty() && d->legs[0][0].ring == 12) {
                srcPort = p;
                break;
            }
        }
        for (NocPort *p : fab.ports()) {
            if (p->info().id.die != dstDie) continue;
            if (preferDstPort != 0 && p->info().id.port == preferDstPort) {
                dstPort = p;
                break;
            }
            if (preferDstPort == 0 && p->info().role == Role::Memory) {
                const auto *d = topo->die(dstDie).mr->device(p->info().id.port);
                if (d && !d->legs.empty() && d->legs[0][0].ring == 26) {
                    dstPort = p;
                    break;
                }
            }
        }
        CHECK(srcPort && dstPort);
        auto &sender = nodes.add<Probe>("sender");
        auto &rcvr = nodes.add<Probe>("rcvr");
        nodes.bind(sender, *srcPort);
        nodes.bind(rcvr, *dstPort);
        nodes.finalize(k);
        const int N = 100;
        for (int i = 0; i < N; i++) {
            auto t = endpoints::makeTxn(Channel::REQ, endpoints::ReadShared, srcPort->info().id, dstPort->info().id,
                                        static_cast<std::uint64_t>(i + 1), 0);
            sender.submit(std::move(t), nsToTicks(i * 10.0));
        }
        k.runUntil([&] { return !nodes.busy() && fab.quiescent(); }, nsToTicks(2e5));
        CHECK(!nodes.busy() && fab.quiescent());
        CHECK_EQ(rcvr.got, static_cast<std::size_t>(N));
        Stats st;
        fab.collectStats(st);
        CHECK_EQ(st.get("leakedFlits"), 0.0);
        return st;
    };

    Stats on = runDetour(true, 7, 0);
    Stats off = runDetour(false, 7, 0);
    // 100 ha2ha REQ flits with 2:3 V-ring weighting -> 40 on PG ring 12 (pct=22) -> 8 detoured flits on die0.
    CHECK_EQ(on.get("die0_DetourFlits"), 8.0);
    CHECK_EQ(off.get("die0_DetourFlits"), 0.0);

    // ha2top sameVgroup gating: peer V-ring 26/27 is in the right Vgroup (20..27).
    // top11 COC_IO 0x50 hits peer 3DIO on V-ring 26/27 (same Vgroup) -> 40 on PG ring 12 * pct=44 -> 17 detoured flits;
    // top8 COC_IO 0x50 hits peer 3DIO on V-ring 12/13 (opposite Vgroup) -> 0 detoured flits.
    Stats topSame = runDetour(true, 11, 0x50u);
    Stats topOpp = runDetour(true, 8, 0x50u);
    CHECK_EQ(topSame.get("die0_DetourFlits"), 17.0);
    CHECK_EQ(topOpp.get("die0_DetourFlits"), 0.0);
}

TEST(mech_detour_vring_boost_default_and_opt_out) {
    // The V-ring weight blends highway and SLLC capacity (2:3 on a PG pair) by default;
    // detour.cfg can opt back into the exact live-SLLC ratio.
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    CHECK(topo->detour.pgVringBoost);
    const fs::path p = fs::temp_directory_path() / "moonsim_detour_boost.cfg";
    {
        std::ofstream os(p);
        os << "d2d_sllc_pg_detour_en true true true true\n";
        os << "d2d_sllc_pg_vring_boost 0\n";
    }
    const ring::DetourConfig c = ring::DetourConfig::load(p.string());
    CHECK(!c.pgVringBoost);
    CHECK(c.enabled[0]);
    std::error_code ec;
    fs::remove(p, ec);
}

TEST(d2d_nixbar_balances_pg_and_twin_rings) {
    auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    ring::Mechanisms m = ring::Mechanisms::none();
    ring::MultiRingFabric fab(topo, m);
    SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    struct Probe : TlmEndpoint {
        using TlmEndpoint::TlmEndpoint;
        std::size_t got = 0;
        void onReceive(TxnPtr, Tick) override { got++; }
        bool busy() const override { return pendingSends() > 0; }
    };

    // Upper-half HA 0x230 on die 0 (rings 20/21, CS 1) sending CompData to die 8 COC_IO 0x50
    // (whose local 3DIO 0x100/0x101 sits on die 7 H0/V13 -> cross-half via die0 r20/21 <-> die7 r18/19).
    NocPort *srcPort = fab.die(0).bridge(0x230u);
    NocPort *dstPort = fab.ioGateway({8, 0x50u}) ? fab.ioGateway({8, 0x50u})->ioPort() : nullptr;
    CHECK(srcPort && dstPort);

    ring::Bridge *b10 = fab.die(0).bridge(0x10u);
    ring::Bridge *b11 = fab.die(0).bridge(0x11u);
    ring::Bridge *b12 = fab.die(0).bridge(0x12u);
    ring::Bridge *b13 = fab.die(0).bridge(0x13u);
    CHECK(b10 && b11 && b12 && b13);
    CHECK(!fab.die(0).isDisabledD2d(20, 0));
    CHECK(b10->gateway() == b11->gateway());
    CHECK_EQ(b10->xbarGateways().size(), std::size_t(1));
    CHECK_EQ(b12->xbarGateways().size(), std::size_t(2));
    CHECK_EQ(b13->xbarGateways().size(), std::size_t(2));

    auto &sender = nodes.add<Probe>("sender");
    auto &rcvr = nodes.add<Probe>("rcvr");
    nodes.bind(sender, *srcPort);
    nodes.bind(rcvr, *dstPort);
    nodes.finalize(k);

    const int N = 100;
    for (int i = 0; i < N; i++) {
        auto t = endpoints::makeTxn(Channel::DAT, endpoints::CompData, srcPort->info().id, dstPort->info().id,
                                    static_cast<std::uint64_t>(i + 1), 64);
        t->subChannel = static_cast<std::uint8_t>(i % 2);
        sender.submit(std::move(t), nsToTicks(i * 5.0));
    }
    k.runUntil([&] { return !nodes.busy() && fab.quiescent(); }, nsToTicks(2e5));
    CHECK(!nodes.busy() && fab.quiescent());
    CHECK_EQ(rcvr.got, static_cast<std::size_t>(N));

    Stats st;
    fab.collectStats(st);
    CHECK_EQ(st.get("leakedFlits"), 0.0);

    // Without NIXbar, HA 0x230 at CS 1 only hit r21 0x12 (sllc18) and r20 0x11 (sllc17), starving
    // sllc19 (0x13) and PG NI 0x10. With 2x2 NIXbar + the default 2:3 V-ring weighting,
    // PG ring 20 sends 40 txns via live NI 0x10 (sllc17) and twin ring 21 splits 60 txns
    // across sllc18 and sllc19.
    CHECK(b10->txnsForwarded > 0);
    CHECK_EQ(b11->gateway()->txnsSent, std::uint64_t(40));
    CHECK_EQ(b12->gateway()->txnsSent + b13->gateway()->txnsSent, std::uint64_t(60));
    CHECK(b12->gateway()->txnsSent >= 28 && b13->gateway()->txnsSent >= 28);
}

TEST(d2d_nixbar_pg_fair_arbitration_no_starvation) {
    auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    ring::Mechanisms m = ring::Mechanisms::none();
    ring::MultiRingFabric fab(topo, m);
    SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    struct Probe : TlmEndpoint {
        using TlmEndpoint::TlmEndpoint;
        std::size_t got = 0;
        void onReceive(TxnPtr, Tick) override { got++; }
        bool busy() const override { return pendingSends() > 0; }
    };

    // Drive concurrent high-rate CompData from HAs near CS 0 (0x230, 0x231, 0x232 -> PG bridge 0x10)
    // and near CS 33 (0x237, 0x238, 0x239 -> live bridge 0x11) on die 0 rings 20/21 targeting die 8 COC_IO 0x50.
    // Fair RR arbitration across the NIXbar group ensures 0x10 cannot starve 0x11 when sllc17 fills.
    const std::uint32_t srcIds[] = {0x230u, 0x231u, 0x232u, 0x237u, 0x238u, 0x239u};
    NocPort *dstPort = fab.ioGateway({8, 0x50u}) ? fab.ioGateway({8, 0x50u})->ioPort() : nullptr;
    CHECK(dstPort != nullptr);
    ring::Bridge *b10 = fab.die(0).bridge(0x10u);
    ring::Bridge *b11 = fab.die(0).bridge(0x11u);
    CHECK(b10 && b11 && b10->gateway() == b11->gateway());

    std::vector<Probe *> senders;
    std::vector<NocPort *> srcPorts;
    for (std::uint32_t sid : srcIds) {
        NocPort *sp = fab.die(0).bridge(sid);
        CHECK(sp != nullptr);
        auto &p = nodes.add<Probe>("s_" + std::to_string(sid));
        nodes.bind(p, *sp);
        senders.push_back(&p);
        srcPorts.push_back(sp);
    }
    auto &rcvr = nodes.add<Probe>("rcvr");
    nodes.bind(rcvr, *dstPort);
    nodes.finalize(k);

    const int perSender = 250;
    std::uint64_t tag = 1;
    for (int i = 0; i < perSender; i++) {
        for (std::size_t s = 0; s < senders.size(); s++) {
            auto t = endpoints::makeTxn(Channel::DAT, endpoints::CompData, srcPorts[s]->info().id, dstPort->info().id,
                                        tag++, 64);
            t->subChannel = static_cast<std::uint8_t>(i % 2);
            senders[s]->submit(std::move(t), nsToTicks(i * 1.0));
        }
    }
    const std::size_t totalSent = senders.size() * static_cast<std::size_t>(perSender);
    k.runUntil([&] { return !nodes.busy() && fab.quiescent(); }, nsToTicks(5e5));
    CHECK(!nodes.busy() && fab.quiescent());
    CHECK_EQ(rcvr.got, totalSent);

    Stats st;
    fab.collectStats(st);
    CHECK_EQ(st.get("leakedFlits"), 0.0);

    const std::uint64_t f10 = b10->txnsForwarded;
    const std::uint64_t f11 = b11->txnsForwarded;
    const std::uint64_t pgTotal = f10 + f11;
    CHECK(pgTotal > 0);
    CHECK_EQ(b11->gateway()->txnsSent, pgTotal);
    CHECK(f10 * 100 >= pgTotal * 35);
    CHECK(f11 * 100 >= pgTotal * 35);
}
