// Unit & integration tests for the six-step adaptive ring NI flow controller
// (docs/external_impl/13_ring_ni_flow_control.md §14.1-§14.3).
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "graphs/ring/RingNet.h"
#include "graphs/ring/policies/FlowCtrl.h"
#include "graphs/ring/policies/Mechanisms.h"
#include "test_main.h"
#include "test_paths.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace {

constexpr int kSpecTable[8][15] = {
    {-3, -3, -3, -2, -2, -1, -1, -1, 1, 1, 2, 2, 3, 3, 3},
    {1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 3},
    {1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3},
    {1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3},
    {1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3},
    {1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3},
    {1, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3},
    {2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3},
};

std::string commonFcLines() {
    std::ostringstream os;
    for (int r = 0; r < 8; r++) {
        os << "flowCtrlLevelTableRow " << r;
        for (int c = 0; c < 15; c++) os << ' ' << kSpecTable[r][c];
        os << "\n";
    }
    os << "flowCtrlEgrCreditRateHighWater_For_ALLCS 36\n"
          "flowCtrlEgrCreditRateLowWater_For_ALLCS 36\n"
          "flowCtrlIngCreditRateHighWater_For_ALLCS 36\n"
          "flowCtrlIngCreditRateLowWater_For_ALLCS 36\n"
          "flowCtrlPunishMulL1 112\nflowCtrlPunishMulL2 96\nflowCtrlPunishMulL3 64\n"
          "flowCtrlPunishSubL1 -2\nflowCtrlPunishSubL2 -4\nflowCtrlPunishSubL3 -8\n"
          "flowCtrlRewardAddLoL1 8\nflowCtrlRewardAddLoL2 16\nflowCtrlRewardAddLoL3 32\n"
          "flowCtrlRewardAddHiL1 2\nflowCtrlRewardAddHiL2 4\nflowCtrlRewardAddHiL3 8\n"
          "flowCtrlOwnUseTotalFailRate false\n"
          "flowCtrlSteadyEn false\n";
    return os.str();
}

std::string reqFcLines(bool en, int window = 64, int timeoutLine = 128, int spread = 8, double cap = 8.0) {
    std::ostringstream os;
    os << "flowCtrl_En " << (en ? "true" : "false") << "\n"
       << "flowCtrl_For_ALLCS true\n"
       << "flowCtrlRate_For_ALLCS 49\n"
       << "flowCtrlWindow_For_ALLCS " << window << "\n"
       << "flowCtrlTimeoutLine_For_ALLCS " << timeoutLine << "\n"
       << "flowCtrlLevel 8 16 24 32 40 48 56\n"
       << "flowCtrlSpreadCnt " << spread << "\n"
       << "flowCtrlUseNoFlowctlFailRate true\n"
       << "flowCtrlSharedBucket true\n"
       << "flowCtrlTokenBucketCap " << cap << "\n"
       << "flowCtrlEgrCreditRateMax_For_ALLCS 128\n"
       << "flowCtrlEgrCreditRateMin_For_ALLCS 72\n"
       << "flowCtrlIngCreditRateMax_For_ALLCS 128\n"
       << "flowCtrlIngCreditRateMin_For_ALLCS 72\n"
       << "flowCtrlMerge_For_ALLCS true\n"
       << "flowCtrlMergeRate_For_ALLCS 49\n"
       << "flowCtrlMergeWindow_For_ALLCS " << window << "\n"
       << "flowCtrlMergeTimeoutLine_For_ALLCS " << timeoutLine << "\n"
       << "flowCtrlMergeLevel 8 16 24 32 40 48 56\n";
    return os.str();
}

ring::RingParams makeSpecRingParams(int csNum = 21, bool fcEn = true, int window = 64, int timeoutLine = 128,
                                    int spread = 8, double cap = 8.0) {
    ring::RingParams rp;
    rp.csNum = csNum;
    rp.topology = ring::Topology::FullRing;
    rp.nodeIds.resize(csNum);
    rp.posOf.resize(csNum);
    rp.linkLatency.assign(csNum, {{1, 1}});
    rp.weight.assign(csNum, std::vector<int>(csNum, 1000000));
    rp.neighbourPort.assign(csNum, {});
    rp.uturnCs.assign(csNum, false);
    rp.specialRouteDir.assign(csNum, {});
    for (int i = 0; i < csNum; i++) {
        rp.nodeIds[i] = i;
        rp.posOf[i] = i;
        rp.weight[i][i] = 0;
        const int nxt = (i + 1) % csNum;
        rp.weight[i][nxt] = rp.weight[nxt][i] = 1;
        rp.neighbourPort[i][nxt] = ring::CW;
        rp.neighbourPort[nxt][i] = ring::CC;
    }
    rp.fc.en = fcEn;
    rp.fc.forAllCs = true;
    rp.fc.window = window;
    rp.fc.timeoutLine = timeoutLine;
    rp.fc.levels = {8, 16, 24, 32, 40, 48, 56};
    rp.fc.spreadCnt = spread;
    rp.fc.useNoFlowctlFailRate = true;
    rp.fc.ownUseTotalFailRate = false;
    rp.fc.sharedBucket = true;
    rp.fc.tokenBucketCap = cap;
    rp.fc.steadyEn = false;
    rp.fc.egrCreditRateMax = rp.fc.ingCreditRateMax = 128;
    rp.fc.egrCreditRateMin = rp.fc.ingCreditRateMin = 72;
    rp.fc.egrCreditRateHighWater = rp.fc.egrCreditRateLowWater = 36;
    rp.fc.ingCreditRateHighWater = rp.fc.ingCreditRateLowWater = 36;
    rp.fc.punishMul = {{112, 96, 64}};
    rp.fc.punishSub = {{-2, -4, -8}};
    rp.fc.rewardLo = {{8, 16, 32}};
    rp.fc.rewardHi = {{2, 4, 8}};
    rp.fc.mergeForAllCs = true;
    rp.fc.mergeLevels = {8, 16, 24, 32, 40, 48, 56};
    rp.fc.levelTable.assign(8, std::vector<int>(15, 0));
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 15; c++) rp.fc.levelTable[r][c] = kSpecTable[r][c];
    rp.finalize();
    return rp;
}

fs::path writeSyntheticRing(const std::string &tag, int csNum, const std::string &commonExtra,
                            const std::string &reqExtra, bool addDevices = true) {
    fs::path dir = fs::temp_directory_path() / ("noc_ring_fc_" + tag);
    fs::remove_all(dir);
    fs::create_directories(dir / "ring_cfg");

    std::ofstream f0(dir / "ring_cfg" / "Network_parameter0.csv");
    f0 << "CS_NUM " << csNum << "\nNode_list";
    for (int i = 0; i < csNum; i++) f0 << ' ' << i;
    f0 << "\nTopology FullRing\n";
    for (int i = 0; i < csNum; i++)
        f0 << "Link (CS " << i << " 1) (CS " << ((i + 1) % csNum) << " 0) 1\n";
    f0.close();

    std::ofstream(dir / "ring_cfg" / "Network_parameter_common.csv") << commonExtra;
    std::ofstream(dir / "ring_cfg" / "Network_parameter0.csv_Req") << reqExtra;

    std::ofstream(dir / "ring_cfg" / "port_dev.toml")
        << "[common]\ninsertAfterRemoval = true\nshareBufferEn = true\nsingleSplitEn = false\n"
           "doubleSplitEn = false\nshareBufferDepth = 8\nmaxSplitNum = 1\ninLatency = 0\n"
           "outLatency = 1\noutputBufferDepth = 4\nitagThreshold = 64\n";

    std::ofstream m(dir / "ring_cfg" / "manyring.csv");
    m << "sub_channel_cnt req 1 rsp 1 snp 1 dat 1\nring_cnt 1\nHring_cnt 1\n";
    if (addDevices) {
        for (int i = 0; i < csNum; i++) {
            const std::string kind = (i == csNum - 1) ? "HA" : "AIC";
            const unsigned port = (i == csNum - 1) ? 0x200u : static_cast<unsigned>(i);
            m << "ConnectDev " << kind << " 0x" << std::hex << port << std::dec;
            for (int c = 0; c < 4; c++) m << " 0 " << i << " UP";
            m << " port_dev.toml\n";
        }
    }
    m.close();

    std::ofstream s(dir / "system.cfg");
    s << "die 0 tiny ring_cfg/manyring.csv 1.0 64 any\nrole AIC requester\nrole HA memory\n";
    return dir;
}

struct SlowMem : endpoints::FixedLatencyMemory {
    SlowMem(std::string n, double latNs, double gapNs)
        : FixedLatencyMemory(std::move(n), latNs), gap_(gapNs) {}
    bool canAccept(const fabric::Transaction &) override { return kernel_->now() >= nextOk_; }
    void onReceive(fabric::TxnPtr t, fabric::Tick now) override {
        nextOk_ = now + fabric::nsToTicks(gap_);
        FixedLatencyMemory::onReceive(std::move(t), now);
    }
    double gap_;
    fabric::Tick nextOk_ = 0;
};

} // namespace

TEST(ring_fc_config_parsing_and_validation) {
    // 1. Shipped 12top top ring REQ config loads cleanly and is disabled by default.
    const std::string topDir = std::string(FABRIC_TEST_DATA_DIR) + "/dv200/parameter_AI_top/ring_cfg/";
    const ring::RingParams rp = ring::RingParams::load(
        topDir + "Network_parameter_common.csv", topDir + "Network_parameter0.csv", "Req");
    CHECK(!rp.fc.en);
    CHECK(rp.fc.forAllCs);
    CHECK_EQ(rp.fc.window, 64);
    CHECK_EQ(rp.fc.timeoutLine, 128);
    CHECK_EQ(rp.fc.spreadCnt, 8);
    CHECK(rp.fc.useNoFlowctlFailRate);
    CHECK(!rp.fc.ownUseTotalFailRate);
    CHECK(rp.fc.sharedBucket);
    CHECK(std::abs(rp.fc.tokenBucketCap - 8.0) < 1e-12);
    CHECK(!rp.fc.steadyEn);
    CHECK_EQ(rp.fc.egrCreditRateMax, 128);
    CHECK_EQ(rp.fc.egrCreditRateMin, 72);
    CHECK_EQ(rp.fc.ingCreditRateMax, 128);
    CHECK_EQ(rp.fc.ingCreditRateMin, 72);
    CHECK_EQ(rp.fc.egrCreditRateHighWater, 36);
    CHECK_EQ(rp.fc.egrCreditRateLowWater, 36);
    CHECK(rp.fc.mergeForAllCs);
    CHECK_EQ(rp.fc.levels.size(), std::size_t(7));
    CHECK_EQ(rp.fc.mergeLevels.size(), std::size_t(7));
    CHECK_EQ(rp.fc.levelTable.size(), std::size_t(8));
    for (int r = 0; r < 8; r++) {
        CHECK_EQ(rp.fc.levelTable[r].size(), std::size_t(15));
        for (int c = 0; c < 15; c++) CHECK_EQ(rp.fc.levelTable[r][c], kSpecTable[r][c]);
    }

    // 2. Mechanisms default-off gate: "all" must NOT enable niFlowCtrl.
    ring::Mechanisms m;
    CHECK(!m.niFlowCtrl);
    m.apply("all");
    CHECK(!m.niFlowCtrl);
    m.apply("niFlowCtrl");
    CHECK(m.niFlowCtrl);
    m.apply("-niFlowCtrl");
    CHECK(!m.niFlowCtrl);
    m.apply("flowCtrl"); // backward-compatible alias
    CHECK(m.niFlowCtrl);
    m.apply("all");
    CHECK(!m.niFlowCtrl);

    // 3. Validation errors (cnt_window==0, non-ascending thresholds, malformed table, min>max).
    auto badLoad = [&](const std::string &tag, const std::string &commonExtra, const std::string &reqExtra) {
        const fs::path d = writeSyntheticRing(tag, 4, commonExtra, reqExtra, false);
        CHECK_THROWS(ring::RingParams::load((d / "ring_cfg/Network_parameter_common.csv").string(),
                                            (d / "ring_cfg/Network_parameter0.csv").string(), "Req"));
    };
    badLoad("bad_win", "", "flowCtrlWindow_For_ALLCS 0\n");
    badLoad("bad_lvl", "", "flowCtrlLevel 16 8\n");
    badLoad("bad_tbl_cols", "flowCtrlLevelTableRow 0 1 2 3\n", "");
    badLoad("bad_tbl_val", "flowCtrlLevelTableRow 0 4 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n", "");
    badLoad("bad_tbl_rows", "flowCtrlLevelTableRow 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n", "");
    badLoad("bad_minmax", "", "flowCtrlEgrCreditRateMin_For_ALLCS 128\nflowCtrlEgrCreditRateMax_For_ALLCS 64\n");

    // 4. Deprecated static keys are accepted as no-op without throwing.
    const fs::path dep = writeSyntheticRing("dep_static", 4, "",
                                            "flowCtrl_En false\nflowCtrl_Static_Rate 72\n"
                                            "flowCtrl_Credit 4\nflowCtrl_Static_CS 0x5 0\n",
                                            false);
    const auto depRp = ring::RingParams::load((dep / "ring_cfg/Network_parameter_common.csv").string(),
                                              (dep / "ring_cfg/Network_parameter0.csv").string(), "Req");
    CHECK(!depRp.fc.en);
}

TEST(ring_fc_window_phase_and_integer_mean) {
    const ring::RingParams rp = makeSpecRingParams(21, true, 64, 128, 8, 8.0);
    ring::NiFcState fc;
    fc.configure(rp, 0, ring::UP, true);
    CHECK(fc.enabled);
    CHECK_EQ(fc.sampleCap, 2);

    std::vector<int> timeoutCycles, sampleCycles;
    std::size_t prevTotalSamples = 0;
    std::uint64_t prevOld = 0;
    for (int cyc = 1; cyc <= 200; cyc++) {
        fc.onAttempt(ring::CC);
        fc.onInjectFailed(ring::CC, false);
        fc.onCycleStats({{0, 0}});
        fc.work();
        if (fc.timeout[ring::CC]) timeoutCycles.push_back(cyc);
        if (fc.failNoFcOld[ring::CC] != prevOld) {
            sampleCycles.push_back(cyc);
            prevOld = fc.failNoFcOld[ring::CC];
            prevTotalSamples++;
        }
        CHECK(fc.sampleFailNoFc[ring::CC].size() <= 2u);
        fc.xfer();
    }
    // Timeouts at 64, 128, 192; samples at 65, 130, 195 (doc 13 §4.3, §14.1).
    CHECK_EQ(timeoutCycles.size(), std::size_t(3));
    CHECK_EQ(timeoutCycles[0], 64);
    CHECK_EQ(timeoutCycles[1], 128);
    CHECK_EQ(timeoutCycles[2], 192);
    CHECK_EQ(sampleCycles.size(), std::size_t(3));
    CHECK_EQ(sampleCycles[0], 65);
    CHECK_EQ(sampleCycles[1], 130);
    CHECK_EQ(sampleCycles[2], 195);
    CHECK_EQ(prevTotalSamples, std::size_t(3));

    // Integer floor average: two samples 8 and 9 -> average 8, not 8.5 (doc 13 §4.3, §14.1).
    ring::NiFcState fc2;
    fc2.configure(rp, 0, ring::UP, true);
    for (int cyc = 1; cyc <= 130; cyc++) {
        const bool fail = (cyc <= 8) || (cyc >= 66 && cyc <= 74); // 8 in [1..65], 9 in [66..130]
        if (fail) {
            fc2.onAttempt(ring::CC);
            fc2.onInjectFailed(ring::CC, false);
        }
        fc2.onCycleStats({{0, 0}});
        fc2.work();
        fc2.xfer();
    }
    CHECK_EQ(fc2.sampleFailNoFc[ring::CC].size(), std::size_t(2));
    CHECK_EQ(fc2.sampleFailNoFc[ring::CC][0], 8u);
    CHECK_EQ(fc2.sampleFailNoFc[ring::CC][1], 9u);
    CHECK_EQ(fc2.avgFailNoFc[ring::CC], 8u);
}

TEST(ring_fc_levels_table_and_calc) {
    const std::vector<int> lvl = {8, 16, 24, 32, 40, 48, 56};
    // Main level: >= (doc 13 §6.1, §14.1)
    CHECK_EQ(ring::NiFcState::mapLevelGe(0, lvl), 0);
    CHECK_EQ(ring::NiFcState::mapLevelGe(7, lvl), 0);
    CHECK_EQ(ring::NiFcState::mapLevelGe(8, lvl), 1);
    CHECK_EQ(ring::NiFcState::mapLevelGe(15, lvl), 1);
    CHECK_EQ(ring::NiFcState::mapLevelGe(16, lvl), 2);
    CHECK_EQ(ring::NiFcState::mapLevelGe(55, lvl), 6);
    CHECK_EQ(ring::NiFcState::mapLevelGe(56, lvl), 7);
    CHECK_EQ(ring::NiFcState::mapLevelGe(100, lvl), 7);

    // Merge level: strict > (doc 13 §6.4, §14.1)
    CHECK_EQ(ring::NiFcState::mapLevelGt(8, lvl), 0);
    CHECK_EQ(ring::NiFcState::mapLevelGt(9, lvl), 1);
    CHECK_EQ(ring::NiFcState::mapLevelGt(56, lvl), 6);
    CHECK_EQ(ring::NiFcState::mapLevelGt(57, lvl), 7);

    // Full 8x15 level table check (doc 13 §6.5, §14.1)
    const ring::RingParams rp = makeSpecRingParams(21, true);
    ring::NiFcState fc;
    fc.configure(rp, 0, ring::UP, true);
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 15; c++) CHECK_EQ(fc.lookupLevelTable(r, c), kSpecTable[r][c]);

    // Combined calc_fc = clamp(rcv_merge + rcv - own + 7, 0, 14) (doc 13 §6.3, §14.1)
    auto checkCalc = [&](int rcvMerge, int rcv, int own, int expectCalc) {
        ring::NiFcState s;
        s.configure(rp, 0, ring::UP, true);
        s.mergeTable[ring::UP][1] = rcvMerge;
        s.fcTable[ring::CW][ring::UP][1] = rcv; // travel CW -> rcvFc[CC]
        if (own > 0) {
            const std::uint32_t fails = static_cast<std::uint32_t>(lvl[own - 1]);
            s.sampleFailNoFc[ring::CC].push_back(fails);
        }
        s.timeoutCnt = {{63, 63}}; // trigger timeout on next work()
        s.work();
        CHECK_EQ(s.calcFc[ring::CC], expectCalc);
    };
    checkCalc(0, 0, 0, 7);
    checkCalc(0, 7, 0, 14);
    checkCalc(0, 0, 7, 0);
    checkCalc(0, 7, 7, 7);
    checkCalc(7, 7, 0, 14);
}

TEST(ring_fc_rate_adjust_and_token_bucket) {
    const ring::RingParams rp = makeSpecRingParams(21, true, 64, 128, 8, 8.0);
    ring::NiFcState fc;
    fc.configure(rp, 0, ring::UP, true);

    // Initial full bucket = 8.0, rate = 1.0/1.0 (doc 13 §9.1, §14.1)
    CHECK(std::abs(fc.token[ring::CC] - 8.0) < 1e-12);
    CHECK(std::abs(fc.token[ring::CW] - 8.0) < 1e-12);
    CHECK(std::abs(fc.creditRate[ring::CC] - 1.0) < 1e-12);
    CHECK(std::abs(fc.creditRate[ring::CW] - 1.0) < 1e-12);

    // 1. First timeout (cycle 64, no samples, shared): 0.5/0.5, total 1.0 (doc 13 §8.4)
    for (int cyc = 1; cyc <= 64; cyc++) {
        fc.work();
        fc.xfer();
    }
    CHECK(std::abs(fc.creditRate[ring::CC] - 0.5) < 1e-12);
    CHECK(std::abs(fc.creditRate[ring::CW] - 0.5) < 1e-12);
    CHECK(std::abs(fc.token[ring::CC] - 8.0) < 1e-12);

    // 2. Strong punish (rate 0.5, rcv_merge=0, rcv=7, own=0 -> fc_level=3 -> 0.25 -> clamped 0.28125; doc 13 §8.5)
    fc.fcTable[ring::CW][ring::UP][1] = 7;
    fc.timeoutCnt = {{63, 63}};
    fc.work();
    fc.xfer();
    CHECK(std::abs(fc.creditRate[ring::CC] - 0.28125) < 1e-12);
    CHECK(std::abs(fc.creditRate[ring::CW] - 0.28125) < 1e-12);

    // 3. Reward from 0.28125 with fc_level=-3 (calc_fc=0: rcv=0, own=7) -> +8/128 = 0.34375 (doc 13 §8.6)
    fc.fcTable[ring::CW][ring::UP][1] = 0;
    fc.sampleFailNoFc[ring::CC].clear();
    fc.sampleFailNoFc[ring::CC].push_back(56); // own_fc = 7 -> calc_fc = 0 -> table[0][0] = -3
    fc.timeoutCnt = {{63, 63}};
    fc.work();
    fc.xfer();
    CHECK(std::abs(fc.creditRate[ring::CC] - 0.34375) < 1e-12);
    CHECK(std::abs(fc.creditRate[ring::CW] - 0.34375) < 1e-12);

    // 4. Token gating & fail_no_fc exclusion (doc 13 §9.2, §9.5, §14.1)
    fc.token = {{0.9, 0.9}};
    CHECK(fc.blocks(ring::CC, false));
    CHECK(!fc.blocks(ring::CC, true)); // bypassed in swap
    const auto prevNoFc = fc.failNoFcCnt[ring::CC];
    const auto prevAll = fc.failAllCnt[ring::CC];
    fc.onAttempt(ring::CC);
    fc.onBlockedByFc(ring::CC);
    fc.onInjectFailed(ring::CC, true);
    fc.onCycleStats({{0, 0}});
    CHECK_EQ(fc.failAllCnt[ring::CC], prevAll + 1);
    CHECK_EQ(fc.failNoFcCnt[ring::CC], prevNoFc); // FC block must not increment fail_no_fc
    fc.xfer();

    // 5. Shared bucket consumption deducts 1 from both buckets (doc 13 §9.3, §14.1)
    fc.token = {{1.0, 1.0}};
    CHECK(!fc.blocks(ring::CC, false));
    fc.consume(ring::CC, false);
    CHECK(std::abs(fc.token[ring::CC] - 0.0) < 1e-12);
    CHECK(std::abs(fc.token[ring::CW] - 0.0) < 1e-12);
}

TEST(ring_fc_message_direction_spread_and_wrap) {
    // 1. 21-CS FullRing, spread=8: verify reverse propagation, 8-hop main vs 7-hop merge (doc 13 §7.2, §7.4, §14.1).
    {
        const fs::path dir = writeSyntheticRing("spread21", 21, commonFcLines(), reqFcLines(true, 4, 4, 8, 8.0), true);
        auto mr = ring::MultiRing::load((dir / "ring_cfg/manyring.csv").string(), ring::TwoHopPolicy::Any);
        ring::Mechanisms mech = ring::Mechanisms::none();
        mech.niFlowCtrl = true;
        ring::FlitPool pool;
        ring::RingNet net(*mr, 0, fabric::Channel::REQ, 0, 0, true, mech, pool);
        const ring::PortConfig pcfg = ring::PortConfig::load((dir / "ring_cfg/port_dev.toml").string());
        for (int cs = 0; cs < 21; cs++) {
            const auto &dev = mr->devices[static_cast<std::size_t>(cs)];
            net.addNi(cs, ring::UP, pcfg[fabric::Channel::REQ], dev.deviceKind, dev.portId, false);
        }
        net.finalizeNis();

        // Trigger CC congestion & merge eject failure on CS 0 (window=4, sample on cyc 0).
        ring::NetworkInterface *src = net.nis()[0].get();
        CHECK(src->fc.enabled);
        CHECK(src->fc.mergeEnabled);
        src->fc.failNoFcCnt[ring::CC] = 16;   // >= 16 -> main level 2
        src->fc.outputFailCnt[ring::CC] = 17; // > 16 -> merge level 2
        src->fc.slide = 4;                    // sample on cyc 0

        for (std::int64_t cyc = 0; cyc < 14; cyc++) {
            // Keep failure counts steady at next sample cycles so level stays 2 while propagating 8 hops.
            if (cyc == 5 || cyc == 10) {
                src->fc.failNoFcCnt[ring::CC] += 16;
                src->fc.outputFailCnt[ring::CC] += 17;
            }
            net.wake();
            net.evaluate(cyc);
            net.commitHighway(cyc);
            net.commitNis(cyc);
        }

        // Main FC for CC congestion must travel CW (CS 1..8) and populate rcvFc[CC] (doc 13 §7.2, §7.4).
        for (int cs = 1; cs <= 8; cs++) {
            const ring::NiFcState &f = net.nis()[static_cast<std::size_t>(cs)]->fc;
            CHECK_EQ(f.fcTable[ring::CW][ring::UP][0], 2);
            CHECK_EQ(f.fcTable[ring::CC][ring::UP][0], 0);
            CHECK_EQ(f.rcvFc[ring::CC], 2);
            CHECK_EQ(f.rcvFc[ring::CW], 0);
        }
        for (int cs = 9; cs <= 20; cs++) {
            const ring::NiFcState &f = net.nis()[static_cast<std::size_t>(cs)]->fc;
            CHECK_EQ(f.fcTable[ring::CW][ring::UP][0], 0);
            CHECK_EQ(f.rcvFc[ring::CC], 0);
        }

        // Merge FC travels both CW (CS 1..7) and CC (CS 20..14); hop 8 (CS 8 and CS 13) rejected by spreadCnt > 0!
        for (int hop = 1; hop <= 7; hop++) {
            CHECK_EQ(net.nis()[static_cast<std::size_t>(hop)]->fc.mergeTable[ring::UP][0], 2);
            CHECK_EQ(net.nis()[static_cast<std::size_t>(21 - hop)]->fc.mergeTable[ring::UP][0], 2);
        }
        CHECK_EQ(net.nis()[8]->fc.mergeTable[ring::UP][0], 0);
        CHECK_EQ(net.nis()[13]->fc.mergeTable[ring::UP][0], 0);
    }

    // 2. Small ring wrap-around: 7-CS FullRing with spread=8 delivers once to source CS 0 then stops (doc 13 §7.4, §14.1).
    {
        const fs::path dir = writeSyntheticRing("wrap7", 7, commonFcLines(), reqFcLines(true, 4, 4, 8, 8.0), true);
        auto mr = ring::MultiRing::load((dir / "ring_cfg/manyring.csv").string(), ring::TwoHopPolicy::Any);
        ring::Mechanisms mech = ring::Mechanisms::none();
        mech.niFlowCtrl = true;
        ring::FlitPool pool;
        ring::RingNet net(*mr, 0, fabric::Channel::REQ, 0, 0, true, mech, pool);
        const ring::PortConfig pcfg = ring::PortConfig::load((dir / "ring_cfg/port_dev.toml").string());
        for (int cs = 0; cs < 7; cs++) {
            const auto &dev = mr->devices[static_cast<std::size_t>(cs)];
            net.addNi(cs, ring::UP, pcfg[fabric::Channel::REQ], dev.deviceKind, dev.portId, false);
        }
        net.finalizeNis();

        ring::NetworkInterface *src = net.nis()[0].get();
        src->fc.failNoFcCnt[ring::CC] = 24; // level 3
        src->fc.slide = 4;                  // sample on cyc 0 -> sendMsg CW
        for (std::int64_t cyc = 0; cyc < 12; cyc++) {
            // Keep fail level steady at subsequent sample cycles (cyc 5 and 10) so no new 0-level msg is launched.
            if (cyc == 5 || cyc == 10) src->fc.failNoFcCnt[ring::CC] += 24;
            net.wake();
            net.evaluate(cyc);
            net.commitHighway(cyc);
            net.commitNis(cyc);
        }
        for (int cs = 0; cs < 7; cs++) {
            // All CSs including source CS 0 receive the wrapped message once.
            CHECK_EQ(net.nis()[static_cast<std::size_t>(cs)]->fc.fcTable[ring::CW][ring::UP][0], 3);
        }
        // No messages stuck circulating indefinitely on highways.
        for (int cs = 0; cs < net.csCount(); cs++) {
            const auto &c = net.cs(cs);
            CHECK(c.fcIn[ring::CW].empty());
            CHECK(!c.fcSend[ring::CW].has_value());
        }
    }
}

TEST(ring_fc_disabled_zero_effect_and_enabled_smoke) {
    auto runRing = [](const fs::path &dir, ring::Mechanisms mech) {
        auto topo = ring::MultiDieTopology::load((dir / "system.cfg").string());
        ring::MultiRingFabric fab(topo, mech);
        fabric::SimKernel k;
        fab.elaborate(k);
        endpoints::NodeSet nodes(fab);
        endpoints::RequestStats rstats;
        auto mems = fab.portsWithRole(fabric::Role::Memory);
        std::vector<fabric::GlobalPortId> ids;
        for (auto *m : mems) ids.push_back(m->info().id);
        auto pick = [ids](std::mt19937_64 &rng, const fabric::GlobalPortId &) {
            return ids[std::uniform_int_distribution<std::size_t>(0, ids.size() - 1)(rng)];
        };
        int idx = 0;
        for (auto *p : fab.portsWithRole(fabric::Role::Requester)) {
            endpoints::SyntheticRequester::Params rp;
            rp.ghz = 1.0;
            rp.rate = 1.0;
            rp.maxRequests = 120;
            rp.size = 64;
            rp.readFraction = 1.0;
            rp.outstanding = 64;
            rp.seed = 100 + idx++;
            nodes.bind(nodes.add<endpoints::SyntheticRequester>("r" + std::to_string(idx), rp, pick, rstats), *p);
        }
        for (auto *m : mems) {
            // Slow memory causes eject congestion and highway back-pressure on the 5-CS ring.
            nodes.bind(nodes.add<SlowMem>("m" + m->info().name, 4.0, 5.0), *m);
        }
        nodes.finalize(k);
        int steps = 0;
        k.runUntil([&] { return ++steps % 32 == 0 && !nodes.busy() && fab.quiescent(); }, fabric::nsToTicks(5e6));
        CHECK(!nodes.busy() && fab.quiescent());
        fabric::Stats st;
        fab.collectStats(st);
        const std::uint64_t done = static_cast<std::uint64_t>(rstats.readsDone + rstats.writesDone);
        return std::make_pair(st, done);
    };

    const fs::path dOff = writeSyntheticRing("smoke_off", 5, commonFcLines(), reqFcLines(false, 16, 32, 4, 8.0), true);
    const fs::path dOn = writeSyntheticRing("smoke_on", 5, commonFcLines(), reqFcLines(true, 16, 32, 4, 8.0), true);

    // 1. Disabled state: flowCtrl_En=true with niFlowCtrl=false must match flowCtrl_En=false bit-for-bit.
    ring::Mechanisms mOff = ring::Mechanisms::none();
    const auto [s0, done0] = runRing(dOff, mOff);
    const auto [s1, done1] = runRing(dOn, mOff);
    CHECK_EQ(done0, std::uint64_t(480));
    CHECK_EQ(done1, done0);
    CHECK_EQ(s0.get("die0_Cycles"), s1.get("die0_Cycles"));
    CHECK_EQ(s0.get("die0_Injections"), s1.get("die0_Injections"));
    CHECK_EQ(s0.get("die0_EjectFailures"), s1.get("die0_EjectFailures"));
    CHECK_EQ(s0.get("die0_FlowCtrlBlocks"), 0.0);
    CHECK_EQ(s1.get("die0_FlowCtrlBlocks"), 0.0);

    // 2. Enabled smoke: flowCtrl_En=true + niFlowCtrl=true completes all 480 requests cleanly (no deadlock/loss).
    ring::Mechanisms mOn = ring::Mechanisms::none();
    mOn.niFlowCtrl = true;
    const auto [s2, done2] = runRing(dOn, mOn);
    CHECK_EQ(done2, std::uint64_t(480));
    CHECK(s2.get("die0_Cycles") > 0.0);

    // 3. Verify doc 13 §14.3 invariants directly on a multi-NI ring under sustained congestion.
    auto mr = ring::MultiRing::load((dOn / "ring_cfg/manyring.csv").string(), ring::TwoHopPolicy::Any);
    ring::FlitPool pool;
    ring::RingNet net(*mr, 0, fabric::Channel::REQ, 0, 0, true, mOn, pool);
    const ring::PortConfig pcfg = ring::PortConfig::load((dOn / "ring_cfg/port_dev.toml").string());
    for (int cs = 0; cs < 5; cs++) {
        const auto &dev = mr->devices[static_cast<std::size_t>(cs)];
        net.addNi(cs, ring::UP, pcfg[fabric::Channel::REQ], dev.deviceKind, dev.portId, false);
    }
    net.finalizeNis();
    net.wake();
    // Drive congestion & check invariants every cycle across multiple windows, then verify recovery.
    double minPeerRate = 1.0;
    bool sawRemoteCongestion = false;
    bool sawTokenGate = false;
    for (std::int64_t cyc = 0; cyc < 220; cyc++) {
        auto &srcFc = net.nis()[0]->fc;
        if (cyc < 60) {
            srcFc.onAttempt(ring::CC);
            srcFc.onInjectFailed(ring::CC, false);
            srcFc.onEjectFail(ring::CC);
        }
        // Simulate steady injection attempts on CS 1 (receives FC from CS 0).
        auto &peerFc = net.nis()[1]->fc;
        if (cyc < 90) {
            if (peerFc.blocks(ring::CC, false)) {
                sawTokenGate = true;
            } else {
                peerFc.consume(ring::CC, false);
            }
        }
        net.wake();
        net.evaluate(cyc);
        net.commitHighway(cyc);
        net.commitNis(cyc);
        for (const auto &ni : net.nis()) {
            const auto &f = ni->fc;
            for (int d = 0; d < ring::kDirs; d++) {
                CHECK(f.token[d] <= f.tokenCap + 1e-12);
                CHECK(f.token[d] >= -1e-12);
                CHECK(f.creditRate[d] > 0.0);
                CHECK(f.calcFc[d] >= 0 && f.calcFc[d] <= 14);
                CHECK(f.rcvFc[d] >= 0 && f.rcvFc[d] <= 7);
            }
            if (f.timeout[ring::CC] || f.timeout[ring::CW]) {
                const double tot = f.creditRate[ring::CC] + f.creditRate[ring::CW];
                CHECK(tot >= 72.0 / 128.0 - 1e-12 && tot <= 1.0 + 1e-12);
            }
        }
        const auto &pf = net.nis()[1]->fc;
        if (pf.rcvFc[ring::CC] > 0 && pf.rcvMerge > 0) sawRemoteCongestion = true;
        if (cyc >= 16) minPeerRate = std::min(minPeerRate, pf.creditRate[ring::CC]);
    }
    CHECK(sawRemoteCongestion);
    CHECK(minPeerRate < 0.5 - 1e-9);
    CHECK(sawTokenGate);
    // After congestion clears, CS 0 level decays to 0 and CS 1 rate recovers above its throttled minimum.
    CHECK_EQ(net.nis()[0]->fc.sendFc[ring::CC], 0);
    CHECK_EQ(net.nis()[1]->fc.rcvFc[ring::CC], 0);
    CHECK(net.nis()[1]->fc.creditRate[ring::CC] > minPeerRate + 1e-9);
}

TEST(ring_fc_12top_req_enabled_smoke) {
    // Doc 13 §14.2: enable top REQ flow control on the real 12top top-die ring topology
    // (2 rings x 21 CS, 20 AIC + 16 COC NIs) and verify no deadlock, no flit loss,
    // non-negative tokens, and rates within [min, max].
    const fs::path srcDir = fs::path(FABRIC_TEST_DATA_DIR) / "dv200/parameter_AI_top/ring_cfg";
    const fs::path tmpRoot = fs::temp_directory_path() / "noc_ring_fc_12top_smoke";
    fs::remove_all(tmpRoot);
    const fs::path dstCfg = tmpRoot / "parameter_AI_top/ring_cfg";
    fs::create_directories(dstCfg);
    for (const auto &entry : fs::directory_iterator(srcDir))
        fs::copy_file(entry.path(), dstCfg / entry.path().filename(), fs::copy_options::overwrite_existing);

    // Toggle flowCtrl_En false -> true in both top REQ ring configs.
    for (int r = 0; r < 2; r++) {
        const fs::path p = dstCfg / ("Network_parameter" + std::to_string(r) + ".csv_Req");
        std::ifstream in(p);
        std::ostringstream buf;
        std::string line;
        bool replaced = false;
        while (std::getline(in, line)) {
            if (line.rfind("flowCtrl_En ", 0) == 0) {
                buf << "flowCtrl_En true\n";
                replaced = true;
            } else {
                buf << line << "\n";
            }
        }
        CHECK(replaced);
        std::ofstream(p) << buf.str();
    }

    // Rewrite relative port_*.toml paths in manyring.csv if needed (they are ./parameter_AI_top/ring_cfg/...).
    std::ofstream sys(tmpRoot / "system.cfg");
    sys << "die 1 top parameter_AI_top/ring_cfg/manyring.csv 2.5 64 any top\n"
        << "role AIC requester\n"
        << "role COC memory\n"
        << "mechanisms all,niFlowCtrl\n";
    sys.close();

    auto topo = ring::MultiDieTopology::load((tmpRoot / "system.cfg").string());
    ring::Mechanisms mech;
    mech.apply(topo->mechanisms);
    CHECK(mech.niFlowCtrl);

    ring::MultiRingFabric fab(topo, mech);
    fabric::SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    endpoints::RequestStats rstats;
    auto mems = fab.portsWithRole(fabric::Role::Memory);
    std::vector<fabric::GlobalPortId> evenMems, oddMems;
    for (auto *m : mems) ((m->info().id.port & 1u) == 0 ? evenMems : oddMems).push_back(m->info().id);
    auto pick = [evenMems, oddMems](std::mt19937_64 &rng, const fabric::GlobalPortId &src) {
        const auto &v = ((src.port & 1u) == 0) ? evenMems : oddMems;
        return v[std::uniform_int_distribution<std::size_t>(0, v.size() - 1)(rng)];
    };
    auto reqs = fab.portsWithRole(fabric::Role::Requester);
    CHECK_EQ(reqs.size(), std::size_t(20));
    CHECK_EQ(mems.size(), std::size_t(16));
    int idx = 0;
    const std::int64_t perReq = 40;
    for (auto *p : reqs) {
        endpoints::SyntheticRequester::Params rp;
        rp.ghz = 2.5;
        rp.rate = 0.8;
        rp.maxRequests = perReq;
        rp.size = 64;
        rp.readFraction = 0.5;
        rp.outstanding = 32;
        rp.seed = 200 + idx++;
        nodes.bind(nodes.add<endpoints::SyntheticRequester>("aic" + std::to_string(idx), rp, pick, rstats), *p);
    }
    for (auto *m : mems)
        nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("coc" + m->info().name, 10.0), *m);
    nodes.finalize(k);

    int steps = 0;
    k.runUntil([&] { return ++steps % 32 == 0 && !nodes.busy() && fab.quiescent(); }, fabric::nsToTicks(5e6));
    CHECK(!nodes.busy() && fab.quiescent());
    CHECK_EQ(rstats.readsDone + rstats.writesDone, static_cast<std::int64_t>(reqs.size()) * perReq);
}
