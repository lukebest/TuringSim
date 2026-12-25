// Tests for ported ESL ring flow control (TRingConfig, workFc/xferFc, etagFc),
// TNetworkInterfaceXbar (crossbar/pipe & LP gating), and TSrcfcPcb.
#include "graphs/ring/esl_compat/prelude.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "graphs/ring/esl/TCrossStation.h"
#include "graphs/ring/esl/TMultiRing.h"
#include "graphs/ring/esl/TNetwork.h"
#include "graphs/ring/esl/TNetworkInterface.h"
#include "graphs/ring/esl/TNetworkInterfaceBase.h"
#include "graphs/ring/esl/TNetworkInterfaceXbar.h"
#include "graphs/ring/esl/TRing.h"
#include "graphs/ring/esl/TRingConfig.h"
#include "graphs/ring/esl/TSrcfcPcb.h"
#include "graphs/ring/policies/Mechanisms.h"
#include "test_main.h"
#include "test_paths.h"
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

namespace fs = std::filesystem;

namespace {

fs::path writeSyntheticRing(const std::string &tag, int csNum, const std::string &reqExtra,
                            const std::string &mechanismsLine) {
    fs::path dir = fs::temp_directory_path() / ("noc_esl_fc_" + tag);
    fs::remove_all(dir);
    fs::create_directories(dir / "ring_cfg");

    std::ofstream f0(dir / "ring_cfg" / "Network_parameter0.csv");
    f0 << "CS_NUM " << csNum << "\nNode_list";
    for (int i = 0; i < csNum; i++) f0 << ' ' << i;
    f0 << "\nTopology FullRing\n";
    for (int i = 0; i < csNum; i++)
        f0 << "Link (CS " << i << " 1) (CS " << ((i + 1) % csNum) << " 0) 1 0\n";
    f0.close();

    std::ofstream(dir / "ring_cfg" / "Network_parameter_common.csv") << "";
    std::ofstream(dir / "ring_cfg" / "Network_parameter0.csv_Req") << reqExtra;

    std::ofstream(dir / "ring_cfg" / "port_dev.toml")
        << "[common]\ninsertAfterRemoval = true\nshareBufferEn = true\nsingleSplitEn = false\n"
           "doubleSplitEn = false\nshareBufferDepth = 8\nmaxSplitNum = 1\ninLatency = 0\n"
           "outLatency = 1\noutputBufferDepth = 4\nitagThreshold = 64\n";

    std::ofstream m(dir / "ring_cfg" / "manyring.csv");
    m << "sub_channel_cnt req 1 rsp 1 snp 1 dat 1\nring_cnt 1\nHring_cnt 1\n";
    for (int i = 0; i < csNum; i++) {
        const std::string kind = (i == csNum - 1) ? "HA" : "AIC";
        const unsigned port = (i == csNum - 1) ? 0x200u : static_cast<unsigned>(i);
        m << "ConnectDev " << kind << " 0x" << std::hex << port << std::dec;
        for (int c = 0; c < 4; c++) m << " 0 " << i << " UP";
        m << " port_dev.toml\n";
    }
    m.close();

    std::ofstream s(dir / "system.cfg");
    s << "die 0 tiny ring_cfg/manyring.csv 1.0 64 any\n"
      << "role AIC requester\nrole HA memory\n";
    if (!mechanismsLine.empty()) s << "mechanisms " << mechanismsLine << "\n";
    return dir;
}

} // namespace

TEST(ring_fc_mechanisms_and_esl_config_parsing) {
    // 1. Mechanisms default-off gate: "all" must NOT enable niFlowCtrl.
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

    // 2. TRingConfig parses shipped DV200 top Req config cleanly.
    const std::string topDir = ft::dataDir() + "/dv200/parameter_AI_top/";
    chi_interface::TSocCfg soc;
    double socTime = 0.0;
    soc.m_pSocTime = &socTime;
    soc.m_cfgPath = topDir;
    soc.m_mechNiFlowCtrl = true;
    totem_v2_chi_ring::TRingConfig cfg(topDir + "ring_cfg/Network_parameter0.csv", &soc, "Req");
    CHECK(!cfg.m_flowCtrl_en);
    CHECK_EQ(cfg.m_flowCtrlStaticRate, 72u);
    CHECK_EQ(cfg.m_flowCtrlCredit, 4u);
    CHECK_EQ(cfg.m_flowCtrlWindow, 64u);
    CHECK_EQ(cfg.m_flowCtrlTimeOutLine, 128u);
    CHECK_EQ(cfg.m_flowCtrlSpreadCnt, 8u);
    CHECK_EQ(cfg.m_flowCtrlLevel.size(), std::size_t(7));

    // 3. etagFcEn + m_mechNiFlowCtrl override check on synthetic config.
    const fs::path syn = writeSyntheticRing(
        "cfg_parse", 4,
        "flowCtrl_En true\nflowCtrlWindow 32\nflowCtrlTimeoutLine 64\nflowCtrlSpreadCnt 4\n"
        "flowCtrlLevel 4 8 12 16\netagReserveCycle 8\netagFcEn true\netagFcWindow 16\netagFcLevel 2 4 6\n",
        "");
    chi_interface::TSocCfg socOff;
    socOff.m_pSocTime = &socTime;
    socOff.m_cfgPath = syn.string() + "/";
    socOff.m_mechNiFlowCtrl = false;
    socOff.m_mechEtag = false;
    totem_v2_chi_ring::TRingConfig cfgOff((syn / "ring_cfg/Network_parameter0.csv").string(), &socOff, "Req");
    CHECK(!cfgOff.m_flowCtrl_en);
    CHECK(!cfgOff.m_etagFcEn);
    CHECK_EQ(cfgOff.m_etagReserveCycle, 0u);

    chi_interface::TSocCfg socOn;
    socOn.m_pSocTime = &socTime;
    socOn.m_cfgPath = syn.string() + "/";
    socOn.m_mechNiFlowCtrl = true;
    socOn.m_mechEtag = true;
    totem_v2_chi_ring::TRingConfig cfgOn((syn / "ring_cfg/Network_parameter0.csv").string(), &socOn, "Req");
    CHECK(cfgOn.m_flowCtrl_en);
    CHECK(cfgOn.m_etagFcEn);
    CHECK_EQ(cfgOn.m_etagFcWindow, 16u);
    CHECK_EQ(cfgOn.m_etagFcLevel.size(), std::size_t(3));
}

TEST(ring_fc_esl_ni_work_xfer_and_gate) {
    const std::string fcReq =
        "flowCtrl_En true\n"
        "flowCtrl_Static_Rate 64\n"
        "flowCtrl_Credit 4\n"
        "flowCtrl_Static_CS 0xff 0\n"
        "flowCtrlLevel 4 8 12 16 20 24 28\n"
        "flowCtrlWindow 16\n"
        "flowCtrlTimeoutLine 32\n"
        "flowCtrlSpreadCnt 4\n";

    // When niFlowCtrl is OFF, NIs must have m_flowCtrlEn == false even with flowCtrl_En true.
    {
        const fs::path dir = writeSyntheticRing("ni_off", 8, fcReq, "all");
        auto topo = ring::MultiDieTopology::load((dir / "system.cfg").string());
        ring::Mechanisms mech;
        mech.apply(topo->mechanisms);
        CHECK(!mech.niFlowCtrl);
        ring::MultiRingFabric fab(topo, mech);
        auto *net = fab.die(0).eslRing().m_ringList.at(0)->m_networkList.at(chi_interface::Req_CHANNEL).at(0);
        int checked = 0;
        for (auto *cs : net->m_csList) {
            for (auto *ni : cs->m_niList) {
                if (!ni) continue;
                CHECK(!ni->m_flowCtrlEn);
                checked++;
            }
        }
        CHECK(checked > 0);
    }

    // When niFlowCtrl is ON, NIs enable FC and run workFc/xferFc end-to-end without leaking flits.
    {
        const fs::path dir = writeSyntheticRing("ni_on", 8, fcReq, "all,niFlowCtrl");
        auto topo = ring::MultiDieTopology::load((dir / "system.cfg").string());
        ring::Mechanisms mech;
        mech.apply(topo->mechanisms);
        CHECK(mech.niFlowCtrl);

        ring::MultiRingFabric fab(topo, mech);
        auto *net = fab.die(0).eslRing().m_ringList.at(0)->m_networkList.at(chi_interface::Req_CHANNEL).at(0);
        int checked = 0;
        for (auto *cs : net->m_csList) {
            for (auto *ni : cs->m_niList) {
                if (!ni) continue;
                CHECK(ni->m_flowCtrlEn);
                checked++;
            }
        }
        CHECK(checked > 0);

        fabric::SimKernel k;
        fab.elaborate(k);
        endpoints::NodeSet nodes(fab);
        endpoints::RequestStats rstats;
        auto reqs = fab.portsWithRole(fabric::Role::Requester);
        auto mems = fab.portsWithRole(fabric::Role::Memory);
        CHECK_EQ(mems.size(), std::size_t(1));
        const fabric::GlobalPortId memId = mems[0]->info().id;
        auto pick = [memId](std::mt19937_64 &, const fabric::GlobalPortId &) { return memId; };
        int idx = 0;
        const std::int64_t perReq = 25;
        for (auto *p : reqs) {
            endpoints::SyntheticRequester::Params rp;
            rp.ghz = 1.0;
            rp.rate = 1.0;
            rp.maxRequests = perReq;
            rp.size = 64;
            rp.readFraction = 0.5;
            rp.outstanding = 16;
            rp.seed = 100 + idx++;
            nodes.bind(nodes.add<endpoints::SyntheticRequester>("r" + std::to_string(idx), rp, pick, rstats), *p);
        }
        nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("m0", 6.0), *mems[0]);
        nodes.finalize(k);

        int steps = 0;
        k.runUntil([&] { return ++steps % 16 == 0 && !nodes.busy() && fab.quiescent(); }, fabric::nsToTicks(5e6));
        CHECK(!nodes.busy() && fab.quiescent());
        CHECK_EQ(rstats.readsDone + rstats.writesDone, static_cast<std::int64_t>(reqs.size()) * perReq);
    }
}

TEST(ring_fc_for_all_cs_and_rw_split_config) {
    // flowCtrl_For_ALLCS enables every NI without requiring a Static_CS mask.
    const std::string fcReq =
        "flowCtrl_En true\n"
        "flowCtrl_For_ALLCS true\n"
        "flowCtrlRate_For_ALLCS 49\n"
        "flowCtrlWindow 16\n"
        "flowCtrlTimeoutLine 32\n"
        "flowCtrlSpreadCnt 4\n"
        "flowCtrlLevel 4 8 12 16 20 24 28\n"
        "flowCtrlRWSplit true\n"
        "flowCtrlEjectFeedback true\n"
        "flowCtrlGateMask 1\n"
        "flowCtrlBaseRate 1.0\n"
        "flowCtrlSlope 0.3\n"
        "flowCtrlClassIsolate true\n"
        "flowCtrlMixedGateMask 5\n"
        "flowCtrlMixedBaseRate 0.55\n"
        "flowCtrlMixedSlope 0.2\n";
    const fs::path dir = writeSyntheticRing("for_all", 8, fcReq, "all,niFlowCtrl");
    auto topo = ring::MultiDieTopology::load((dir / "system.cfg").string());
    ring::Mechanisms mech;
    mech.apply(topo->mechanisms);
    CHECK(mech.niFlowCtrl);
    ring::MultiRingFabric fab(topo, mech);
    auto *net = fab.die(0).eslRing().m_ringList.at(0)->m_networkList.at(chi_interface::Req_CHANNEL).at(0);
    int checked = 0;
    for (auto *cs : net->m_csList) {
        for (auto *ni : cs->m_niList) {
            if (!ni) continue;
            CHECK(ni->m_flowCtrlEn);
            CHECK(ni->m_flowCtrlRwSplit);
            CHECK(ni->m_flowCtrlEjectFeedback);
            CHECK_EQ(ni->m_flowCtrlGateMask, 1u);
            CHECK(ni->m_flowCtrlBaseRate == 1.0);
            CHECK(ni->m_flowCtrlSlope == 0.3);
            CHECK(ni->m_flowCtrlClassIsolate);
            CHECK_EQ(ni->m_flowCtrlMixedGateMask, 5u);
            CHECK(ni->m_flowCtrlMixedBaseRate == 0.55);
            CHECK(ni->m_flowCtrlMixedSlope == 0.2);
            checked++;
        }
    }
    CHECK(checked > 0);

    chi_interface::TSocCfg soc;
    double socTime = 0.0;
    soc.m_pSocTime = &socTime;
    soc.m_cfgPath = dir.string() + "/";
    soc.m_mechNiFlowCtrl = true;
    totem_v2_chi_ring::TRingConfig cfg((dir / "ring_cfg/Network_parameter0.csv").string(), &soc, "Req");
    CHECK(cfg.m_flowCtrlForAllCs);
    CHECK_EQ(cfg.m_flowCtrlRateForAllCs, 49u);
    CHECK(cfg.m_flowCtrlRwSplit);
    CHECK(cfg.m_flowCtrlEjectFeedback);
    CHECK_EQ(cfg.m_flowCtrlGateMask, 1u);
    CHECK(cfg.m_flowCtrlBaseRate == 1.0);
    CHECK(cfg.m_flowCtrlSlope == 0.3);
    CHECK(cfg.m_flowCtrlClassIsolate);
    CHECK_EQ(cfg.m_flowCtrlMixedGateMask, 5u);
    CHECK(cfg.m_flowCtrlMixedBaseRate == 0.55);
    CHECK(cfg.m_flowCtrlMixedSlope == 0.2);
}

TEST(ring_fc_12top_req_enabled_smoke) {
    // Enable top REQ flow control on the real 12top top-die ring topology
    // (2 rings x 21 CS, 20 AIC + 16 COC NIs) and verify no deadlock or flit loss.
    const fs::path srcDir = fs::path(FABRIC_TEST_DATA_DIR) / "dv200/parameter_AI_top/ring_cfg";
    const fs::path tmpRoot = fs::temp_directory_path() / "noc_ring_fc_12top_smoke";
    fs::remove_all(tmpRoot);
    const fs::path dstCfg = tmpRoot / "parameter_AI_top/ring_cfg";
    fs::create_directories(dstCfg);
    for (const auto &entry : fs::directory_iterator(srcDir))
        fs::copy_file(entry.path(), dstCfg / entry.path().filename(), fs::copy_options::overwrite_existing);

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

TEST(ring_etag_fc_synthetic_smoke) {
    const fs::path dir = writeSyntheticRing(
        "etag_fc", 6, "etagReserveCycle 8\netagFcEn true\netagFcWindow 16\netagFcLevel 2 4 6\n", "all");
    auto topo = ring::MultiDieTopology::load((dir / "system.cfg").string());
    ring::Mechanisms mech;
    mech.apply(topo->mechanisms);
    ring::MultiRingFabric fab(topo, mech);

    fabric::SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    endpoints::RequestStats rstats;
    auto reqs = fab.portsWithRole(fabric::Role::Requester);
    auto mems = fab.portsWithRole(fabric::Role::Memory);
    const fabric::GlobalPortId memId = mems[0]->info().id;
    auto pick = [memId](std::mt19937_64 &, const fabric::GlobalPortId &) { return memId; };
    int idx = 0;
    const std::int64_t perReq = 20;
    for (auto *p : reqs) {
        endpoints::SyntheticRequester::Params rp;
        rp.ghz = 1.0;
        rp.rate = 0.8;
        rp.maxRequests = perReq;
        rp.size = 64;
        rp.readFraction = 0.5;
        rp.outstanding = 16;
        rp.seed = 300 + idx++;
        nodes.bind(nodes.add<endpoints::SyntheticRequester>("er" + std::to_string(idx), rp, pick, rstats), *p);
    }
    nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("em0", 8.0), *mems[0]);
    nodes.finalize(k);

    int steps = 0;
    k.runUntil([&] { return ++steps % 16 == 0 && !nodes.busy() && fab.quiescent(); }, fabric::nsToTicks(5e6));
    CHECK(!nodes.busy() && fab.quiescent());
    CHECK_EQ(rstats.readsDone + rstats.writesDone, static_cast<std::int64_t>(reqs.size()) * perReq);
}

TEST(ring_nixbar_pipe_and_crossbar) {
    double socTime = 0.0;
    chi_interface::TSocCfg soc;
    soc.m_pSocTime = &socTime;
    soc.m_nocClkPeriod = 1.0;
    const std::vector<uint32_t> subCnt = {1, 1, 1, 1};

    // 1. Shipped crossbar TOML + dynamic port gating.
    const std::string xbarToml = ft::dataDir() + "/dv200/parameter_AI_bottom/ring_cfg/nixbar_common.toml";
    totem_v2_chi_ring::TNetworkInterfaceXbar xbar("test_xbar", &soc, xbarToml, subCnt);
    CHECK(xbar.m_mode == totem_v2_chi_ring::NIXbarMode::NIXBAR_CROSSBAR);
    CHECK_EQ(xbar.m_leftPortNum, 2u);
    CHECK_EQ(xbar.m_rightPortNum, 2u);

    auto *l2r = xbar.m_pChnList.at(static_cast<size_t>(totem_v2_chi_ring::NIXbarDirection::LEFT_TO_RIGHT))
                    .at(chi_interface::Req_CHANNEL)
                    .at(0);
    xbar.m_cycleWork = 1;
    l2r->work_phase();
    CHECK(l2r->peekCredit(0) > 0u);
    l2r->popCredit(0);

    auto *req = new chi_interface::CHIReqInfo();
    req->flit_srcid = 0x10;
    req->flit_tgtid = 0x200;
    auto *flit = new totem_v2_chi_ring::NetworkFlit(req);
    l2r->pushFlit(flit, 0);
    CHECK(l2r->isSrcPortInFlight(0));

    totem_v2_chi_ring::NetworkFlit *out = nullptr;
    for (int cyc = 2; cyc <= 8 && !out; cyc++) {
        xbar.m_cycleWork = static_cast<uint64_t>(cyc);
        l2r->work_phase();
        for (uint32_t tp = 0; tp < 2; tp++) {
            out = l2r->peekFlit(tp);
            if (out) {
                CHECK(l2r->isTgtPortInFlight(tp));
                l2r->popFlit(tp);
                CHECK(!l2r->isTgtPortInFlight(tp));
                break;
            }
        }
    }
    CHECK(out == flit);
    delete req;
    delete flit;

    CHECK(xbar.setRightPortTxEnable(1, false));
    CHECK(!xbar.isRightPortTxEnabled(1));
    CHECK(xbar.isRightPortDrained(1, true));
    CHECK(xbar.setRightPortTxEnable(1, true));
    CHECK(xbar.isRightPortTxEnabled(1));

    // 2. Pipe mode synthetic TOML.
    const fs::path pipeToml = fs::temp_directory_path() / "noc_test_nixbar_pipe.toml";
    std::ofstream(pipeToml) << "mode = \"pipe\"\nleft_port_num = 2\nright_port_num = 2\n"
                               "left_port_en = [true, true]\nright_port_en = [true, true]\n"
                               "pipe_depth = 4\npipe_latency = 1\n";
    double socTime2 = 0.0;
    chi_interface::TSocCfg soc2;
    soc2.m_pSocTime = &socTime2;
    soc2.m_nocClkPeriod = 1.0;
    totem_v2_chi_ring::TNetworkInterfaceXbar pipeXbar("test_pipe", &soc2, pipeToml.string(), subCnt);
    CHECK(pipeXbar.m_mode == totem_v2_chi_ring::NIXbarMode::NIXBAR_PIPE);
    auto *pChn = pipeXbar.m_pChnList.at(static_cast<size_t>(totem_v2_chi_ring::NIXbarDirection::LEFT_TO_RIGHT))
                     .at(chi_interface::Req_CHANNEL)
                     .at(0);
    CHECK(pChn->peekCredit(1) > 0u);
    pChn->popCredit(1);
    auto *req2 = new chi_interface::CHIReqInfo();
    auto *flit2 = new totem_v2_chi_ring::NetworkFlit(req2);
    pChn->pushFlit(flit2, 1);
    CHECK(pChn->isSrcPortInFlight(1));
    totem_v2_chi_ring::NetworkFlit *pOut = nullptr;
    for (int cyc = 1; cyc <= 4 && !pOut; cyc++) {
        pipeXbar.m_cycleWork = static_cast<uint64_t>(cyc);
        pChn->work_phase();
        pOut = pChn->peekFlit(1);
    }
    CHECK(pOut == flit2);
    pChn->popFlit(1);
    CHECK(!pChn->isSrcPortInFlight(1));
    delete req2;
    delete flit2;
}

TEST(ring_srcfc_pcb_unit) {
    totem_v2_chi_ring::srcfc_pcb::RunParams p;
    p.enabled = true;
    p.priv = 4;
    p.pool = 2;
    p.gate = 1;
    p.hold = 2;
    p.hold_div = 4;
    p.t1 = 2;
    p.t2 = 4;
    p.t3 = 8;
    p.beat_shift = 3;

    totem_v2_chi_ring::srcfc_pcb::DioMonitor mon;
    CHECK_EQ(mon.level(p), 0u);
    mon.on_read_req(p, 16); // 16 beats >> 3 = 2 txns >= t1
    CHECK_EQ(mon.owed_beats(), 16u);
    CHECK_EQ(mon.level(p), 1u);
    mon.on_read_req(p, 16); // 32 beats >> 3 = 4 txns >= t2
    CHECK_EQ(mon.level(p), 2u);
    mon.on_read_dat();
    CHECK_EQ(mon.owed_beats(), 31u);

    totem_v2_chi_ring::srcfc_pcb::PcbCore<8> pcb;
    pcb.set_params(p);
    // Private slots (0..3) and shared borrow slots (4..5) while gate is open.
    CHECK(pcb.can_issue(0, 0));
    pcb.on_issue(0, 0);
    CHECK(pcb.can_issue(0, 4));
    pcb.on_issue(0, 4);
    pcb.on_issue(0, 4);
    CHECK(!pcb.can_issue(0, 4)); // pool exhausted
    pcb.on_release(0, 6);
    pcb.on_release(0, 5);

    // Busy level reloads hold[0], closing borrow until prescaler strobes decrement hold to 0.
    pcb.on_read_beat(0, 1);
    pcb.end_complete();
    CHECK(pcb.can_issue(0, 3));  // private still allowed
    CHECK(!pcb.can_issue(0, 4)); // borrow gated by hold

    for (uint64_t cyc = 0; cyc < p.hold * p.hold_div; cyc++) {
        if (totem_v2_chi_ring::srcfc_pcb::Prescaler::strobe(p, cyc)) {
            pcb.strobe(true);
        }
    }
    CHECK(pcb.can_issue(0, 4));
}

TEST(ring_fc_shared_mix_state_wiring) {
    const std::string fcReq =
        "flowCtrl_En true\n"
        "flowCtrl_For_ALLCS true\n"
        "flowCtrlRWSplit true\n"
        "flowCtrlClassIsolate true\n";
    const fs::path dir = writeSyntheticRing("mix_state", 8, fcReq, "all,niFlowCtrl");
    auto topo = ring::MultiDieTopology::load((dir / "system.cfg").string());
    ring::Mechanisms mech;
    mech.apply(topo->mechanisms);
    ring::MultiRingFabric fab(topo, mech);
    CHECK(fab.die(0).eslRing().m_fcMixState == &fab.fcTrafficMix());
}
