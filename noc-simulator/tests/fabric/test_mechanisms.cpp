// P2 mechanism tests on small hand-written ring topologies. Each test builds
// a scenario that must trigger exactly one mechanism and checks its counters
// plus conservation (every request completes, no flit leaks).
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "test_main.h"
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
    std::string swapMain;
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
            f << "\nTopology FullRing\n";
            for (int i = 0; i < csNum; i++) f << "Link (CS " << i << " 1) (CS " << (i + 1) % csNum << " 0) 1\n";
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
}
