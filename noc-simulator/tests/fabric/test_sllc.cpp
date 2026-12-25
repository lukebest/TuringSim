// Unit tests for SllcLink (zero-load latency, credit backpressure, txPLD
// bandwidth) and end-to-end smoke tests on the DV200 2-bottom + 12-top
// (dv200_2bot) topology.
#include "CoreProtocol.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "sllc/SllcLink.h"
#include "test_main.h"
#include "test_paths.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace fabric;
using endpoints::makeTxn;

namespace {

struct MockPeer : LinkPeer {
    int creditLimit = 64;
    struct Rec {
        LinkFlit flit;
        Tick at;
    };
    std::vector<Rec> got;

    int credits(Channel, int) const override { return creditLimit; }
    void accept(LinkFlit f, Tick now) override { got.push_back({std::move(f), now}); }
    double costTo(const GlobalPortId &, Channel) const override { return 0; }
};

struct Probe : TlmEndpoint {
    using TlmEndpoint::TlmEndpoint;
    std::vector<std::pair<TxnPtr, Tick>> got;
    void onReceive(TxnPtr t, Tick now) override { got.push_back({std::move(t), now}); }
};

std::shared_ptr<const ring::MultiDieTopology> dv200_2bot() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_2bot/system.cfg");
    return t;
}

LinkFlit makeLinkFlit(Channel ch, int sub, std::uint32_t bytes, std::uint64_t tag) {
    auto txn = makeTxn(ch, endpoints::ReadNoSnp, GlobalPortId{0, 0x01}, GlobalPortId{7, 0x1f}, tag, bytes);
    txn->subChannel = static_cast<std::uint8_t>(sub);
    LinkFlit f;
    f.txn = std::move(txn);
    f.seq = 0;
    f.total = 1;
    f.bytes = ch == Channel::DAT ? bytes : 0;
    return f;
}

} // namespace

TEST(sllc_zero_load_latency) {
    const sllc::SllcConfig cfg = sllc::SllcConfig::load(ft::dataDir() + "/dv200/parameter_base/sllc_d2d.cfg");
    CHECK_EQ(cfg.pipelineLatency(), 13);

    sllc::SllcLink link("sllc_test", cfg);
    MockPeer peerA, peerB;
    link.port(0).bind(&peerA);
    link.port(1).bind(&peerB);

    SimKernel k;
    link.elaborate(k);

    // Send one REQ A->B and one DAT B->A before cycle 1 (at tick 0).
    // Link receives on cycle 1 (first edge strictly after tick 0), delivers on
    // cycle 1 + pipelineLatency().
    const Tick sendAt = 0;
    link.port(0).send(makeLinkFlit(Channel::REQ, 0, 0, 1), sendAt);
    link.port(1).send(makeLinkFlit(Channel::DAT, 1, 64, 2), sendAt);

    k.runUntil([&] { return peerA.got.size() == 1 && peerB.got.size() == 1 && link.idle(); }, nsToTicks(1000));
    CHECK(link.idle());
    CHECK_EQ(peerB.got.size(), std::size_t(1));
    CHECK_EQ(peerA.got.size(), std::size_t(1));

    Stats st;
    link.collectStats(st);
    CHECK_EQ(st.get("sllcInstances"), 1.0);
    CHECK_EQ(st.get("sllcFlitsIn_REQ"), 1.0);
    CHECK_EQ(st.get("sllcFlitsOut_REQ"), 1.0);
    CHECK_EQ(st.get("sllcFlitsIn_DAT"), 1.0);
    CHECK_EQ(st.get("sllcFlitsOut_DAT"), 1.0);
    CHECK_EQ(st.get("sllcDatBytes"), 64.0);
    CHECK_EQ(st.get("averageSllcTransitCycles_REQ"), static_cast<double>(cfg.pipelineLatency()));
    CHECK_EQ(st.get("averageSllcTransitCycles_DAT"), static_cast<double>(cfg.pipelineLatency()));
}

TEST(sllc_credit_backpressure) {
    sllc::SllcConfig cfg;
    cfg.rxBuf = {{4, 4, 4, 4}};
    cfg.txBuf = {{2, 2, 2, 2}};
    cfg.remoteCredit = {{6, 6, 6, 6}};
    cfg.sllcToSioeDelay = 1;
    cfg.sllcCrossSioDelay = 2;
    cfg.sioeToSllcDelay = 1;
    cfg.syncLat = 1;

    sllc::SllcLink link("sllc_bp", cfg);
    MockPeer peerA, peerB;
    peerB.creditLimit = 0; // block delivery on side B
    link.port(0).bind(&peerA);
    link.port(1).bind(&peerB);

    SimKernel k;
    link.elaborate(k);
    CHECK_EQ(link.port(0).credits(Channel::REQ, 0), 4);

    // Feed flits whenever credits allow while peerB refuses delivery.
    // Total capacity = remoteCredit (6) + rxBuf (4) = 10 flits before credits hit 0.
    int sent = 0;
    const Tick period = periodFromGHz(cfg.phyGhz);
    for (int step = 0; step < 30; step++) {
        const Tick t = static_cast<Tick>(step) * period;
        k.runUntil(t);
        while (link.port(0).credits(Channel::REQ, 0) > 0 && sent < 20) {
            link.port(0).send(makeLinkFlit(Channel::REQ, 0, 0, static_cast<std::uint64_t>(sent + 1)), k.now());
            sent++;
        }
    }
    CHECK_EQ(sent, 10);
    CHECK_EQ(link.port(0).credits(Channel::REQ, 0), 0);
    CHECK_EQ(peerB.got.size(), std::size_t(0));
    CHECK(!link.idle());

    // Release backpressure on side B and verify all 10 flits drain in order.
    peerB.creditLimit = 64;
    k.runUntil([&] { return peerB.got.size() == 10 && link.idle(); }, k.now() + nsToTicks(1000));
    CHECK(link.idle());
    CHECK_EQ(link.port(0).credits(Channel::REQ, 0), 4);
    for (int i = 0; i < 10; i++) CHECK_EQ(peerB.got[i].flit.txn->tag, static_cast<std::uint64_t>(i + 1));
}

TEST(sllc_txpld_bandwidth) {
    // 1) REQ flood with txPldBits=769, flitBits_REQ=159 -> floor(769/159) = 4 flits/cycle.
    {
        sllc::SllcConfig cfg;
        cfg.rxBuf = {{16, 16, 16, 16}};
        cfg.txBuf = {{16, 16, 16, 16}};
        cfg.remoteCredit = {{64, 64, 64, 64}};
        cfg.sllcToSioeDelay = 0;
        cfg.sllcCrossSioDelay = 1;
        cfg.sioeToSllcDelay = 0;
        cfg.syncLat = 0;

        sllc::SllcLink link("sllc_bw_req", cfg);
        MockPeer peerA, peerB;
        link.port(0).bind(&peerA);
        link.port(1).bind(&peerB);

        SimKernel k;
        link.elaborate(k);

        struct Driver : Clocked {
            sllc::SllcLink &link;
            SimKernel &k;
            int total = 0;
            int sent = 0;
            Driver(sllc::SllcLink &l, SimKernel &kern, int n) : link(l), k(kern), total(n) {}
            void evaluate(Cycle) override {}
            void commit(Cycle) override {
                while (sent < total && link.port(0).credits(Channel::REQ, 0) > 0) {
                    link.port(0).send(makeLinkFlit(Channel::REQ, 0, 0, static_cast<std::uint64_t>(++sent)), k.now());
                }
            }
        };

        const int N = 400;
        auto drvDomain = k.addDomain("sllc_clk", cfg.phyGhz);
        Driver drv(link, k, N);
        k.addClocked(drvDomain, &drv);

        k.runUntil([&] { return static_cast<int>(peerB.got.size()) == N && link.idle(); }, nsToTicks(10000));
        CHECK(link.idle());
        CHECK_EQ(static_cast<int>(peerB.got.size()), N);

        const Tick first = peerB.got.front().at;
        const Tick last = peerB.got.back().at;
        const double cycles = static_cast<double>(last - first) / static_cast<double>(periodFromGHz(cfg.phyGhz));
        const double flitsPerCycle = static_cast<double>(N - 1) / cycles;
        const double expected = static_cast<double>(cfg.txPldBits / cfg.flitBits[idx(Channel::REQ)]); // 4.0
        CHECK(std::abs(flitsPerCycle - expected) < 0.15);
    }

    // 2) DAT flood with txPldBits=769, flitBits_DAT=760 -> 1 flit/cycle.
    {
        sllc::SllcConfig cfg;
        cfg.rxBuf = {{16, 16, 16, 16}};
        cfg.txBuf = {{16, 16, 16, 16}};
        cfg.remoteCredit = {{64, 64, 64, 64}};

        sllc::SllcLink link("sllc_bw_dat", cfg);
        MockPeer peerA, peerB;
        link.port(0).bind(&peerA);
        link.port(1).bind(&peerB);

        SimKernel k;
        link.elaborate(k);

        struct Driver : Clocked {
            sllc::SllcLink &link;
            SimKernel &k;
            int total = 0;
            int sent = 0;
            Driver(sllc::SllcLink &l, SimKernel &kern, int n) : link(l), k(kern), total(n) {}
            void evaluate(Cycle) override {}
            void commit(Cycle) override {
                for (int sub = 0; sub < 2; sub++) {
                    while (sent < total && link.port(0).credits(Channel::DAT, sub) > 0) {
                        link.port(0).send(makeLinkFlit(Channel::DAT, sub, 64, static_cast<std::uint64_t>(++sent)),
                                          k.now());
                    }
                }
            }
        };

        const int N = 200;
        auto drvDomain = k.addDomain("sllc_clk", cfg.phyGhz);
        Driver drv(link, k, N);
        k.addClocked(drvDomain, &drv);

        k.runUntil([&] { return static_cast<int>(peerB.got.size()) == N && link.idle(); }, nsToTicks(10000));
        CHECK(link.idle());
        CHECK_EQ(static_cast<int>(peerB.got.size()), N);

        const Tick first = peerB.got.front().at;
        const Tick last = peerB.got.back().at;
        const double cycles = static_cast<double>(last - first) / static_cast<double>(periodFromGHz(cfg.phyGhz));
        const double flitsPerCycle = static_cast<double>(N - 1) / cycles;
        CHECK(std::abs(flitsPerCycle - 1.0) < 0.05);
    }
}

TEST(dv200_2bot_cross_die_fabric_smoke) {
    ring::MultiRingFabric fab(dv200_2bot(), ring::Mechanisms());
    SimKernel k;
    fab.elaborate(k);

    // die1 AIC -> die7 HA (crosses 3DIO die1->die0, then SLLC die0->die7: 2 crossings)
    // die8 AIC -> die0 HA (crosses 3DIO die8->die7, then SLLC die7->die0: 2 crossings)
    NocPort *aic1 = fab.port(GlobalPortId{1, 0x0});
    NocPort *ha7 = fab.port(GlobalPortId{7, 0x200});
    NocPort *aic8 = fab.port(GlobalPortId{8, 0x0});
    NocPort *ha0 = fab.port(GlobalPortId{0, 0x200});
    CHECK(aic1 && ha7 && aic8 && ha0);

    endpoints::NodeSet nodes(fab);
    auto &pAic1 = nodes.add<Probe>("aic1");
    auto &pHa7 = nodes.add<Probe>("ha7");
    auto &pAic8 = nodes.add<Probe>("aic8");
    auto &pHa0 = nodes.add<Probe>("ha0");
    nodes.bind(pAic1, *aic1);
    nodes.bind(pHa7, *ha7);
    nodes.bind(pAic8, *aic8);
    nodes.bind(pHa0, *ha0);
    nodes.finalize(k);

    pAic1.submit(makeTxn(Channel::REQ, endpoints::ReadNoSnp, aic1->info().id, ha7->info().id, 1, 0), 0);
    pHa7.submit(makeTxn(Channel::DAT, endpoints::CompData, ha7->info().id, aic1->info().id, 1, 256), nsToTicks(5));
    pAic8.submit(makeTxn(Channel::REQ, endpoints::ReadNoSnp, aic8->info().id, ha0->info().id, 2, 0), nsToTicks(10));
    pHa0.submit(makeTxn(Channel::DAT, endpoints::CompData, ha0->info().id, aic8->info().id, 2, 256), nsToTicks(15));

    k.runUntil(
        [&] {
            return pHa7.got.size() == 1 && pAic1.got.size() == 1 && pHa0.got.size() == 1 && pAic8.got.size() == 1 &&
                   fab.quiescent();
        },
        nsToTicks(50000));

    CHECK(fab.quiescent());
    CHECK_EQ(pHa7.got.size(), std::size_t(1));
    CHECK_EQ(pAic1.got.size(), std::size_t(1));
    CHECK_EQ(pHa0.got.size(), std::size_t(1));
    CHECK_EQ(pAic8.got.size(), std::size_t(1));
    CHECK_EQ(pHa7.got[0].first->dieCrossings, 2u);
    CHECK_EQ(pAic1.got[0].first->dieCrossings, 2u);
    CHECK_EQ(pHa0.got[0].first->dieCrossings, 2u);
    CHECK_EQ(pAic8.got[0].first->dieCrossings, 2u);

    Stats st;
    fab.collectStats(st);
    CHECK_EQ(st.get("leakedFlits"), 0.0);
    CHECK_EQ(st.get("sllcInstances"), 28.0);
    CHECK_EQ(st.get("sllcTransactions"), 4.0);
    CHECK_EQ(st.get("sllcDatBytes"), 512.0);
}

TEST(dv200_2bot_core_protocol_smoke) {
    namespace fs = std::filesystem;
    const fs::path outDir = fs::temp_directory_path() / "dv200_2bot_core_smoke";
    fs::create_directories(outDir);

    const std::string cdir = CORESIM_DATA_DIR;
    const std::string mdir = MEMSIM_DATA_DIR;
    // Small 120-block workload (one 64x64x64 tile per core across all 120 cores).
    const std::string wl =
        "task id=0 M=64 N=64 K=64 a=0x8000000000 b=0x8010000000 c=0x8020000000 block_dim=120 out=write\n";

    auto spec = CoreWorkloadSpec::parse(
        "workload=inline corecfg=" + cdir + "/dv200_aicore.cfg cores=120 mem=ha hacfg=" + mdir +
        "/dv200_hha.cfg l2cfg=" + mdir + "/dv200_l2buffer.cfg hbmcfg=" + mdir + "/dv200_hbm.cfg coc=on coccfg=" + mdir +
        "/dv200_coc.cfg intlv=daw dawcfg=" + mdir +
        "/dv200_2bot_daw.cfg daw.msd_window_base=0x8000000000 bwSampleNs=500 maxNs=5e6");

    ring::MultiRingFabric fab(dv200_2bot(), ring::Mechanisms());
    coresim::CoreParams p = coresim::CoreParams::load(cdir + "/dv200_aicore.cfg");
    const coresim::CoreParams overrides = spec.coreParams();
    for (const auto &kv : overrides.values()) p.set(kv.first, kv.second);

    auto r = runCoreWorkload(fab, spec, coresim::TaskTable::parse(wl), p, outDir.string(), "2bot_smoke");
    CHECK(r.drained);
    const Stats &s = r.stats;
    CHECK_EQ(s.get("cores"), 120.0);
    CHECK_EQ(s.get("blocksCompleted"), 120.0);
    CHECK_EQ(s.get("bytesRead"), s.get("bytesReadExpected"));
    CHECK_EQ(s.get("bytesWritten"), s.get("bytesWrittenExpected"));
    CHECK_EQ(s.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(s.get("leakedFlits"), 0.0);
    CHECK_EQ(s.get("sllcInstances"), 28.0);
    CHECK(s.get("sllcTransactions") > 0.0);
    CHECK(s.get("sllcDatBytes") > 0.0);
    CHECK(s.get("sllcPldUtil") > 0.0);

    // Verify group_bw.csv has all 12 top-die groups (g0..g11).
    std::ifstream bw(outDir / "group_bw.csv");
    CHECK(bw.is_open());
    std::string line, hdr;
    while (std::getline(bw, line)) {
        if (!line.empty() && line[0] != '#') {
            hdr = line;
            break;
        }
    }
    CHECK(hdr.find("g0_rd") != std::string::npos);
    CHECK(hdr.find("g11_wr") != std::string::npos);
    CHECK(hdr.find("g12_rd") == std::string::npos);

    fs::remove_all(outDir);
}

namespace {

// Floods side A of a link built from `cfg` on every sub-channel of `chans`
// and returns the flits delivered per PHY cycle on side B, plus the link stats.
double floodFlitsPerCycle(const sllc::SllcConfig &cfg, std::vector<Channel> chans, int n, Stats *stats = nullptr) {
    sllc::SllcLink link("sllc_flood", cfg);
    MockPeer peerA, peerB;
    link.port(0).bind(&peerA);
    link.port(1).bind(&peerB);
    SimKernel k;
    link.elaborate(k);
    struct Driver : Clocked {
        sllc::SllcLink &link;
        SimKernel &k;
        const sllc::SllcConfig &cfg;
        std::vector<Channel> chans;
        int total, sent = 0;
        Driver(sllc::SllcLink &l, SimKernel &kern, const sllc::SllcConfig &c, std::vector<Channel> ch, int n)
            : link(l), k(kern), cfg(c), chans(std::move(ch)), total(n) {}
        void evaluate(Cycle) override {}
        void commit(Cycle) override {
            for (Channel ch : chans)
                for (int sub = 0; sub < cfg.subChannels[idx(ch)]; sub++)
                    while (sent < total && link.port(0).credits(ch, sub) > 0)
                        link.port(0).send(makeLinkFlit(ch, sub, ch == Channel::DAT ? 64 : 0,
                                                       static_cast<std::uint64_t>(++sent)),
                                          k.now());
        }
    };
    Driver drv(link, k, cfg, std::move(chans), n);
    k.addClocked(k.addDomain("sllc_clk", cfg.phyGhz), &drv);
    k.runUntil([&] { return static_cast<int>(peerB.got.size()) == n && link.idle(); }, nsToTicks(20000));
    CHECK_EQ(static_cast<int>(peerB.got.size()), n);
    if (stats) link.collectStats(*stats);
    const double cycles = static_cast<double>(peerB.got.back().at - peerB.got.front().at) /
                          static_cast<double>(periodFromGHz(cfg.phyGhz));
    return static_cast<double>(n - 1) / cycles;
}

} // namespace

TEST(sllc_12top_two_lane_channel_bandwidth) {
    // 2 lanes x 769 bit @ 1.8 GHz = 346.05 GB/s per direction; per channel at
    // most one flit per sub-channel per PHY cycle: REQ 35.775, RSP 31.50,
    // SNP 35.775, DAT 342.00 GB/s.
    const auto cfg = sllc::SllcConfig::load(ft::dataDir() + "/dv200_12top/sllc_d2d_12top.cfg");
    CHECK_EQ(cfg.pldBitsPerCycle(), 1538);
    CHECK(std::abs(cfg.pldBitsPerCycle() * cfg.phyGhz / 8.0 - 346.05) < 1e-9);
    const double want[] = {35.775, 31.50, 35.775, 342.00};
    for (Channel ch : {Channel::REQ, Channel::RSP, Channel::SNP, Channel::DAT}) {
        const double fpc = floodFlitsPerCycle(cfg, {ch}, 400);
        const double gbps = fpc * cfg.flitBits[idx(ch)] * cfg.phyGhz / 8.0;
        std::cout << "   SLLC " << channelName(ch) << ": " << fpc << " flits/cycle = " << gbps << " GB/s" << std::endl;
        CHECK(std::abs(fpc - cfg.subChannels[idx(ch)]) < 0.05);
        CHECK(std::abs(gbps - want[idx(ch)]) < want[idx(ch)] * 0.03);
    }
    // All channels at once share the 1538-bit budget: 2 DAT flits fill 1520
    // bits, so a cycle that carries any other flit (>= 70 bits) has room for
    // only one DAT flit.
    Stats st;
    const double mixed = floodFlitsPerCycle(cfg, {Channel::REQ, Channel::RSP, Channel::SNP, Channel::DAT}, 1200, &st);
    std::cout << "   SLLC all channels: " << mixed << " flits/cycle" << std::endl;
    CHECK(st.get("sllcPldBitsUsed") <= st.get("sllcPldBitsCapacity"));
    CHECK(mixed < 6.0);
}

TEST(sllc_12top_19_cycle_pipeline) {
    // Default sllc_d2d.cfg keeps 13 PHY cycles; dv200_12top/sllc_d2d_12top.cfg uses 19 PHY cycles.
    const auto legacy = sllc::SllcConfig::load(ft::dataDir() + "/dv200/parameter_base/sllc_d2d.cfg");
    CHECK_EQ(legacy.pipelineLatency(), 13);
    const auto spec = sllc::SllcConfig::load(ft::dataDir() + "/dv200_12top/sllc_d2d_12top.cfg");
    CHECK_EQ(spec.pipelineLatency(), 19);
    CHECK_EQ(spec.datFlitBytes, 64);

    SimKernel k;
    sllc::SllcLink link("sllc19", spec);
    MockPeer peerA, peerB;
    link.port(0).bind(&peerA);
    link.port(1).bind(&peerB);
    link.elaborate(k);
    link.port(0).send(makeLinkFlit(Channel::REQ, 0, 0, 1), 0);
    k.runUntil([&] { return !peerB.got.empty() && link.idle(); }, nsToTicks(1000));
    CHECK_EQ(peerB.got.size(), std::size_t(1));
    Stats st;
    link.collectStats(st);
    CHECK_EQ(st.get("averageSllcTransitCycles_REQ"), 19.0);
    const double cyc = ticksToNs(peerB.got[0].at) * spec.phyGhz;
    CHECK(cyc >= 18.0 && cyc <= 21.0);
}

namespace {

struct MixedRunResult {
    double datGbps = 0.0;
    Stats stats;
};

MixedRunResult runMixedLl17Stream(const sllc::SllcConfig &cfg, double datOfferedGbps, int genCycles) {
    sllc::SllcLink link("sllc_mixed_ll17", cfg);
    MockPeer peerA, peerB;
    link.port(0).bind(&peerA);
    link.port(1).bind(&peerB);
    SimKernel k;
    link.elaborate(k);

    const double datPerCyc = datOfferedGbps / (static_cast<double>(cfg.datFlitBytes) * cfg.phyGhz);

    struct PacedDriver : Clocked {
        sllc::SllcLink &link;
        SimKernel &k;
        const sllc::SllcConfig &cfg;
        double datPerCyc;
        int genCycles;
        int cyc = 0;
        std::array<double, kChannelCount> acc{};
        std::array<std::array<int, sllc::SllcLink::kMaxSub>, kChannelCount> pending{};
        std::array<int, kChannelCount> nextSub{};
        int totalEnq = 0;
        std::uint64_t nextTag = 1;

        PacedDriver(sllc::SllcLink &l, SimKernel &kern, const sllc::SllcConfig &c, double dpc, int gc)
            : link(l), k(kern), cfg(c), datPerCyc(dpc), genCycles(gc) {}

        bool empty() const {
            for (int ch = 0; ch < kChannelCount; ch++)
                for (int sub = 0; sub < cfg.subChannels[ch]; sub++)
                    if (pending[ch][sub] > 0) return false;
            return true;
        }

        void evaluate(Cycle) override {}
        void commit(Cycle) override {
            if (cyc < genCycles) {
                // ll17 cross-die read ratio: 2 DAT : 1 RSP : 0.5 REQ : 0.5 SNP
                const double rates[kChannelCount] = {datPerCyc * 0.25, datPerCyc * 0.5, datPerCyc * 0.25, datPerCyc};
                for (int ch = 0; ch < kChannelCount; ch++) {
                    acc[ch] += rates[ch];
                    while (acc[ch] >= 1.0) {
                        acc[ch] -= 1.0;
                        const int sub = nextSub[ch] % cfg.subChannels[ch];
                        nextSub[ch]++;
                        pending[ch][sub]++;
                        totalEnq++;
                    }
                }
                cyc++;
            }
            for (int ch = 0; ch < kChannelCount; ch++) {
                const Channel c = static_cast<Channel>(ch);
                for (int sub = 0; sub < cfg.subChannels[ch]; sub++) {
                    while (pending[ch][sub] > 0 && link.port(0).credits(c, sub) > 0) {
                        link.port(0).send(
                            makeLinkFlit(c, sub, c == Channel::DAT ? static_cast<std::uint32_t>(cfg.datFlitBytes) : 0,
                                         nextTag++),
                            k.now());
                        pending[ch][sub]--;
                    }
                }
            }
        }
    };

    PacedDriver drv(link, k, cfg, datPerCyc, genCycles);
    k.addClocked(k.addDomain("sllc_clk", cfg.phyGhz), &drv);
    k.runUntil(
        [&] {
            return drv.cyc == genCycles && drv.empty() && static_cast<int>(peerB.got.size()) == drv.totalEnq &&
                   link.idle();
        },
        nsToTicks(20000));
    CHECK(drv.empty());
    CHECK(link.idle());
    CHECK_EQ(static_cast<int>(peerB.got.size()), drv.totalEnq);

    MixedRunResult res;
    link.collectStats(res.stats);
    int datCnt = 0;
    Tick firstDat = 0, lastDat = 0;
    for (const auto &rec : peerB.got) {
        if (rec.flit.txn->channel == Channel::DAT) {
            if (datCnt == 0) firstDat = rec.at;
            lastDat = rec.at;
            datCnt++;
        }
    }
    if (datCnt > 1) {
        const double cycles = static_cast<double>(lastDat - firstDat) / static_cast<double>(periodFromGHz(cfg.phyGhz));
        res.datGbps = static_cast<double>(datCnt - 1) * static_cast<double>(cfg.datFlitBytes) * cfg.phyGhz / cycles;
    }
    return res;
}

} // namespace

TEST(sllc_12top_mixed_ll17_dat_throughput_whole_flit) {
    CHECK_EQ(sllc::SllcConfig::parse("tx_pld_pack_mode 2\n", "test").txPldPackMode, 2);
    auto cfg1 = sllc::SllcConfig::load(ft::dataDir() + "/dv200_12top/sllc_d2d_12top.cfg");
    CHECK_EQ(cfg1.txPldPackMode, 3);
    cfg1.txPldPackMode = 1;

    const auto r1 = runMixedLl17Stream(cfg1, 175.0, 1200);
    std::cout << "   SLLC mixed ll17 mode1 @175GB/s: delivered=" << r1.datGbps
              << " GB/s avgDAT=" << r1.stats.get("averageSllcTransitCycles_DAT")
              << " avgREQ=" << r1.stats.get("averageSllcTransitCycles_REQ")
              << " avgRSP=" << r1.stats.get("averageSllcTransitCycles_RSP") << std::endl;
    CHECK(r1.stats.get("sllcPldBitsUsed") <= r1.stats.get("sllcPldBitsCapacity"));
    CHECK(r1.datGbps >= 170.0);
    CHECK(r1.stats.get("averageSllcTransitCycles_DAT") <= 22.0);
    CHECK(r1.stats.get("averageSllcTransitCycles_REQ") <= 21.0);
    CHECK(r1.stats.get("averageSllcTransitCycles_RSP") <= 21.0);

    auto cfg0 = cfg1;
    cfg0.txPldPackMode = 0;
    const auto r0 = runMixedLl17Stream(cfg0, 175.0, 1200);
    std::cout << "   SLLC mixed ll17 mode0 @175GB/s: delivered=" << r0.datGbps
              << " GB/s avgDAT=" << r0.stats.get("averageSllcTransitCycles_DAT")
              << " avgREQ=" << r0.stats.get("averageSllcTransitCycles_REQ")
              << " avgRSP=" << r0.stats.get("averageSllcTransitCycles_RSP") << std::endl;
    CHECK(r0.datGbps < 162.0 || r0.stats.get("averageSllcTransitCycles_DAT") > 40.0);
}

TEST(sllc_12top_mixed_ll17_dat_throughput_stream) {
    auto cfg2 = sllc::SllcConfig::load(ft::dataDir() + "/dv200_12top/sllc_d2d_12top.cfg");
    CHECK_EQ(cfg2.txPldPackMode, 3);
    cfg2.txPldPackMode = 2;

    const auto spec = CoreWorkloadSpec::parse("stim=x sllcPackMode=2");
    CHECK(spec.tag().find("_sllcpack2") != std::string::npos);

    // Zero-load single-flit latency stays 19.0 cycles for both REQ and DAT.
    {
        SimKernel k;
        sllc::SllcLink link("sllc_mode2_zero", cfg2);
        MockPeer peerA, peerB;
        link.port(0).bind(&peerA);
        link.port(1).bind(&peerB);
        link.elaborate(k);
        link.port(0).send(makeLinkFlit(Channel::REQ, 0, 0, 1), 0);
        link.port(0).send(makeLinkFlit(Channel::DAT, 0, 64, 2), nsToTicks(100));
        k.runUntil([&] { return peerB.got.size() == 2 && link.idle(); }, nsToTicks(1000));
        CHECK_EQ(peerB.got.size(), std::size_t(2));
        Stats st;
        link.collectStats(st);
        CHECK_EQ(st.get("averageSllcTransitCycles_REQ"), 19.0);
        CHECK_EQ(st.get("averageSllcTransitCycles_DAT"), 19.0);
    }

    const auto r2 = runMixedLl17Stream(cfg2, 195.0, 1200);
    std::cout << "   SLLC mixed ll17 mode2 @195GB/s: delivered=" << r2.datGbps
              << " GB/s avgDAT=" << r2.stats.get("averageSllcTransitCycles_DAT")
              << " avgREQ=" << r2.stats.get("averageSllcTransitCycles_REQ")
              << " avgRSP=" << r2.stats.get("averageSllcTransitCycles_RSP") << std::endl;
    CHECK(r2.stats.get("sllcPldBitsUsed") <= r2.stats.get("sllcPldBitsCapacity"));
    CHECK(r2.datGbps >= 190.0);
    CHECK(r2.stats.get("averageSllcTransitCycles_DAT") <= 22.0);
}

TEST(sllc_12top_mixed_ll17_dat_throughput_esl_segmented) {
    CHECK_EQ(sllc::SllcConfig::parse("tx_pld_pack_mode 3\n", "test").txPldPackMode, 3);
    const auto spec = CoreWorkloadSpec::parse("stim=x sllcPackMode=3");
    CHECK(spec.tag().find("_sllcpack3") != std::string::npos);

    auto cfg3 = sllc::SllcConfig::load(ft::dataDir() + "/dv200_12top/sllc_d2d_12top.cfg");
    CHECK_EQ(cfg3.txPldPackMode, 3);

    // Zero-load single-flit latency stays 19.0 cycles for both REQ and DAT.
    {
        SimKernel k;
        sllc::SllcLink link("sllc_mode3_zero", cfg3);
        MockPeer peerA, peerB;
        link.port(0).bind(&peerA);
        link.port(1).bind(&peerB);
        link.elaborate(k);
        link.port(0).send(makeLinkFlit(Channel::REQ, 0, 0, 1), 0);
        link.port(0).send(makeLinkFlit(Channel::DAT, 0, 64, 2), nsToTicks(100));
        k.runUntil([&] { return peerB.got.size() == 2 && link.idle(); }, nsToTicks(1000));
        CHECK_EQ(peerB.got.size(), std::size_t(2));
        Stats st;
        link.collectStats(st);
        CHECK_EQ(st.get("averageSllcTransitCycles_REQ"), 19.0);
        CHECK_EQ(st.get("averageSllcTransitCycles_DAT"), 19.0);
    }

    const auto r3 = runMixedLl17Stream(cfg3, 175.0, 1200);
    std::cout << "   SLLC mixed ll17 mode3 @175GB/s: delivered=" << r3.datGbps
              << " GB/s avgDAT=" << r3.stats.get("averageSllcTransitCycles_DAT")
              << " avgREQ=" << r3.stats.get("averageSllcTransitCycles_REQ")
              << " avgRSP=" << r3.stats.get("averageSllcTransitCycles_RSP") << std::endl;
    CHECK(r3.stats.get("sllcPldBitsUsed") <= r3.stats.get("sllcPldBitsCapacity"));
    CHECK(r3.datGbps >= 170.0);
    CHECK(r3.stats.get("averageSllcTransitCycles_DAT") <= 22.0);
    CHECK(r3.stats.get("averageSllcTransitCycles_REQ") <= 19.5);
    CHECK(r3.stats.get("averageSllcTransitCycles_RSP") <= 19.5);

    const auto r3sat = runMixedLl17Stream(cfg3, 195.0, 1200);
    std::cout << "   SLLC mixed ll17 mode3 @195GB/s: delivered=" << r3sat.datGbps
              << " GB/s avgDAT=" << r3sat.stats.get("averageSllcTransitCycles_DAT")
              << " avgREQ=" << r3sat.stats.get("averageSllcTransitCycles_REQ")
              << " avgRSP=" << r3sat.stats.get("averageSllcTransitCycles_RSP") << std::endl;
    CHECK(r3sat.stats.get("sllcPldBitsUsed") <= r3sat.stats.get("sllcPldBitsCapacity"));
    CHECK(r3sat.datGbps >= 188.0);
    CHECK(r3sat.stats.get("averageSllcTransitCycles_REQ") <= 19.5);
    CHECK(r3sat.stats.get("averageSllcTransitCycles_RSP") <= 19.5);
}
