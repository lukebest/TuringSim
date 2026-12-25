// Tests of the TLM Home Agent (memory-simulator/homeagent): configuration,
// tag / lock components, latency / bandwidth / capacity on the dv200 fabric
// and the closed loop cores -> HA (CoreProtocol mem=ha).
#include "CoreProtocol.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/api/Interleave.h"
#include "memsim/homeagent/HaConfig.h"
#include "memsim/homeagent/ha/LockTable.h"
#include "memsim/homeagent/ha/TagDir.h"
#include "test_main.h"
#include "test_paths.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace fabric;
using memsim::HaConfig;
using memsim::HaCounters;
using memsim::MemParams;

namespace {

std::shared_ptr<const ring::MultiDieTopology> dv200() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    return t;
}

// Requester probe: records responses, answers DBIDResp with NCBWrData.
struct Req : TlmEndpoint {
    using TlmEndpoint::TlmEndpoint;
    std::vector<TxnPtr> got;
    Tick firstDbid = -1;
    std::map<std::uint64_t, std::shared_ptr<endpoints::ReqInfo>> writes;
    void onReceive(TxnPtr t, Tick now) override {
        if (t->opcode == endpoints::DBIDResp || t->opcode == endpoints::CompDBIDResp) {
            if (firstDbid < 0) firstDbid = now;
            auto info = writes.at(t->tag);
            auto d = endpoints::makeTxn(Channel::DAT, endpoints::NCBWrData, id(), t->src, t->tag, info->size, info);
            submit(std::move(d), now);
            if (t->opcode == endpoints::DBIDResp) return;
        }
        got.push_back(std::move(t));
    }
    bool busy() const override { return pendingSends() > 0; }
    const GlobalPortId &id() const { return ports_.at(0)->info().id; }
    void send(endpoints::Opcode op, const GlobalPortId &dst, std::uint64_t tag, std::uint64_t addr, std::uint32_t size,
              Tick at) {
        auto info = std::make_shared<endpoints::ReqInfo>();
        info->requestId = tag;
        info->size = size;
        info->addr = addr;
        info->kind = op == endpoints::ReadNoSnp      ? endpoints::ReqKind::Read
                     : op == endpoints::WriteNoSnp   ? endpoints::ReqKind::Write
                     : op == endpoints::AtomicStore  ? endpoints::ReqKind::AtomicStore
                                                     : endpoints::ReqKind::AtomicLoad;
        if (op != endpoints::ReadNoSnp) writes[tag] = info;
        submit(endpoints::makeTxn(Channel::REQ, op, id(), dst, tag, 0, info), at);
    }
};

// dv200 fabric, `nReq` probes on the first AIC ports, an HA (or a zero-latency
// reference memory) on every HA port.
struct Rig {
    ring::MultiRingFabric fab;
    SimKernel k;
    endpoints::NodeSet nodes;
    std::vector<Req *> reqs;
    std::vector<memsim::IHaNode *> has;
    std::vector<GlobalPortId> mems;

    Rig(int nReq, bool ha, const std::string &params = "") : fab(dv200(), ring::Mechanisms::none()), nodes(fab) {
        fab.elaborate(k);
        auto aics = fab.portsWithRole(Role::Requester);
        for (int i = 0; i < nReq; i++) {
            auto &r = nodes.add<Req>("req" + std::to_string(i));
            nodes.bind(r, *aics[static_cast<std::size_t>(i)]);
            reqs.push_back(&r);
        }
        const MemParams p = MemParams::parse(params);
        for (auto *m : fab.portsWithRole(Role::Memory)) {
            mems.push_back(m->info().id);
            if (ha) {
                memsim::IHaNode *h = nullptr;
                nodes.bind(nodes.adopt(memsim::createHaNode(p, static_cast<std::uint32_t>(has.size()), &h)), *m);
                has.push_back(h);
            } else {
                nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("mem" + m->info().name, 0.0), *m);
            }
        }
        std::sort(mems.begin(), mems.end());
        nodes.finalize(k);
    }
    bool run(double maxNs = 1e6) {
        int steps = 0;
        k.runUntil([&] { return ++steps % 64 == 0 && !nodes.busy() && fab.quiescent(); }, nsToTicks(maxNs));
        return !nodes.busy() && fab.quiescent();
    }
    HaCounters total() const {
        HaCounters c;
        for (auto *h : has) c.merge(h->counters());
        return c;
    }
    std::size_t received() const {
        std::size_t n = 0;
        for (auto *r : reqs) n += r->got.size();
        return n;
    }
};

const char *kShared = "task M=256 N=256 K=256 tm=128 tn=128 tk=64 a=0 b=0x100000 c=0x200000 block_dim=4";

CoreRunResult runSpec(const std::string &spec, const std::string &workload) {
    auto s = CoreWorkloadSpec::parse("workload=inline " + spec);
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    return runCoreWorkload(fab, s, coresim::TaskTable::parse(workload), coresim::CoreParams(), "", "t");
}

std::string text(const Stats &s) {
    std::ostringstream os;
    s.write(os);
    return os.str();
}

} // namespace

// ---------------------------------------------------------------- configuration

TEST(ha_config_defaults_and_shipped_file) {
    const HaConfig d;
    CHECK_EQ(d.protocolQueue, 88);
    CHECK_EQ(d.lockTable, 192);
    CHECK_EQ(d.mergeBuffer, 62);
    CHECK_EQ(d.pipelines, 2);
    CHECK_EQ(d.dmcCount(), 2);
    CHECK_EQ(d.dmcBytesPerCycle(), 32u);
    const HaConfig f = HaConfig::from(MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_hha.cfg"));
    CHECK_EQ(f.protocolQueue, d.protocolQueue);
    CHECK_EQ(f.lockTable, d.lockTable);
    CHECK_EQ(f.mergeBuffer, d.mergeBuffer);
    CHECK_EQ(f.subPorts[1], 2);
    CHECK_EQ(f.subPorts[3], 2);
    CHECK_EQ(f.dirSets, 512);
    CHECK_EQ(f.tagWays, 10);
    CHECK_EQ(f.l2Count, 3);
    CHECK(f.dirGlobalSets);
    CHECK(!HaConfig::from(MemParams::parse("p_dir_global_set_en=0")).dirGlobalSets);
    CHECK_EQ(f.lockCapacity, 0);
    CHECK_EQ(f.lockTablePoolCount(), 192);
    CHECK_EQ(f.txDatLimitBytesPerCycle, 44.0);
    CHECK_EQ(f.txDatLimitThreshold, 1024.0);
    CHECK_EQ(f.dmcGhz, 1.6);
    CHECK_EQ(f.ghz, 1.8);
}

TEST(ha_config_errors) {
    CHECK_THROWS(HaConfig::from(MemParams::parse("p_bogus=1")));
    CHECK_THROWS(HaConfig::from(MemParams::parse("compression_en=1")));
    CHECK_THROWS(HaConfig::from(MemParams::parse("p_pipelineCnt=0")));
    CHECK_THROWS(HaConfig::from(MemParams::parse("p_sub_port_cnt_list=1,2,1")));
    CHECK_THROWS(HaConfig::from(MemParams::parse("cacheline_size=200")));
    CHECK_THROWS(HaConfig::from(MemParams::parse("p_dmcDatBusWidthInBit=250")));
    CHECK_THROWS(memsim::createHaNode(MemParams::parse("didt_enable=1"), 0, nullptr));
    CHECK_EQ(HaConfig::from(MemParams::parse("compression_en=0")).lockTable, 192);
}

// ---------------------------------------------------------------- components

TEST(ha_tagdir_lru_and_dirty_victims) {
    memsim::ha::TagDir t(1, 1, 2, 4); // one set, two ways
    CHECK_EQ(t.missing(10, 0xf), 0xfu);
    CHECK(!t.fill(10, 0x3, false).valid);
    CHECK_EQ(t.missing(10, 0xf), 0xcu); // partially valid
    CHECK(!t.fill(11, 0xf, true).valid);
    CHECK_EQ(t.missing(10, 0x3), 0u); // touches 10: 11 becomes LRU
    const auto v = t.fill(12, 0xf, false);
    CHECK(v.valid);
    CHECK_EQ(v.line, 11u);
    CHECK_EQ(v.dirtyMask, 0xfu);
    CHECK(t.contains(10));
    CHECK(!t.contains(11));
}

TEST(ha_lock_table_park_and_release) {
    memsim::ha::LockTable l(2);
    l.lock(1, 4, 6); // a 512B request locks two lines
    CHECK_EQ(l.conflict(5, 6), 1u);
    CHECK_EQ(l.conflict(6, 7), 0u);
    l.park(1, 7);
    l.park(1, 8);
    l.lock(2, 6, 7);
    CHECK(l.full());
    const auto w = l.release(1);
    CHECK_EQ(w.size(), std::size_t(2));
    CHECK_EQ(w[0], 7u);
    CHECK_EQ(l.conflict(4, 6), 0u);
    CHECK_EQ(l.peak(), 2);
}

// ---------------------------------------------------------------- one HA

TEST(ha_zero_load_latency_miss_and_hit) {
    auto lat = [](bool ha, const std::string &params = "") {
        Rig r(1, ha, params);
        const GlobalPortId h = r.mems[0];
        r.reqs[0]->send(endpoints::ReadNoSnp, h, 1, 0x1000, 256, 0);
        r.reqs[0]->send(endpoints::ReadNoSnp, h, 2, 0x1000, 256, nsToTicks(1000));
        CHECK(r.run());
        CHECK_EQ(r.reqs[0]->got.size(), std::size_t(2));
        if (ha) {
            CHECK_EQ(r.total().tagMiss, 1);
            CHECK_EQ(r.total().tagHit, 1);
            CHECK_EQ(r.total().dmcRdBytes, 256);
        }
        return std::make_pair(ticksToNs(r.reqs[0]->got[0]->delivered),
                              ticksToNs(r.reqs[0]->got[1]->delivered) - 1000.0);
    };
    // HBM deterministic: TDM wake-up and refresh off.
    const std::string det = "hbm.TDM_BYP=1 hbm.AREF_EN=0";
    const auto ref = lat(false), ha = lat(true, det), dflt = lat(true), stub = lat(true, det + " l2_model=stub"),
               dstub = lat(true, "dmc_model=stub"), dslow = lat(true, "dmc_model=stub dmc_latency_ns=160");
    const double miss = ha.first - ref.first, hit = ha.second - ref.second;
    std::cout << "   HA zero-load read 256B: miss +" << miss << " ns (with TDM +" << dflt.first - ref.first
              << ", DMC stub +" << dstub.first - ref.first << "), hit +" << hit << " ns over a 0-ns memory"
              << std::endl;
    // miss: HA ingress 1 + tag 2 + data delay 2 HHA cycles; HBM: AR 1 + ctrl 4
    // DMC cycles, closed bank: tRCD, the 8 bursts of the line share one bank
    // (512B interleave block) -> 7 x tCCD_L, RL, last beat, R 1 DMC cycle.
    const memsim::HbmConfig hc;
    const double cyc = 1 / 1.8, dmc = 1 / hc.dmcGhz,
                 expMiss = 5 * cyc + 5 * dmc + (hc.tRCD + 7 * hc.tCCD_L + hc.rl + 1) * hc.tDfiNs + dmc;
    CHECK(miss >= expMiss - 1 && miss <= expMiss + 3);
    // TDM may only add its wake-up wait (at most one 160-cycle frame)
    CHECK(dflt.first - ha.first > -1e-6 && dflt.first - ha.first <= 160 * dmc + 1);
    // stub DMC: 8 x 1.6 GHz cycles + 60 ns
    const double expStub = 5 * cyc + 8 / 1.6 + 60;
    CHECK(std::abs((dstub.first - ref.first) - expStub) <= 3);
    CHECK(std::abs((dslow.first - dstub.first) - 100.0) < 1.0);
    CHECK(std::abs(dslow.second - dstub.second) < 1e-6);
    // hit: ingress 1 + tag 2, L2Buffer 256B read 18 L2 cycles (same 1.8 GHz,
    // test_l2buffer.cpp, answers 一.2), data delay 2
    const double expHit = (3 + 18 + 2) * cyc;
    CHECK(hit >= expHit - 1 && hit <= expHit + 3);
    // stub: 2 transfer + 16 latency cycles instead of the L2Buffer
    const double stubHit = stub.second - ref.second;
    CHECK(std::abs(stubHit - (3 + 2 + 16 + 2) * cyc) <= 3);
    CHECK(std::abs((stub.first - ref.first) - miss) < 1e-6);
}

TEST(ha_read_bandwidth_dmc_and_tx_limit) {
    // Many distinct-line 256B misses into one HA from 16 requesters.
    auto bw = [](const std::string &params) {
        Rig r(16, true, params);
        const GlobalPortId h = r.mems[0];
        const int perReq = 64;
        std::uint64_t tag = 0;
        for (auto *q : r.reqs)
            for (int i = 0; i < perReq; i++, tag++) q->send(endpoints::ReadNoSnp, h, tag, tag * 256, 256, 0);
        CHECK(r.run(1e6));
        CHECK_EQ(r.received(), r.reqs.size() * perReq);
        Tick first = std::numeric_limits<Tick>::max(), last = 0;
        for (auto *q : r.reqs)
            for (auto &t : q->got) {
                first = std::min(first, t->delivered);
                last = std::max(last, t->delivered);
            }
        const double gbps = 256.0 * static_cast<double>(r.received() - 1) / ticksToNs(last - first);
        return std::make_pair(gbps, r.total());
    };
    // HBM: one channel per DMC, 38.4 GB/s each (2 x 38.4 = 76.8 per HA). The
    // TX DAT limiter is per DAT sub-channel (doc 4.3: 44 x 2 x 1.8G = 158 GB/s
    // per HA), so by default it does not bind; 10 B/cycle (2 x 18 GB/s) does.
    const auto def = bw(""), lim = bw("p_txdat_limit_byte_per_cycle=10"), open = bw("p_txdat_limit_en=0"),
               oneDmc = bw("p_txdat_limit_en=0 p_dmc_cnt_per_pipe=0.5");
    const auto stub = bw("dmc_model=stub p_txdat_limit_en=0"),
               stubLim = bw("dmc_model=stub p_txdat_limit_byte_per_cycle=20");
    std::cout << "   HA read bandwidth (HBM): " << def.first << " GB/s (default), " << lim.first << " GB/s (tx limit 10 B), "
              << oneDmc.first << " GB/s (1 channel); DMC stub: " << stub.first << " GB/s (2 DMC), " << stubLim.first
              << " GB/s (tx limit 20 B)" << std::endl;
    CHECK(def.first <= 76.8 * 1.02 && def.first >= 76.8 * 0.85);
    CHECK(std::abs(def.first - open.first) < 1.0);
    CHECK_EQ(open.second.txDatLimitStallCycles, 0);
    CHECK(lim.first <= 36.0 * 1.02 && lim.first >= 36.0 * 0.85);
    CHECK(lim.second.txDatLimitStallCycles > 0);
    CHECK(oneDmc.first <= 38.4 * 1.02 && oneDmc.first >= 38.4 * 0.85);
    CHECK(def.second.hbm.rdBytes == def.second.dmcRdBytes);
    // the stub drives the same 2 x 38.4 GB/s pin rate as the HBM model
    CHECK(stub.first <= 76.8 * 1.02 && stub.first >= 76.8 * 0.9);
    CHECK(stubLim.first <= 72.0 * 1.02 && stubLim.first >= 72.0 * 0.85);
    CHECK_EQ(stub.second.hbm.rdReqs, 0);
}

TEST(ha_capacity_back_pressure_and_drain) {
    // 300 reads of one line: they serialise on the lock, park in the protocol
    // queue, fill it and back-pressure the NoC; everything still completes.
    Rig r(8, true);
    const GlobalPortId h = r.mems[0];
    std::uint64_t tag = 0;
    for (auto *q : r.reqs)
        for (int i = 0; i < 40; i++, tag++) q->send(endpoints::ReadNoSnp, h, tag, 0x4000, 64, 0);
    CHECK(r.run(1e6));
    CHECK_EQ(r.received(), std::size_t(320));
    const HaCounters c = r.total();
    CHECK_EQ(c.pqPeak, 88); // p_protocol_que_depth=88 per HHA shared by both pipelines (Round 20)
    CHECK(c.rxFull > 0);
    CHECK(c.lockConflicts > 0);
    CHECK_EQ(c.lockPeak, 1);
    CHECK_EQ(c.tagMiss, 1);
    CHECK_EQ(c.tagHit, 319);
}

TEST(ha_writes_atomics_and_merge_buffer) {
    Rig r(4, true, "p_merge_buffer_capacity=2");
    const GlobalPortId h = r.mems[0];
    std::uint64_t tag = 0;
    for (auto *q : r.reqs)
        for (int i = 0; i < 10; i++, tag++) {
            const auto op = i % 3 == 0 ? endpoints::WriteNoSnp : i % 3 == 1 ? endpoints::AtomicStore : endpoints::AtomicLoad;
            q->send(op, h, tag, tag * 256, 128, 0);
        }
    CHECK(r.run());
    CHECK_EQ(r.received(), std::size_t(40));
    std::size_t comps = 0, data = 0;
    for (auto *q : r.reqs)
        for (auto &t : q->got) (t->opcode == endpoints::Comp ? comps : data)++;
    CHECK_EQ(data, std::size_t(12)); // AtomicLoad at i = 2, 5, 8 on each of 4 requesters
    CHECK_EQ(comps, std::size_t(28));
    const HaCounters c = r.total();
    CHECK_EQ(c.mergePeak, 2);
    CHECK(c.mergeFull > 0);
    CHECK_EQ(c.writesIn, 16);
    CHECK_EQ(c.atomicsIn, 24);
    CHECK(c.dmcRdBytes > 0); // atomics fetch the old data
    CHECK_EQ(c.writeLatencyNs.n, 40);
}

TEST(ha_dirty_eviction_writes_back) {
    // 1 L2 x 1 set x 2 ways: the third written line evicts a dirty one.
    Rig r(1, true, "p_l2_cnt_per_hha=1 p_dirSetCntPerL2=1 p_l2CacheTagWayCnt=2");
    const GlobalPortId h = r.mems[0];
    for (std::uint64_t i = 0; i < 3; i++) r.reqs[0]->send(endpoints::WriteNoSnp, h, i, i * 256, 256, nsToTicks(500.0 * i));
    CHECK(r.run());
    const HaCounters c = r.total();
    CHECK_EQ(c.evictions, 1);
    CHECK_EQ(c.dirtyWritebacks, 1);
    CHECK_EQ(c.dmcWrBytes, 256);
    CHECK_EQ(c.hbm.wrBytes, 256); // the writeback reaches the HBM
    CHECK_EQ(c.hbm.wrReqs, 1);
    // the victim is read out of the L2Buffer before the DMC write
    CHECK_EQ(c.l2RdBytes, 256);
    CHECK_EQ(c.l2b.rdBytes, 256);
    CHECK_EQ(c.l2b.wrBytes, 3 * 256);
}

// ---------------------------------------------------------------- closed loop

TEST(ha_protocol_spec_and_loop) {
    CHECK_THROWS(CoreWorkloadSpec::parse("workload=x mem=dram"));
    CHECK_THROWS(CoreWorkloadSpec::parse("workload=x ha.p_pipelineCnt=1"));
    auto s = CoreWorkloadSpec::parse("workload=a/b/gemm.cfg mem=ha ha.p_lock_table_capacity=96");
    CHECK(s.haEnabled());
    CHECK_EQ(s.haParams().str("p_lock_table_capacity", ""), std::string("96"));
    CHECK(s.tag().find("_ha_p_lock_table_capacity96") != std::string::npos);
    CHECK_THROWS(runSpec("cores=1 mem=ha ha.compression_en=1", kShared));

    const std::string wl = std::string(kShared) + " out=atomic_f32";
    auto a = runSpec("cores=4 mem=ha perha=1", wl);
    auto b = runSpec("cores=4 mem=ha perha=1", wl);
    CHECK(a.drained);
    CHECK_EQ(text(a.stats), text(b.stats));
    CHECK_EQ(a.stats.get("haNodes"), 96.0);
    CHECK_EQ(a.stats.get("memoryBandwidthModelled"), 1.0);
    CHECK_EQ(a.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(a.stats.get("bytesRead"), a.stats.get("bytesReadExpected"));
    CHECK_EQ(a.stats.get("haReadBytes"), a.stats.get("bytesReadExpected"));
    CHECK(a.stats.get("haTagMiss") > 0);
    CHECK(a.stats.has("ha0_ReadsIn"));
    // The L2Buffers see exactly what the HAs send them (hits, fills, writes,
    // eviction reads), and drain.
    CHECK_EQ(a.stats.get("haL2bRdBytes"), a.stats.get("haL2RdBytes"));
    CHECK_EQ(a.stats.get("haL2bWrBytes"), a.stats.get("haL2WrBytes"));
    CHECK(a.stats.get("haL2bRdBankSucc") > 0);
    CHECK(a.stats.get("haL2bWrBankSucc") > 0);
    CHECK_EQ(a.stats.get("haL2bReadLatencyCount") + a.stats.get("haL2bWriteLatencyCount") > 0, true);
    // HBM behind the HAs: every DMC byte the HAs move reaches it.
    CHECK_EQ(a.stats.get("haHbmRdBytes"), a.stats.get("haDmcRdBytes"));
    CHECK_EQ(a.stats.get("haHbmWrBytes"), a.stats.get("haDmcWrBytes"));
    CHECK(a.stats.get("haHbmRd") > 0);
    CHECK(a.stats.get("haHbmEfficiency") > 0);
    CHECK_THROWS(runSpec("cores=1 mem=ha hbm.ECC_MERGE_ENABLE=1", kShared));
    CHECK_THROWS(runSpec("cores=1 hbm.TDM_BYP=1", kShared)); // needs mem=ha
    auto sh = CoreWorkloadSpec::parse("workload=a/b/gemm.cfg mem=ha hbm.TDM_BYP=1");
    CHECK_EQ(sh.haParams().str("hbm.TDM_BYP", ""), std::string("1"));
    CHECK(sh.tag().find("_hbm-TDM_BYP1") != std::string::npos);
    auto dstub = runSpec("cores=4 mem=ha ha.dmc_model=stub", wl);
    CHECK(dstub.drained);
    CHECK_EQ(dstub.stats.get("haHbmRdReqs"), 0.0);
    CHECK_EQ(dstub.stats.get("bytesRead"), dstub.stats.get("bytesReadExpected"));
    auto stub = runSpec("cores=4 mem=ha ha.l2_model=stub", wl);
    CHECK(stub.drained);
    CHECK_EQ(stub.stats.get("haL2bRdBankSucc"), 0.0);
    CHECK_EQ(stub.stats.get("bytesRead"), stub.stats.get("bytesReadExpected"));
    CHECK_THROWS(runSpec("cores=1 mem=ha l2b.bank_schd_strategy=5", kShared));
    CHECK_THROWS(runSpec("cores=1 l2b.bank_cnt=4", kShared)); // needs mem=ha
    auto sm = CoreWorkloadSpec::parse("workload=a/b/gemm.cfg mem=ha l2b.bank_cnt=4");
    CHECK_EQ(sm.haParams().str("l2b.bank_cnt", ""), std::string("4"));
    CHECK(sm.tag().find("_l2b-bank_cnt4") != std::string::npos);

    auto coc = runSpec("cores=4 mem=ha coc=on", wl);
    CHECK(coc.drained);
    CHECK_EQ(coc.stats.get("bytesRead"), coc.stats.get("bytesReadExpected"));
    CHECK_EQ(coc.stats.get("haReadBytes"), coc.stats.get("cocReadBytesOut"));
}

TEST(ha_protocol_shipped_file) {
    const std::string mem = MEMSIM_DATA_DIR;
    auto r = runSpec("cores=4 mem=ha hacfg=" + mem + "/dv200_hha.cfg l2cfg=" + mem + "/dv200_l2buffer.cfg hbmcfg=" + mem +
                         "/dv200_hbm.cfg",
                     kShared);
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("bytesRead"), r.stats.get("bytesReadExpected"));
    CHECK(r.stats.get("haL2bRdBankSucc") > 0);
    CHECK(r.stats.get("haHbmRd") > 0);
}

TEST(ha_12top_spec_calibration) {
    // Round 29 (P5): the main pipeline does not add p_pipelineDepth or
    // p_pipeline2_delay (the latter belongs to the disabled extended-directory
    // pipeline). Idle read hit and write CompDBIDResp therefore drop by 17 HHA
    // cycles from the old 48/34 targets to about 31/16 cycles.
    const std::string mem = MEMSIM_DATA_DIR;
    MemParams p = MemParams::load(mem + "/dv200_12top_hha.cfg");
    const MemParams l2p = MemParams::load(mem + "/dv200_12top_l2buffer.cfg");
    const MemParams hbmp = MemParams::load(mem + "/dv200_12top_hbm.cfg");
    for (const auto &kv : l2p.values()) p.set("l2b." + kv.first, kv.second);
    for (const auto &kv : hbmp.values()) p.set("hbm." + kv.first, kv.second);
    std::string flat;
    for (const auto &kv : p.values()) flat += kv.first + "=" + kv.second + " ";

    auto measure = [&](bool ha) {
        Rig r(1, ha, ha ? flat : "");
        const GlobalPortId h = r.mems[0];
        // 1. Write 256B -> warms L2 and gives write CompDBIDResp latency.
        r.reqs[0]->send(endpoints::WriteNoSnp, h, 1, 0x2000, 256, 0);
        // 2. Read 256B hit at t=2000 ns -> gives read hit latency.
        r.reqs[0]->send(endpoints::ReadNoSnp, h, 2, 0x2000, 256, nsToTicks(2000));
        CHECK(r.run());
        // With strictOrderEn=1 on HA, WriteNoSnp returns CompDBIDResp into got[0],
        // ReadNoSnp returns CompData into got[1]. For 0-ns ref memory, DBIDResp triggers
        // NCBWrData -> Comp into got[0] (adds extra fabric RTT, so measure read hit vs ref
        // and write vs single-trip ref read).
        CHECK_EQ(r.reqs[0]->got.size(), std::size_t(2));
        CHECK(r.reqs[0]->firstDbid >= 0);
        return std::make_pair(ticksToNs(r.reqs[0]->firstDbid),
                              ticksToNs(r.reqs[0]->got[1]->delivered) - 2000.0);
    };
    const auto ref = measure(false);
    const auto spec = measure(true);
    const double rdHitCyc = (spec.second - ref.second) * 1.8;
    const double wrCyc = (spec.first - ref.first) * 1.8;
    std::cout << "   12top HA spec idle: read hit " << rdHitCyc << " cyc (target 31), write CompDBIDResp " << wrCyc
              << " cyc (target 16)" << std::endl;
    CHECK(rdHitCyc >= 30.0 && rdHitCyc <= 32.0);
    CHECK(wrCyc >= 15.0 && wrCyc <= 17.0);

    // Capacity caps (p_miss_buf_capacity / p_datbuf_size) drain cleanly without deadlock.
    Rig capped(2, true, flat + " p_miss_buf_capacity=2 p_datbuf_size=4");
    for (int i = 0; i < 16; i++)
        capped.reqs[static_cast<std::size_t>(i % 2)]->send(endpoints::ReadNoSnp, capped.mems[0],
                                                           static_cast<std::uint64_t>(i + 1),
                                                           static_cast<std::uint64_t>(i) * 256ULL, 256, 0);
    CHECK(capped.run());
    CHECK_EQ(capped.received(), std::size_t(16));
}

TEST(ha_tagdir_slice_capacity_and_global_set_override) {
    // Default (globalSets=false): 3 independent L2 slices x sets. With sets=1,
    // slice = (line >> 0) % 3, so lines 0/1/2 hit three different slices.
    memsim::ha::TagDir sliced(3, 1, 1, 4, 1, 9, 8, false);
    CHECK(!sliced.fill(0, 0xf, false).valid);
    CHECK(!sliced.fill(1, 0xf, false).valid);
    CHECK(!sliced.fill(2, 0xf, false).valid);
    CHECK(sliced.contains(0));
    CHECK(sliced.contains(1));
    CHECK(sliced.contains(2));
    CHECK(sliced.fill(3, 0xf, true).valid); // reuses slice 0
    // globalSets=true keeps the legacy collapsed 512-set mode for A/B only.
    memsim::ha::TagDir global(3, 1, 1, 4, 1, 9, 8, true);
    CHECK(!global.fill(0, 0xf, false).valid);
    CHECK(global.fill(1, 0xf, false).valid);
}

TEST(ha_tagdir_internal_slice_set_hash) {
    // Internal 3-slice hash: set = fold9(line bits 0..8), slice = (line >> 9) % 3.
    memsim::ha::TagDir t(3, 512, 1, 4, 1, 9, 8, false);
    // L4=1 contributes set bit 0 and bit 4 => set 0x11, slice 0.
    CHECK(!t.fill(1ULL << 4, 0xf, false).valid);
    CHECK(t.contains(1ULL << 4));
    // Same low-9 fold, slice 0 again after adding 3 slices (3 << 9).
    CHECK(t.fill((1ULL << 4) | (3ULL << 9), 0xf, false).valid);
    CHECK(!t.contains(1ULL << 4));
    // Different slice with the same set index must not evict slice 0 line.
    CHECK(!t.fill(1ULL << 9, 0xf, false).valid); // slice 1, set 0
    CHECK(!t.fill(2ULL << 9, 0xf, false).valid); // slice 2, set 0
    CHECK(!t.fill(3ULL << 9, 0xf, false).valid); // slice 0, set 0
}

TEST(ha_tagdir_global_set_hash_bits) {
    // Global set index: localSet bits 0..3 XOR p[b], p[b+8], p[b+16];
    // bits 4..7 XOR only p[b], p[b+8] (p[20..23] must not affect the set).
    const std::uint64_t line20 = 1ULL << 20;
    const std::uint64_t line16 = 1ULL << 16;
    const std::uint64_t line12 = 1ULL << 12;

    memsim::ha::TagDir t20(1, 512, 1, 4, 1, 9, 8, true);
    CHECK(!t20.fill(0, 0xf, false).valid);
    const auto v20 = t20.fill(line20, 0xf, false); // same set 0 in fixed hash
    CHECK(v20.valid);
    CHECK_EQ(v20.line, std::uint64_t(0));

    memsim::ha::TagDir t16(1, 512, 1, 4, 1, 9, 8, true);
    CHECK(!t16.fill(0, 0xf, false).valid);
    CHECK(!t16.fill(line16, 0xf, false).valid); // p[16] hits localSet bit 0
    CHECK(t16.contains(0));

    memsim::ha::TagDir t12(1, 512, 1, 4, 1, 9, 8, true);
    CHECK(!t12.fill(0, 0xf, false).valid);
    CHECK(!t12.fill(line12, 0xf, false).valid); // p[12] hits localSet bit 4
    CHECK(t12.contains(0));

    memsim::ha::TagDir tPipe(1, 512, 1, 4, 1, 9, 8, true);
    CHECK(!tPipe.fill(0, 0xf, false).valid);
    CHECK(!tPipe.fill(2, 0xf, false).valid); // pipeBit selects set 1
    CHECK(tPipe.contains(0));
}

namespace {
std::uint64_t expectedTagDirBucket(int mode, int msbBit, int dmcCount, std::uint64_t line,
                                   const memsim::Interleaver *intlv) {
    constexpr int lineLog = 8;
    constexpr int intlvLog = 9;
    const std::uint64_t pa = line << lineLog;
    const std::uint64_t lin = intlv ? intlv->linearize(pa) : pa;
    std::uint64_t x = lin;
    if (mode == 2) {
        x = memsim::deinterleaveAddr(lin, static_cast<std::uint64_t>(intlv->hhaNum()), intlvLog);
    } else if (mode == 3) {
        x = memsim::deinterleaveAddr(lin, static_cast<std::uint64_t>(intlv->hhaNum()) * dmcCount, intlvLog);
    } else if (mode == 4) {
        x = (lin & 0x1ffULL) | ((lin >> 10) << 9);
    } else if (mode == 5) {
        x = (lin & ~(1ULL << 9)) | (((lin >> msbBit) & 1ULL) << 9);
    } else if (mode == 6) {
        x = memsim::deinterleaveAddr(lin, std::max<std::uint64_t>(1, static_cast<std::uint64_t>(intlv->hhaNum()) / 2),
                                     intlvLog);
    } else if (mode == 7) {
        const int b0 = msbBit;
        const int b1 = (b0 + 1 < 64) ? (b0 + 1) : b0;
        const std::uint64_t repl = (((lin >> b0) & 1ULL) << 9) | (((lin >> b1) & 1ULL) << 10);
        const std::uint64_t t = (lin & ~(3ULL << 9)) | repl;
        x = (t & 0x7ffULL) | ((t >> 12) << 11);
    }
    const std::uint64_t p = x >> lineLog;
    std::uint64_t localSet = 0;
    for (int b = 0; b < 8; ++b) {
        std::uint64_t bit = ((p >> b) ^ (p >> (b + 8))) & 1ULL;
        if (b < 4) bit ^= (p >> (b + 16)) & 1ULL;
        localSet |= (bit << b);
    }
    int pipeBit = static_cast<int>((p >> 1) & 1ULL);
    if (intlv && mode != 1) {
        try {
            pipeBit = intlv->daw(pa).haPipId & 1;
        } catch (const std::exception &) {
        }
    }
    return ((localSet << 1) | static_cast<std::uint64_t>(pipeBit)) % 512ULL;
}
} // namespace

TEST(ha_tagdir_set_modes) {
    memsim::MemParams daw = memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg");
    memsim::Interleaver intlv(daw, 188);
    auto verifyMode = [&](int mode, int msbBit, bool useIntlv) {
        const memsim::Interleaver *ip = useIntlv ? &intlv : nullptr;
        memsim::ha::TagDir t(1, 512, 1, 4, useIntlv ? 188 : 0, 9, 8, true, ip, mode, msbBit, 2);
        const std::uint64_t b0 = expectedTagDirBucket(mode, msbBit, 2, 0, ip);
        std::uint64_t same = 0, diff = 0;
        for (std::uint64_t line = 1; line < 200000 && (!same || !diff); ++line) {
            const std::uint64_t b = expectedTagDirBucket(mode, msbBit, 2, line, ip);
            if (b == b0 && !same) same = line;
            else if (b != b0 && !diff) diff = line;
        }
        CHECK(same != 0);
        CHECK(diff != 0);
        CHECK(!t.fill(0, 0xf, false).valid);
        CHECK(!t.fill(diff, 0xf, false).valid);
        CHECK(t.contains(0));
        const auto v = t.fill(same, 0xf, false);
        CHECK(v.valid);
        CHECK_EQ(v.line, std::uint64_t(0));
        CHECK(t.contains(same));
    };
    for (int mode = 0; mode <= 7; ++mode) verifyMode(mode, 37, true);
    verifyMode(1, 37, false);
    verifyMode(4, 37, false);
    verifyMode(5, 21, false);
    verifyMode(5, 37, false);
    verifyMode(7, 37, false);
    bool msbDiffers = false;
    for (std::uint64_t line = 0; line < 200000 && !msbDiffers; ++line) {
        msbDiffers = expectedTagDirBucket(5, 21, 2, line, &intlv) !=
                     expectedTagDirBucket(5, 37, 2, line, &intlv);
    }
    CHECK(msbDiffers);
    CHECK_THROWS(memsim::ha::TagDir(1, 512, 1, 4, 0, 9, 8, true, nullptr, 2, 37, 2));
    CHECK_THROWS(memsim::ha::TagDir(1, 512, 1, 4, 0, 9, 8, true, nullptr, 3, 37, 2));
    CHECK_THROWS(memsim::ha::TagDir(1, 512, 1, 4, 0, 9, 8, true, nullptr, 6, 37, 2));
    CHECK_THROWS(memsim::ha::TagDir(1, 512, 1, 4, 0, 9, 8, true, nullptr, 8, 37, 2));
    CHECK_THROWS(memsim::ha::TagDir(1, 512, 1, 4, 0, 9, 8, true, nullptr, -1, 37, 2));
    CHECK_THROWS(memsim::ha::TagDir(1, 512, 1, 4, 0, 9, 8, true, nullptr, 5, 64, 2));
}

TEST(ha_config_dir_set_mode_validation) {
    const HaConfig d;
    CHECK_EQ(d.dirSetMode, 0);
    CHECK_EQ(d.dirSetMsbBit, 37);
    const HaConfig m = HaConfig::from(MemParams::parse("p_dir_set_mode=5 p_dir_set_msb_bit=21"));
    CHECK_EQ(m.dirSetMode, 5);
    CHECK_EQ(m.dirSetMsbBit, 21);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_dir_set_mode=6")).dirSetMode, 6);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_dir_set_mode=7")).dirSetMode, 7);
    CHECK_THROWS(HaConfig::from(MemParams::parse("p_dir_set_mode=8")));
    CHECK_THROWS(HaConfig::from(MemParams::parse("p_dir_set_mode=-1")));
    CHECK_THROWS(HaConfig::from(MemParams::parse("p_dir_set_msb_bit=64")));
}

TEST(core_protocol_pg_vring_boost_parse) {
    CHECK_EQ(CoreWorkloadSpec::parse("stim=a.csv pgVringBoost=0").str("pgVringBoost", ""), "0");
    CHECK_EQ(CoreWorkloadSpec::parse("stim=a.csv pgVringBoost=1").str("pgVringBoost", ""), "1");
    CHECK_EQ(CoreWorkloadSpec::parse("stim=a.csv pgVringBoost=false").str("pgVringBoost", ""), "false");
    CHECK_EQ(CoreWorkloadSpec::parse("stim=a.csv pgVringBoost=true").str("pgVringBoost", ""), "true");
    CHECK_THROWS(CoreWorkloadSpec::parse("stim=a.csv pgVringBoost=2"));
}

TEST(ha_tagdir_invalidate) {
    memsim::ha::TagDir t(1, 1, 2, 4);
    CHECK(!t.fill(10, 0xf, true).valid);
    CHECK(t.contains(10));
    CHECK_EQ(t.dirtyMask(10), 0xfu);
    CHECK(t.invalidate(10));
    CHECK(!t.invalidate(10));
    CHECK(!t.contains(10));
    CHECK_EQ(t.missing(10, 0xf), 0xfu);
}

TEST(ha_proxy_l2_cache_hit_miss_coherence_and_no_deadlock) {
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;
    const memsim::Interleaver intlv(memsim::MemParams::load(mem + "/dv200_12top_daw.cfg"), 188);

    // Find 4 unique 256B lines homed on die0 (haId < 94) and 4 on die7 (haId >= 94),
    // all on distinct 512B granules so each is fetched from HBM once.
    std::vector<std::uint64_t> d0Addrs, d7Addrs;
    for (std::uint64_t i = 0; i < 4096 && (d0Addrs.size() < 4 || d7Addrs.size() < 4); ++i) {
        const std::uint64_t a = 0x90c0000000ULL + i * 512ULL;
        const int hid = intlv.daw(a).haId;
        if (hid < 94 && d0Addrs.size() < 4) d0Addrs.push_back(a);
        else if (hid >= 94 && d7Addrs.size() < 4) d7Addrs.push_back(a);
    }
    CHECK_EQ(d0Addrs.size(), std::size_t(4));
    CHECK_EQ(d7Addrs.size(), std::size_t(4));

    auto firstAicNode = [&](int dieId) {
        const auto &d = topo->dies.at(static_cast<std::size_t>(dieId));
        for (const auto &dev : d.mr->devices) {
            if (dev.deviceKind == ring::DeviceKind::AIC && !dev.legs.empty()) {
                const auto &ni = dev.legs[0][0];
                return "0." + std::to_string(dieId) + "." + std::to_string(ni.ring) + "." + std::to_string(ni.cs);
            }
        }
        CHECK(false);
        return std::string();
    };
    const std::string nDie1 = firstAicNode(1);
    const std::string nDie8 = firstAicNode(8);

    const std::filesystem::path tmpStim =
        std::filesystem::temp_directory_path() / "moonsim_test_ha_proxy_l2_stim.csv";
    {
        std::ofstream os(tmpStim);
        os << "#cycle,node,type,addr,size,axiid\n";
        std::uint64_t seq = 1;
        // Phase 1 (cycle 0): simultaneous cross-half remote misses (stress mutual D2D deadlock).
        for (std::uint64_t a : d7Addrs) os << "0," << nDie1 << ",0,0x" << std::hex << a << std::dec << ",256," << seq++ << "\n";
        for (std::uint64_t a : d0Addrs) os << "0," << nDie8 << ",0,0x" << std::hex << a << std::dec << ",256," << seq++ << "\n";
        // Phase 2 (cycle 2500): repeat same 8 remote reads -> 100% Proxy HA L2 hits (0 SLLC flits).
        for (std::uint64_t a : d7Addrs) os << "2500," << nDie1 << ",0,0x" << std::hex << a << std::dec << ",256," << seq++ << "\n";
        for (std::uint64_t a : d0Addrs) os << "2500," << nDie8 << ",0,0x" << std::hex << a << std::dec << ",256," << seq++ << "\n";
        // Phase 3 (cycle 5000): remote write to d7Addrs[0] -> write-allocates/dirties in die0 proxy L2 (dataless MakeUnique to die7).
        os << "5000," << nDie1 << ",1,0x" << std::hex << d7Addrs[0] << std::dec << ",256," << seq++ << "\n";
        // Phase 4 (cycle 7500): remote read of d7Addrs[0] -> hits die0 proxy dirty L2 (0 SLLC DAT, 0 HBM reads).
        os << "7500," << nDie1 << ",0,0x" << std::hex << d7Addrs[0] << std::dec << ",256," << seq++ << "\n";
        // Phase 5 (cycle 10000): repeat remote read of d7Addrs[0] -> proxy L2 hit (0 SLLC flits).
        os << "10000," << nDie1 << ",0,0x" << std::hex << d7Addrs[0] << std::dec << ",256," << seq++ << "\n";
    }
    struct Cleanup {
        std::filesystem::path p;
        ~Cleanup() { std::error_code ec; std::filesystem::remove(p); }
    } cleanup{tmpStim};

    const std::string specStr = "stim=" + tmpStim.string() + " stimBypassBiu=on trace=off corecfg=" + core +
                                "/dv200_12top_aicore.cfg cores=0 mem=ha haExclude=0x254,0x255 haProxy=auto "
                                "ha.p_miss_buf_capacity=2 ha.p_datbuf_size=4 hacfg=" +
                                mem + "/dv200_12top_hha.cfg l2cfg=" + mem + "/dv200_12top_l2buffer.cfg hbmcfg=" + mem +
                                "/dv200_12top_hbm.cfg coc=on coccfg=" + mem + "/dv200_12top_coc.cfg intlv=daw dawcfg=" +
                                mem + "/dv200_12top_daw.cfg maxNs=50000";
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(topo, ring::Mechanisms());
    auto res = runCoreWorkload(fab, spec, coresim::TaskTable(), coresim::CoreParams(), "", "proxy_l2_test");

    CHECK(res.drained);
    CHECK_EQ(res.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(res.stats.get("stimInjected"), 19.0);
    CHECK_EQ(res.stats.get("stimResponses"), 19.0);
    // Only the 8 Phase-1 warmup lines fetch from HBM; Remote Home HA L2 does NOT duplicate-fill on ReadShared.
    CHECK_EQ(res.stats.get("haHbmRdReqs"), 8.0);
    // Only the 8 Phase-1 misses transfer data across SLLC (8 x 4 = 32 DAT flits); Phase 3 write-allocates at proxy HA.
    CHECK_EQ(res.stats.get("sllcFlitsIn_DAT"), 32.0);
    // 8 Phase-2 proxy hits + 1 Phase-3 write hit + 1 Phase-4 proxy dirty hit + 1 Phase-5 proxy hit = 11 L2 hits.
    CHECK_EQ(res.stats.get("haTagHit"), 11.0);
}

TEST(ha_proxy_remote_dirty_eviction_writeback_over_sllc) {
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;
    const memsim::Interleaver intlv(memsim::MemParams::load(mem + "/dv200_12top_daw.cfg"), 188);

    std::vector<std::uint64_t> remoteAddrs;
    int targetHa = -1;
    for (std::uint64_t i = 0; i < 65536 && remoteAddrs.size() < 3; ++i) {
        const std::uint64_t a = 0x90c0000000ULL + i * 512ULL;
        const int hid = intlv.daw(a).haId;
        if (hid >= 94 && (targetHa < 0 || hid == targetHa)) {
            targetHa = hid;
            remoteAddrs.push_back(a);
        }
    }
    CHECK_EQ(remoteAddrs.size(), std::size_t(3));

    std::string nDie1;
    const auto &d1 = topo->dies.at(1);
    for (const auto &dev : d1.mr->devices) {
        if (dev.deviceKind == ring::DeviceKind::AIC && !dev.legs.empty()) {
            const auto &ni = dev.legs[0][0];
            nDie1 = "0.1." + std::to_string(ni.ring) + "." + std::to_string(ni.cs);
            break;
        }
    }
    CHECK(!nDie1.empty());

    const std::filesystem::path tmpStim =
        std::filesystem::temp_directory_path() / "moonsim_test_ha_proxy_wb_stim.csv";
    {
        std::ofstream os(tmpStim);
        os << "#cycle,node,type,addr,size,axiid\n";
        os << "0," << nDie1 << ",1,0x" << std::hex << remoteAddrs[0] << std::dec << ",256,1\n";
        os << "2500," << nDie1 << ",1,0x" << std::hex << remoteAddrs[1] << std::dec << ",256,2\n";
        os << "5000," << nDie1 << ",1,0x" << std::hex << remoteAddrs[2] << std::dec << ",256,3\n";
    }
    struct Cleanup {
        std::filesystem::path p;
        ~Cleanup() { std::error_code ec; std::filesystem::remove(p); }
    } cleanup{tmpStim};

    const std::string specStr = "stim=" + tmpStim.string() + " stimBypassBiu=on trace=off corecfg=" + core +
                                "/dv200_12top_aicore.cfg cores=0 mem=ha haExclude=0x254,0x255 haProxy=auto "
                                "ha.p_dirSetCntPerL2=1 ha.p_l2CacheTagWayCnt=2 ha.p_dir_global_set_en=1 hacfg=" +
                                mem + "/dv200_12top_hha.cfg l2cfg=" + mem + "/dv200_12top_l2buffer.cfg hbmcfg=" + mem +
                                "/dv200_12top_hbm.cfg coc=on coccfg=" + mem + "/dv200_12top_coc.cfg intlv=daw dawcfg=" +
                                mem + "/dv200_12top_daw.cfg maxNs=50000";
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(topo, ring::Mechanisms());
    auto res = runCoreWorkload(fab, spec, coresim::TaskTable(), coresim::CoreParams(), "", "proxy_wb_test");

    CHECK(res.drained);
    CHECK_EQ(res.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(res.stats.get("stimInjected"), 3.0);
    CHECK_EQ(res.stats.get("stimResponses"), 3.0);
    CHECK_EQ(res.stats.get("haEvictions"), 1.0);
    CHECK_EQ(res.stats.get("haDirtyWritebacks"), 1.0);
    // Round 29 (P3): the remote home keeps only tag/dir state, so the proxy
    // dirty-victim data goes directly to the HBM write path (one HBM write).
    CHECK_EQ(res.stats.get("haHbmWrReqs"), 1.0);
    // Only the 1 dirty victim WriteBackFull transfers 4 DAT flits across SLLC; the 3 writes transfer 0 SLLC DAT.
    CHECK_EQ(res.stats.get("sllcFlitsIn_DAT"), 4.0);
    // 3 MakeUnique + 1 WriteBackFull = 4 REQ/SNP flits across SLLC.
    CHECK_EQ(res.stats.get("sllcFlitsIn_REQ") + res.stats.get("sllcFlitsIn_SNP"), 4.0);
}

TEST(ha_two_die_proxy_no_hol_deadlock_under_saturation) {
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;
    const memsim::Interleaver intlv(memsim::MemParams::load(mem + "/dv200_12top_daw.cfg"), 188);

    // Pick addresses targeting 1 paired Die-0 HA and 1 paired Die-7 HA so a small
    // bidirectional burst saturates rx_/pq_/datbuf simultaneously on both bottom dies.
    std::vector<std::uint64_t> d0Addrs, d7Addrs;
    int targetHa0 = -1, targetHa7 = -1;
    for (std::uint64_t i = 0; i < 65536 && (d0Addrs.size() < 4 || d7Addrs.size() < 4); ++i) {
        const std::uint64_t a = 0x90c0000000ULL + i * 512ULL;
        const int hid = intlv.daw(a).haId;
        if (hid < 94) {
            if (targetHa0 < 0 || hid == targetHa0) {
                targetHa0 = hid;
                if (d0Addrs.size() < 4) d0Addrs.push_back(a);
            }
        } else {
            if (targetHa7 < 0 || hid == targetHa7) {
                targetHa7 = hid;
                if (d7Addrs.size() < 4) d7Addrs.push_back(a);
            }
        }
    }
    CHECK_EQ(d0Addrs.size(), std::size_t(4));
    CHECK_EQ(d7Addrs.size(), std::size_t(4));

    std::vector<std::string> nDie1to6, nDie8to13;
    for (int d = 1; d <= 13; ++d) {
        if (d == 0 || d == 7 || d >= static_cast<int>(topo->dies.size())) continue;
        for (const auto &dev : topo->dies[static_cast<std::size_t>(d)].mr->devices) {
            if (dev.deviceKind == ring::DeviceKind::AIC && !dev.legs.empty()) {
                const auto &ni = dev.legs[0][0];
                const std::string s = "0." + std::to_string(d) + "." + std::to_string(ni.ring) + "." + std::to_string(ni.cs);
                if (d < 7) nDie1to6.push_back(s);
                else nDie8to13.push_back(s);
            }
        }
    }
    CHECK(!nDie1to6.empty());
    CHECK(!nDie8to13.empty());

    const std::filesystem::path tmpStim =
        std::filesystem::temp_directory_path() / "moonsim_test_ha_2die_hol_stim.csv";
    std::size_t totalStim = 0;
    {
        std::ofstream os(tmpStim);
        os << "#cycle,node,type,addr,size,axiid\n";
        std::uint64_t aid = 1;
        // Local + cross-die bursts arriving simultaneously at both paired HAs.
        for (int step = 0; step < 12; ++step) {
            const int cyc = 100 + step;
            for (int k = 0; k < 16; ++k) {
                const int typ = (step % 3 == 0) ? 0 : 1; // mix reads & writes
                const std::uint32_t sz = typ == 0 ? 128 : 256;
                const std::string &nA = nDie1to6[static_cast<std::size_t>(k) % nDie1to6.size()];
                const std::string &nB = nDie8to13[static_cast<std::size_t>(k) % nDie8to13.size()];
                const std::uint64_t a7 = d7Addrs[static_cast<std::size_t>(k % 4)];
                const std::uint64_t a0 = d0Addrs[static_cast<std::size_t>(k % 4)];
                os << cyc << "," << nA << "," << typ << ",0x" << std::hex << a7 << std::dec << "," << sz << "," << aid++ << "\n";
                os << cyc << "," << nB << "," << typ << ",0x" << std::hex << a0 << std::dec << "," << sz << "," << aid++ << "\n";
                // Concurrent local traffic to the same HAs so Class-0 occupies the shared Bridge::rq.
                os << cyc << "," << nA << "," << typ << ",0x" << std::hex << a0 << std::dec << "," << sz << "," << aid++ << "\n";
                os << cyc << "," << nB << "," << typ << ",0x" << std::hex << a7 << std::dec << "," << sz << "," << aid++ << "\n";
                totalStim += 4;
            }
        }
    }
    struct Cleanup {
        std::filesystem::path p;
        ~Cleanup() { std::error_code ec; std::filesystem::remove(p); }
    } cleanup{tmpStim};

    const std::string specStr =
        "stim=" + tmpStim.string() + " stimBypassBiu=on trace=off corecfg=" + core +
        "/dv200_12top_aicore.cfg cores=0 mem=ha haExclude=0x254,0x255 haProxy=auto "
        "ha.p_rx_req_buffer_depth=4 ha.p_protocol_que_depth=8 ha.p_miss_buf_capacity=8 "
        "ha.p_lock_table_capacity=16 ha.p_datbuf_size=16 hacfg=" +
        mem + "/dv200_12top_hha.cfg l2cfg=" + mem + "/dv200_12top_l2buffer.cfg hbmcfg=" + mem +
        "/dv200_12top_hbm.cfg coc=on coccfg=" + mem + "/dv200_12top_coc.cfg intlv=daw dawcfg=" +
        mem + "/dv200_12top_daw.cfg maxNs=10000";
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(topo, ring::Mechanisms());
    auto res = runCoreWorkload(fab, spec, coresim::TaskTable(), coresim::CoreParams(), "", "ha_2die_hol_test");

    CHECK(res.drained);
    CHECK_EQ(res.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(res.stats.get("stimInjected"), static_cast<double>(totalStim));
    CHECK_EQ(res.stats.get("stimPending"), 0.0);
    CHECK(res.stats.get("haPqFull") > 0.0);
    CHECK(res.stats.get("haRxFull") > 0.0);
    CHECK(res.stats.get("sllcFlitsIn_REQ") + res.stats.get("sllcFlitsIn_SNP") > 0.0);
}

TEST(ha_rbrg_l1swap_no_empty_highway_deadlock) {
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;

    std::vector<std::string> nodes;
    for (int d = 1; d <= 13; ++d) {
        if (d == 0 || d == 7 || d >= static_cast<int>(topo->dies.size())) continue;
        for (const auto &dev : topo->dies[static_cast<std::size_t>(d)].mr->devices) {
            if (dev.deviceKind == ring::DeviceKind::AIC && (dev.portId & 1u) == 0 && !dev.legs.empty()) {
                const auto &ni = dev.legs[0][0];
                nodes.push_back("0." + std::to_string(d) + "." + std::to_string(ni.ring) + "." + std::to_string(ni.cs));
            }
        }
    }
    CHECK_EQ(nodes.size(), std::size_t(120));

    const std::filesystem::path tmpStim =
        std::filesystem::temp_directory_path() / "moonsim_test_rbrg_l1swap_stim.csv";
    std::size_t totalStim = 0;
    {
        std::ofstream os(tmpStim);
        os << "#cycle,node,type,addr,size,axiid\n";
        std::uint64_t aid = 1;
        // 30 bursts of 256B read + 256B write across all 120 cores to trigger RBRG L1Swap without long runtime.
        for (int step = 0; step < 30; ++step) {
            const int cyc = 100 + step * 2;
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                const std::uint64_t aRd = 0x90c0000000ULL + (static_cast<std::uint64_t>(step) * 120 + i) * 256ULL;
                const std::uint64_t aWr = 0x90d0000000ULL + (static_cast<std::uint64_t>(step) * 120 + i) * 256ULL;
                os << cyc << "," << nodes[i] << ",0,0x" << std::hex << aRd << std::dec << ",256," << aid++ << "\n";
                os << (cyc + 1) << "," << nodes[i] << ",1,0x" << std::hex << aWr << std::dec << ",256," << aid++ << "\n";
                totalStim += 2;
            }
        }
    }
    struct Cleanup {
        std::filesystem::path p;
        ~Cleanup() { std::error_code ec; std::filesystem::remove(p); }
    } cleanup{tmpStim};

    const std::string specStr =
        "stim=" + tmpStim.string() + " stimBypassBiu=on trace=off corecfg=" + core +
        "/dv200_12top_aicore.cfg cores=0 mem=ha haExclude=0x254,0x255 haProxy=auto "
        "ha.p_dirSetCntPerL2=16 hbm.close_page_ap=1 hacfg=" +
        mem + "/dv200_12top_hha.cfg l2cfg=" + mem + "/dv200_12top_l2buffer.cfg hbmcfg=" + mem +
        "/dv200_12top_hbm.cfg coc=on coccfg=" + mem + "/dv200_12top_coc.cfg intlv=daw dawcfg=" +
        mem + "/dv200_12top_daw.cfg maxNs=8000";
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(topo, ring::Mechanisms());
    auto res = runCoreWorkload(fab, spec, coresim::TaskTable(), coresim::CoreParams(), "", "ha_rbrg_l1swap_test");

    CHECK(res.drained);
    CHECK_EQ(res.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(res.stats.get("leakedFlits"), 0.0);
    CHECK_EQ(res.stats.get("stimInjected"), static_cast<double>(totalStim));
    CHECK_EQ(res.stats.get("stimPending"), 0.0);
}

TEST(ha_and_coc_rsp_subchannel_balanced) {
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;

    std::vector<std::string> nodes;
    for (int d = 1; d <= 13; ++d) {
        if (d == 0 || d == 7 || d >= static_cast<int>(topo->dies.size())) continue;
        for (const auto &dev : topo->dies[static_cast<std::size_t>(d)].mr->devices) {
            if (dev.deviceKind == ring::DeviceKind::AIC && (dev.portId & 1u) == 0 && !dev.legs.empty()) {
                const auto &ni = dev.legs[0][0];
                nodes.push_back("0." + std::to_string(d) + "." + std::to_string(ni.ring) + "." + std::to_string(ni.cs));
            }
        }
    }
    CHECK_EQ(nodes.size(), std::size_t(120));

    const std::filesystem::path tmpDir = std::filesystem::temp_directory_path() / "moonsim_test_rsp_bal";
    std::filesystem::create_directories(tmpDir);
    const std::filesystem::path tmpStim = tmpDir / "stim.csv";
    std::size_t totalStim = 0;
    {
        std::ofstream os(tmpStim);
        os << "#cycle,node,type,addr,size,axiid\n";
        std::uint64_t aid = 1;
        // 16 read bursts across all 120 cores hitting both local and remote bottom dies -> exercises HA RSP + COC CompAck.
        for (int step = 0; step < 16; ++step) {
            const int cyc = 100 + step * 2;
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                const std::uint64_t addr = 0x90c0000000ULL + (static_cast<std::uint64_t>(step) * 120 + i) * 4608ULL;
                os << cyc << "," << nodes[i] << ",0,0x" << std::hex << addr << std::dec << ",128," << aid++ << "\n";
                totalStim++;
            }
        }
    }
    struct Cleanup {
        std::filesystem::path p;
        ~Cleanup() { std::error_code ec; std::filesystem::remove_all(p); }
    } cleanup{tmpDir};

    const std::string specStr =
        "stim=" + tmpStim.string() + " stimBypassBiu=on detail=1 trace=off corecfg=" + core +
        "/dv200_12top_aicore.cfg cores=0 mem=ha haExclude=0x254,0x255 haProxy=auto "
        "ha.p_dirSetCntPerL2=16 hbm.close_page_ap=1 hacfg=" +
        mem + "/dv200_12top_hha.cfg l2cfg=" + mem + "/dv200_12top_l2buffer.cfg hbmcfg=" + mem +
        "/dv200_12top_hbm.cfg coc=on coccfg=" + mem + "/dv200_12top_coc.cfg intlv=daw dawcfg=" +
        mem + "/dv200_12top_daw.cfg maxNs=8000";
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(topo, ring::Mechanisms());
    auto res = runCoreWorkload(fab, spec, coresim::TaskTable(), coresim::CoreParams(), tmpDir.string(), "rsp_bal_test");

    CHECK(res.drained);
    CHECK_EQ(res.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(res.stats.get("leakedFlits"), 0.0);
    CHECK_EQ(res.stats.get("stimInjected"), static_cast<double>(totalStim));

    const std::filesystem::path linkLoadPath = tmpDir / "linkload_rsp_bal_test.csv";
    std::ifstream lf(linkLoadPath);
    CHECK(lf.is_open());
    std::string line;
    std::getline(lf, line); // header: die,ring,channel,sub,cs,dir,busy,validBusy,validLoad
    double rspSum[2] = {0.0, 0.0};
    while (std::getline(lf, line)) {
        std::stringstream ss(line);
        std::string dieS, ringS, chS, subS, csS, dirS, busyS, vbusyS, vloadS;
        if (!std::getline(ss, dieS, ',')) continue;
        std::getline(ss, ringS, ',');
        std::getline(ss, chS, ',');
        std::getline(ss, subS, ',');
        std::getline(ss, csS, ',');
        std::getline(ss, dirS, ',');
        std::getline(ss, busyS, ',');
        std::getline(ss, vbusyS, ',');
        std::getline(ss, vloadS, ',');
        const int die = std::stoi(dieS);
        if ((die == 0 || die == 7) && chS == "RSP") {
            const int sub = std::stoi(subS);
            if (sub == 0 || sub == 1) rspSum[sub] += std::stod(vloadS);
        }
    }
    const double totalRsp = rspSum[0] + rspSum[1];
    CHECK(totalRsp > 0.0);
    const double sub0Share = rspSum[0] / totalRsp;
    std::cout << "   12top bottom RSP subchannel share: sub0=" << sub0Share << " (sum0=" << rspSum[0]
              << ", sum1=" << rspSum[1] << ")" << std::endl;
    CHECK(sub0Share >= 0.35 && sub0Share <= 0.65);
}

TEST(ha_per_pipeline_buffer_capacities) {
    // Standalone HomeAgent::pipeOf hashes line = addr / 256 via ((line * 0x9E3779B97F4A7C15ULL) >> 32) % 2.
    std::vector<std::uint64_t> p0Addrs, p1Addrs;
    for (std::uint64_t line = 0; line < 256 && (p0Addrs.size() < 4 || p1Addrs.size() < 4); ++line) {
        const std::uint64_t h = (line * 0x9E3779B97F4A7C15ULL) >> 32;
        if ((h % 2) == 0 && p0Addrs.size() < 4) p0Addrs.push_back(line * 256ULL);
        else if ((h % 2) == 1 && p1Addrs.size() < 4) p1Addrs.push_back(line * 256ULL);
    }
    CHECK_EQ(p0Addrs.size(), std::size_t(4));
    CHECK_EQ(p1Addrs.size(), std::size_t(4));

    // p_miss_buf_capacity is per L2 slice, so the per-pipeline credit count this test wants
    // (2) is set directly through p_miss_buf_per_pipe.
    const std::string cfg =
        "dmc_model=stub dmc_latency_ns=120 l2_model=stub l2_latency=5 "
        "p_ha_shared_pools=0 p_pipelineCnt=2 p_miss_buf_per_pipe=2 p_protocol_que_depth=4 "
        "p_merge_buffer_capacity=2 p_datbuf_size=8";

    auto runReads = [&](const std::vector<std::uint64_t> &addrs) {
        Rig r(1, true, cfg);
        const GlobalPortId h = r.mems[0];
        for (std::size_t i = 0; i < addrs.size(); ++i)
            r.reqs[0]->send(endpoints::ReadNoSnp, h, static_cast<std::uint64_t>(i + 1), addrs[i], 256, 0);
        CHECK(r.run(1e6));
        CHECK_EQ(r.received(), addrs.size());
        Tick lastDone = 0;
        for (const auto &t : r.reqs[0]->got) lastDone = std::max(lastDone, t->delivered);
        return std::make_pair(ticksToNs(lastDone), r.total());
    };

    // 2 misses on pipe 0 + 2 misses on pipe 1 run concurrently in 1 DMC wave; 4 misses on pipe 0 serialize into 2 waves.
    const auto dual = runReads({p0Addrs[0], p0Addrs[1], p1Addrs[0], p1Addrs[1]});
    const auto single = runReads(p0Addrs);
    std::cout << "   per-pipe miss_buf=2 (4x120ns DMC misses): dual-pipe=" << dual.first
              << " ns, single-pipe=" << single.first << " ns" << std::endl;
    CHECK(dual.first < 220.0);
    CHECK(single.first > dual.first + 80.0);
    CHECK(dual.second.pqPeak <= 4);

    // Concurrent writes across both pipes also drain cleanly and respect per-pipe merge capacity (2).
    Rig wr(4, true, cfg);
    const GlobalPortId hw = wr.mems[0];
    std::uint64_t tag = 1;
    for (int i = 0; i < 4; ++i) {
        wr.reqs[static_cast<std::size_t>(i)]->send(endpoints::WriteNoSnp, hw, tag++, p0Addrs[static_cast<std::size_t>(i)], 256, 0);
        wr.reqs[static_cast<std::size_t>(i)]->send(endpoints::WriteNoSnp, hw, tag++, p1Addrs[static_cast<std::size_t>(i)], 256, 0);
    }
    CHECK(wr.run(1e6));
    CHECK_EQ(wr.received(), std::size_t(8));
    CHECK(wr.total().mergePeak <= 2);
}

TEST(ha_tx_dat_buffer_backpressure_bounds_queue_and_drains) {
    // ESL hha.conf p_tx_dat_buffer_depth=20: a read response occupies a TX DAT entry until
    // the ring accepts it; when the buffer is full the response (and the L2/DMC behind it)
    // stalls. Before Round 14 the responses were queued in an unbounded port adapter, so the
    // HHA kept pumping HBM reads into a saturated bottom ring.
    auto run = [](const std::string &extra) {
        // A slow DAT limiter guarantees the TX DAT buffer actually fills up.
        Rig r(16, true, "dmc_model=stub p_tx_dat_buffer_depth=1 p_txdat_limit_byte_per_cycle=8 " + extra);
        const GlobalPortId h = r.mems[0];
        std::uint64_t tag = 0;
        for (auto *q : r.reqs)
            for (int i = 0; i < 32; i++, tag++) q->send(endpoints::ReadNoSnp, h, tag, tag * 256, 256, 0);
        CHECK(r.run(1e6));
        CHECK_EQ(r.received(), r.reqs.size() * 32);
        Tick last = 0;
        for (auto *q : r.reqs)
            for (auto &t : q->got) last = std::max(last, t->delivered);
        return std::make_pair(ticksToNs(last), r.total());
    };
    const auto capped = run("");
    // 0 = unlimited: the legacy behaviour, kept for A/B comparison.
    const auto open = run("p_tx_dat_buffer_depth=0");
    std::cout << "   TX DAT buffer: depth=1 " << capped.first << " ns (txDatFull=" << capped.second.txDatFull
              << "), unlimited " << open.first << " ns (txDatFull=" << open.second.txDatFull << ")" << std::endl;
    CHECK(capped.second.txDatFull > 0);
    CHECK_EQ(open.second.txDatFull, 0);
    // The cap only bounds the TX queue; it must not lose or serialise the traffic away.
    CHECK(capped.first <= open.first * 1.5 + 20.0);
    CHECK_EQ(capped.second.readsIn, open.second.readsIn);
    // Every response still leaves the HA: no response is stranded behind a full buffer.
    CHECK_EQ(capped.second.chiTx[0] + capped.second.chiTx[1] + capped.second.chiTx[2] + capped.second.chiTx[3],
             open.second.chiTx[0] + open.second.chiTx[1] + open.second.chiTx[2] + open.second.chiTx[3]);
}

TEST(ha_miss_buf_per_pipe_derivation) {
    // Round 28 (Q4): per-pipeline pools use the full configured depth instead of
    // splitting the HHA capacity across pipelines. Per-pipeline overrides remain
    // available for A/B.
    const HaConfig f = HaConfig::from(MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_hha.cfg"));
    CHECK_EQ(f.missBufCapacity, 88);
    CHECK_EQ(f.l2Count, 3);
    CHECK_EQ(f.missBufPerPipeCount(), 88);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_miss_buf_capacity=16 p_l2_cnt_per_hha=2")).missBufPerPipeCount(), 16);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_miss_buf_per_pipe=64")).missBufPerPipeCount(), 64);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_miss_buf_capacity=0")).missBufPerPipeCount(), 0);
    CHECK_EQ(f.lockTable, 192);
    CHECK_EQ(f.lockTablePerPipeCount(), 192);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_lock_table_capacity=16 p_l2_cnt_per_hha=2")).lockTablePerPipeCount(), 16);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_lock_table_per_pipe=64")).lockTablePerPipeCount(), 64);
    CHECK_EQ(f.protocolQueue, 88);
    CHECK_EQ(f.protocolQueuePerPipeCount(), 88);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_pipelineCnt=1 p_protocol_que_depth=8")).protocolQueuePerPipeCount(), 8);
    CHECK_EQ(HaConfig{}.txDatBufDepth, 0);
}

TEST(ha_shared_pool_derivation) {
    // Round 28 (Q4): protocol queue, data buffer and lock table are per-pipeline
    // with full configured depth; sharedPools=1 restores the legacy shared pool.
    const HaConfig f = HaConfig::from(MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_hha.cfg"));
    CHECK(!f.sharedPools);
    CHECK_EQ(f.protocolQueuePoolCount(), 88);
    CHECK_EQ(f.lockTablePoolCount(), 192);
    CHECK_EQ(f.missBufPoolCount(), 88);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_ha_shared_pools=1 p_ha_lock_capacity=192")).lockTablePoolCount(), 192);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_ha_shared_pools=1 p_ha_lock_capacity=0")).lockTablePoolCount(), 192);
    CHECK_EQ(HaConfig::from(MemParams::parse("p_ha_shared_pools=1 p_ha_lock_capacity=256")).lockTablePoolCount(), 256);
    const HaConfig split = HaConfig::from(MemParams::parse(
        "p_ha_shared_pools=0 p_protocol_que_depth=88 p_lock_table_capacity=192 p_miss_buf_capacity=88"));
    CHECK(!split.sharedPools);
    CHECK_EQ(split.protocolQueuePoolCount(), 88);
    CHECK_EQ(split.lockTablePoolCount(), 192);
    CHECK_EQ(split.missBufPoolCount(), 88);
    const HaConfig per = HaConfig::from(MemParams::parse("p_lock_table_per_pipe=64 p_miss_buf_per_pipe=5"));
    CHECK(!per.lockPoolsShared());
    CHECK_EQ(per.lockTablePoolCount(), 64);
    CHECK(!per.missPoolsShared());
    CHECK_EQ(per.missBufPoolCount(), 5);
}

TEST(ha_shared_pool_capacities_across_pipes) {
    // Find one line hashing to each of the two standalone HomeAgent pipelines.
    std::vector<std::uint64_t> p0Addrs, p1Addrs;
    for (std::uint64_t line = 0; line < 256 && (p0Addrs.size() < 2 || p1Addrs.size() < 2); ++line) {
        const std::uint64_t h = (line * 0x9E3779B97F4A7C15ULL) >> 32;
        if ((h % 2) == 0 && p0Addrs.size() < 2) p0Addrs.push_back(line * 256ULL);
        else if ((h % 2) == 1 && p1Addrs.size() < 2) p1Addrs.push_back(line * 256ULL);
    }
    CHECK_EQ(p0Addrs.size(), std::size_t(2));
    CHECK_EQ(p1Addrs.size(), std::size_t(2));
    const std::string base = "dmc_model=stub dmc_latency_ns=120 l2_model=stub l2_latency=5 p_pipelineCnt=2 ";

    auto runReads = [&](const std::string &cfg, const std::vector<std::uint64_t> &addrs) {
        Rig r(1, true, cfg);
        const GlobalPortId h = r.mems[0];
        for (std::size_t i = 0; i < addrs.size(); ++i)
            r.reqs[0]->send(endpoints::ReadNoSnp, h, static_cast<std::uint64_t>(i + 1), addrs[i], 256, 0);
        CHECK(r.run(1e6));
        CHECK_EQ(r.received(), addrs.size());
        Tick lastDone = 0;
        for (const auto &t : r.reqs[0]->got) lastDone = std::max(lastDone, t->delivered);
        return std::make_pair(ticksToNs(lastDone), r.total());
    };

    // Total miss credits = 2 shared by both pipes: 4 mixes take 2 waves, while split 2/pipe
    // (p_miss_buf_capacity=4 / 2) runs all 4 concurrently in 1 wave.
    const auto sharedMiss = runReads(base + "p_ha_shared_pools=1 p_miss_buf_capacity=2", {p0Addrs[0], p0Addrs[1], p1Addrs[0], p1Addrs[1]});
    const auto splitMiss =
        runReads(base + "p_ha_shared_pools=0 p_miss_buf_capacity=4", {p0Addrs[0], p0Addrs[1], p1Addrs[0], p1Addrs[1]});
    std::cout << "   shared miss=2: " << sharedMiss.first << " ns, split 2/pipe: " << splitMiss.first << " ns" << std::endl;
    CHECK(sharedMiss.first > splitMiss.first + 80.0);

    // Total lock entries = 1 shared by both pipes: two lines on different pipes serialise.
    // p_ha_lock_capacity=0 falls back to p_lock_table_capacity for this A/B knob.
    const auto sharedLock = runReads(base + "p_ha_shared_pools=1 p_lock_table_capacity=1 p_ha_lock_capacity=0", {p0Addrs[0], p1Addrs[0]});
    const auto splitLock = runReads(base + "p_ha_shared_pools=0 p_lock_table_capacity=2", {p0Addrs[0], p1Addrs[0]});
    std::cout << "   shared lock=1: " << sharedLock.first << " ns, split 1/pipe: " << splitLock.first << " ns" << std::endl;
    CHECK(sharedLock.first > splitLock.first + 80.0);

    // Total merge entries = 1 shared by both pipes: both writes complete with shared peak 1.
    auto runWrites = [&](const std::string &cfg) {
        Rig r(1, true, cfg);
        const GlobalPortId h = r.mems[0];
        r.reqs[0]->send(endpoints::WriteNoSnp, h, 1, p0Addrs[0], 256, 0);
        r.reqs[0]->send(endpoints::WriteNoSnp, h, 2, p1Addrs[0], 256, 0);
        CHECK(r.run(1e6));
        CHECK_EQ(r.received(), std::size_t(2));
        return r.total();
    };
    const HaCounters sharedMerge = runWrites(base + "p_ha_shared_pools=1 p_merge_buffer_capacity=1");
    const HaCounters splitMerge = runWrites(base + "p_ha_shared_pools=0 p_merge_buffer_capacity=2");
    CHECK_EQ(sharedMerge.writesIn, 2);
    CHECK_EQ(sharedMerge.mergePeak, 1);
    CHECK(sharedMerge.mergeFull > 0);
    CHECK_EQ(splitMerge.writesIn, 2);
    CHECK(splitMerge.mergePeak <= 2);
}

TEST(ha_data_buffer_absorbs_responses_before_tx) {
    // The data buffer (p_datbuf_size) is the only buffer that may stall the pipeline: a read
    // whose data has come back releases its miss-buffer credit, lock and pipeline slot even
    // while its CompData waits for a TX DAT entry.
    Rig r(8, true, "dmc_model=stub p_miss_buf_per_pipe=1 p_datbuf_size=32 p_tx_dat_buffer_depth=1 "
                   "p_txdat_limit_byte_per_cycle=8");
    const GlobalPortId h = r.mems[0];
    std::uint64_t tag = 0;
    for (auto *q : r.reqs)
        for (int i = 0; i < 8; i++, tag++) q->send(endpoints::ReadNoSnp, h, tag, tag * 256, 256, 0);
    CHECK(r.run(1e6));
    CHECK_EQ(r.received(), r.reqs.size() * 8);
    const HaCounters c = r.total();
    std::cout << "   data buffer: datBufFull=" << c.datBufFull << " txDatFull=" << c.txDatFull << std::endl;
    CHECK_EQ(c.datBufFull, 0); // a 32-deep data buffer absorbs a one-credit pipeline
    CHECK(c.txDatFull > 0);    // the TX DAT bound is what throttled the ring side
}

TEST(ha_d2d_respsepdata_skips_compack_by_default) {
    // The remote HA drops the CompAck a proxy HA sends back on RespSepData, so by
    // default it must not be emitted: each one is a 70-bit SLLC RSP flit that
    // displaces a 760-bit DAT flit and costs ~35% of a PG SLLC's DAT bandwidth.
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;

    std::vector<std::string> nodes;
    for (int d = 1; d <= 13; ++d) {
        if (d == 0 || d == 7 || d >= static_cast<int>(topo->dies.size())) continue;
        for (const auto &dev : topo->dies[static_cast<std::size_t>(d)].mr->devices) {
            if (dev.deviceKind == ring::DeviceKind::AIC && (dev.portId & 1u) == 0 && !dev.legs.empty()) {
                const auto &ni = dev.legs[0][0];
                nodes.push_back("0." + std::to_string(d) + "." + std::to_string(ni.ring) + "." + std::to_string(ni.cs));
            }
        }
    }
    CHECK_EQ(nodes.size(), std::size_t(120));

    const std::filesystem::path tmpDir = std::filesystem::temp_directory_path() / "moonsim_test_ha_compack";
    std::filesystem::create_directories(tmpDir);
    const std::filesystem::path tmpStim = tmpDir / "stim.csv";
    std::size_t totalStim = 0;
    {
        std::ofstream os(tmpStim);
        os << "#cycle,node,type,addr,size,axiid\n";
        std::uint64_t aid = 1;
        // 6 read bursts over all 120 cores: every one is a remote read, i.e. a proxy HA
        // on a bottom die forwarding to the other bottom die and getting RespSepData back.
        for (int step = 0; step < 6; ++step) {
            const int cyc = 100 + step * 2;
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                const std::uint64_t addr = 0x90c0000000ULL + (static_cast<std::uint64_t>(step) * 120 + i) * 4608ULL;
                os << cyc << "," << nodes[i] << ",0,0x" << std::hex << addr << std::dec << ",128," << aid++ << "\n";
                totalStim++;
            }
        }
    }
    struct Cleanup {
        std::filesystem::path p;
        ~Cleanup() { std::error_code ec; std::filesystem::remove_all(p); }
    } cleanup{tmpDir};

    auto run = [&](const std::string &extra) {
        const std::string specStr =
            "stim=" + tmpStim.string() + " stimBypassBiu=on detail=1 trace=off corecfg=" + core +
            "/dv200_12top_aicore.cfg cores=0 mem=ha haExclude=0x254,0x255 haProxy=auto "
            "ha.p_dirSetCntPerL2=16 hbm.close_page_ap=1 hacfg=" + mem + "/dv200_12top_hha.cfg l2cfg=" + mem +
            "/dv200_12top_l2buffer.cfg hbmcfg=" + mem + "/dv200_12top_hbm.cfg coc=on coccfg=" + mem +
            "/dv200_12top_coc.cfg intlv=daw dawcfg=" + mem + "/dv200_12top_daw.cfg maxNs=8000 " + extra;
        auto spec = CoreWorkloadSpec::parse(specStr);
        ring::MultiRingFabric fab(topo, ring::Mechanisms());
        auto res = runCoreWorkload(fab, spec, coresim::TaskTable(), coresim::CoreParams(), tmpDir.string(),
                                   "ha_compack_test");
        CHECK(res.drained);
        CHECK_EQ(res.stats.get("inFlightAtEnd"), 0.0);
        CHECK_EQ(res.stats.get("leakedFlits"), 0.0);
        CHECK_EQ(res.stats.get("stimInjected"), static_cast<double>(totalStim));
        return res.stats.get("sllcFlitsIn_RSP");
    };
    const double dflt = run("");
    const double legacy = run("ha.p_d2d_resp_comp_ack=1");
    std::cout << "   SLLC RSP flits: default=" << dflt << ", p_d2d_resp_comp_ack=1=" << legacy << std::endl;
    CHECK(dflt > 0.0);
    // One CompAck per RespSepData: the legacy switch doubles the SLLC RSP flits.
    CHECK_EQ(legacy, dflt * 2.0);
}
