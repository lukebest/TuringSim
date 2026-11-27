// Tests of the TLM AI core model (core-simulator) on the DV200 multi-ring
// fabric: core behaviour, the closed loop through the NoC, and CoreProtocol.
#include "CoreProtocol.h"
#include "DijkstraRouting.h"
#include "GraphFabric.h"
#include "Mesh.h"
#include "MinimumAverageArbiter.h"
#include "coresim/AiCore.h"
#include "coresim/CoreConfig.h"
#include "coresim/Pipeline.h"
#include "coresim/api/Dispatcher.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "test_main.h"
#include "test_paths.h"
#include <set>
#include <sstream>
#include <tuple>

using namespace fabric;
using coresim::AiCore;
using coresim::CoreParams;
using coresim::MemOp;
using coresim::TaskTable;

namespace {

std::shared_ptr<const ring::MultiDieTopology> dv200() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    return t;
}

// Fixed-latency TLM memory that checks the CHI handshakes, counts opcodes
// and can stamp a cbusy level on every response.
struct TestMemory : TlmEndpoint {
    TestMemory(std::string n, double latNs, std::uint8_t cbusy) : TlmEndpoint(std::move(n)), lat(latNs), cb(cbusy) {}
    double lat;
    std::uint8_t cb;
    std::map<std::uint16_t, std::int64_t> opcodes;
    std::set<std::tuple<int, std::uint32_t, std::uint64_t>> dbid; // (src die, src port, tag)
    std::int64_t protocolErrors = 0;

    TxnPtr reply(const Transaction &in, endpoints::Opcode op, Channel ch, std::uint32_t size) {
        auto r = endpoints::makeTxn(ch, op, in.dst, in.src, in.tag, size);
        r->cbusy = cb;
        if (ch == Channel::DAT)
            r->subChannel = static_cast<std::uint8_t>(
                in.tag % static_cast<std::uint64_t>(ports_[0]->info().subChannels[idx(Channel::DAT)]));
        return r;
    }
    void onReceive(TxnPtr t, Tick now) override {
        opcodes[t->opcode]++;
        const Tick at = now + nsToTicks(lat);
        auto info = std::static_pointer_cast<endpoints::ReqInfo>(t->payload);
        const auto key = std::make_tuple(t->src.die, t->src.port, t->tag);
        switch (t->opcode) {
        case endpoints::ReadNoSnp: submit(reply(*t, endpoints::CompData, Channel::DAT, info->size), at); break;
        case endpoints::WriteNoSnp:
        case endpoints::AtomicStore:
        case endpoints::AtomicLoad:
            dbid.insert(key);
            submit(reply(*t, endpoints::DBIDResp, Channel::RSP, 0), now);
            break;
        case endpoints::NCBWrData:
            if (!dbid.erase(key)) protocolErrors++;
            if (info && info->kind == endpoints::ReqKind::AtomicLoad)
                submit(reply(*t, endpoints::CompData, Channel::DAT, info->size), at);
            else
                submit(reply(*t, endpoints::Comp, Channel::RSP, 0), at);
            break;
        default: protocolErrors++;
        }
    }
    bool busy() const override { return pendingSends() > 0; }
};

// N cores on the first N AIC port pairs of the DV200 chip, TestMemory on
// every HA, round-robin dispatcher.
struct Rig {
    ring::MultiRingFabric fab;
    SimKernel k;
    endpoints::NodeSet nodes;
    TaskTable table;
    std::unique_ptr<coresim::AddressMap> amap;
    std::vector<AiCore *> cores;
    std::vector<TestMemory *> mems;
    std::unique_ptr<coresim::RoundRobinDispatcher> disp;

    Rig(const std::string &workload, const std::string &params, int nCores, double memNs, std::uint8_t cbusy = 0)
        : fab(dv200(), ring::Mechanisms::none()), nodes(fab), table(TaskTable::parse(workload)) {
        fab.elaborate(k);
        std::map<std::pair<int, std::uint32_t>, std::vector<NocPort *>> groups;
        for (auto *p : fab.portsWithRole(Role::Requester)) groups[{p->info().id.die, p->info().id.port >> 1}].push_back(p);
        std::vector<GlobalPortId> ids;
        for (auto *m : fab.portsWithRole(Role::Memory)) ids.push_back(m->info().id);
        std::sort(ids.begin(), ids.end());
        const CoreParams p = CoreParams::parse(params);
        amap = std::make_unique<coresim::AddressMap>(ids, static_cast<std::uint64_t>(p.num("interleave", 512)));
        auto g = groups.begin();
        for (int i = 0; i < nCores; i++, ++g) {
            coresim::ICoreNode *cn = nullptr;
            auto &e = nodes.adopt(coresim::createCoreNode(p, static_cast<std::uint32_t>(i), *amap, &cn));
            nodes.bind(e, *g->second[0]);
            nodes.bind(e, *g->second[1]);
            cores.push_back(dynamic_cast<AiCore *>(&e));
            CHECK(cores.back());
        }
        for (auto *m : fab.portsWithRole(Role::Memory)) {
            auto &tm = nodes.add<TestMemory>("mem_" + m->info().name, memNs, cbusy);
            nodes.bind(tm, *m);
            mems.push_back(&tm);
        }
        nodes.finalize(k);
        disp = std::make_unique<coresim::RoundRobinDispatcher>(table,
                                                               std::vector<coresim::ICoreNode *>(cores.begin(), cores.end()));
    }
    bool run(double maxNs = 2e6) {
        disp->start();
        int steps = 0;
        k.runUntil([&] { return ++steps % 64 == 0 && disp->done() && !nodes.busy() && fab.quiescent(); }, nsToTicks(maxNs));
        return disp->done() && !nodes.busy() && fab.quiescent();
    }
    coresim::CoreCounters total() const {
        coresim::CoreCounters c;
        for (auto *a : cores) c.merge(a->counters());
        return c;
    }
    std::int64_t opcode(std::uint16_t op) const {
        std::int64_t n = 0;
        for (auto *m : mems) n += m->opcodes.count(op) ? m->opcodes.at(op) : 0;
        return n;
    }
    std::int64_t protocolErrors() const {
        std::int64_t n = 0;
        for (auto *m : mems) n += m->protocolErrors + static_cast<std::int64_t>(m->dbid.size());
        return n;
    }
    // Every recorded timestamp of every core, for exact comparisons.
    std::string timeline() const {
        std::ostringstream os;
        for (auto *a : cores)
            for (const auto &b : a->trace()) {
                os << b.dispatch.taskId << '.' << b.dispatch.blockId << ' ' << b.start << ' ' << b.end << ':';
                for (const auto &s : b.ksteps) os << ' ' << s.loadsDone << ',' << s.cubeStart << ',' << s.cubeEnd;
                for (const auto &t : b.tiles) os << ' ' << t.lastCubeEnd << ',' << t.firstStore << ',' << t.lastWriteDone;
                os << '\n';
            }
        os << k.now();
        return os.str();
    }
};

const char *kOneTile = "task M=128 N=128 K=64 tm=128 tn=128 tk=64 a=0 b=0x100000 c=0x200000";
const char *kFourByFour = "task M=256 N=256 K=256 tm=128 tn=128 tk=64 a=0 b=0x100000 c=0x200000";

std::string stats(const Stats &s) {
    std::ostringstream os;
    s.write(os);
    return os.str();
}

} // namespace

// ---------------------------------------------------------------- parsing

TEST(core_task_table_parse) {
    auto t = TaskTable::parse("# comment\n"
                              "task M=200 N=136 K=100 tm=128 tn=64 tk=48 a=0x10 b=4096 c=0x2000 dtype=bf16 "
                              "out=atomic_f32 vec=1 block_dim=3\n\n"
                              "task id=7 M=16 N=16 K=16 a=0 b=0 c=0\n");
    CHECK_EQ(t.tasks.size(), std::size_t(2));
    const auto &a = t.tasks[0];
    CHECK_EQ(a.id, 0u);
    CHECK_EQ(a.a, 0x10ull);
    CHECK_EQ(a.b, 4096ull);
    CHECK_EQ(a.lda, 100ull);
    CHECK_EQ(a.ldb, 136ull);
    CHECK(a.dtype == coresim::DType::Bf16);
    CHECK(a.out == coresim::OutMode::AtomicF32);
    CHECK(a.vecEpilogue);
    CHECK_EQ(a.outBytes(), 4u);
    CHECK_EQ(a.mTiles() * a.nTiles(), 2ull * 3);
    // each A row-panel is read once per n tile, each B column-panel once per m tile
    CHECK_EQ(a.readBytes(), (3ull * 200 * 100 + 2ull * 100 * 136) * 2);
    CHECK_EQ(a.writeBytes(), 200ull * 136 * 4);
    CHECK_EQ(t.tasks[1].id, 7u);
    CHECK_EQ(t.totalBlocks(), 4ull);
}

TEST(core_task_table_parse_errors) {
    const std::string ok = "M=16 N=16 K=16 a=0 b=0 c=0";
    CHECK_THROWS(TaskTable::parse(""));
    CHECK_THROWS(TaskTable::parse("job " + ok));
    CHECK_THROWS(TaskTable::parse("task N=16 K=16 a=0 b=0 c=0"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " foo=1"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " dtype=fp8"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " out=read"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " block_dim=0"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " tm=0"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " lda=8"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " vec=2"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " M=32"));
    CHECK_THROWS(TaskTable::parse("task M=-1 N=16 K=16 a=0 b=0 c=0"));
    CHECK_THROWS(TaskTable::parse("task M=1x N=16 K=16 a=0 b=0 c=0"));
    CHECK_THROWS(TaskTable::parse("task " + ok + " noequals"));
    CHECK_THROWS(TaskTable::parse("task id=1 " + ok + "\ntask id=1 " + ok));
    CHECK_THROWS(TaskTable::load("/nonexistent/workload.cfg"));
}

TEST(core_params_parse_errors) {
    auto p = CoreParams::parse("core_ghz=1.5 l1_buffers=1 # comment\nrd_burst=256,512\n");
    auto c = coresim::CoreConfig::from(p);
    CHECK_EQ(c.l1Buffers, 1);
    CHECK_EQ(c.rdBursts.front(), 512u); // sorted descending
    CHECK_THROWS(CoreParams::parse("core_ghz"));
    CHECK_THROWS(CoreParams::parse("=1"));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("no_such_key=1")));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("l1_buffers=0")));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("l1_buffers=1.5")));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("core_ghz=abc")));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("rd_burst=512,96")));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("cbusy_rd_ostd_waterline=1,2,3")));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("cbusy_en=2")));
    CHECK_THROWS(coresim::CoreConfig::from(CoreParams::parse("read_ostd_64b=4")));
    CHECK_THROWS(CoreParams::load("/nonexistent/core.cfg"));
    // the shipped parameter file is valid
    coresim::CoreConfig::from(CoreParams::load(std::string(CORESIM_DATA_DIR) + "/dv200_aicore.cfg"));
}

TEST(core_address_map) {
    coresim::AddressMap m({GlobalPortId{0, 0x200}, GlobalPortId{0, 0x201}, GlobalPortId{0, 0x202}}, 512);
    CHECK(m.target(0) == (GlobalPortId{0, 0x200}));
    CHECK(m.target(511) == (GlobalPortId{0, 0x200}));
    CHECK(m.target(512) == (GlobalPortId{0, 0x201}));
    CHECK(m.target(3 * 512) == (GlobalPortId{0, 0x200}));
    CHECK_THROWS(coresim::AddressMap({}, 512));
    CHECK_THROWS(coresim::AddressMap({GlobalPortId{0, 1}}, 0));
}

// ---------------------------------------------------------------- core

TEST(core_burst_split_and_partial) {
    const std::vector<std::uint32_t> b = {512, 256, 128, 64};
    auto split = [&](std::uint64_t addr, std::uint64_t len) {
        std::vector<MemOp> out;
        coresim::splitBursts(addr, len, b, MemOp::Kind::Read, 0, out);
        return out;
    };
    auto r = split(0, 1536); // > 512 is never partial: split into full bursts
    CHECK_EQ(r.size(), std::size_t(3));
    for (auto &o : r) CHECK(o.size == 512 && !o.partial);
    r = split(0x100, 768); // aligned 256, then aligned 512
    CHECK_EQ(r.size(), std::size_t(2));
    CHECK(r[0].addr == 0x100 && r[0].size == 256 && !r[0].partial);
    CHECK(r[1].addr == 0x200 && r[1].size == 512 && !r[1].partial);
    r = split(0x20, 100); // unaligned head and short tail are partial
    CHECK_EQ(r.size(), std::size_t(3));
    CHECK(r[0].size == 32 && r[0].partial);
    CHECK(r[1].addr == 0x40 && r[1].size == 64 && !r[1].partial);
    CHECK(r[2].size == 4 && r[2].partial);
    r = split(0x80, 384); // 128 @0x80, 256 @0x100
    CHECK_EQ(r.size(), std::size_t(2));
    CHECK(r[0].size == 128 && r[1].size == 256 && !r[0].partial && !r[1].partial);
    std::uint64_t sum = 0;
    for (auto &o : split(0x13, 5000)) sum += o.size;
    CHECK_EQ(sum, 5000ull);
    // contiguous rows merge, strided rows do not
    std::vector<MemOp> rows;
    coresim::splitRows(0, 4, 128, 128, b, MemOp::Kind::Read, 0, rows);
    CHECK_EQ(rows.size(), std::size_t(1));
    rows.clear();
    coresim::splitRows(0, 4, 128, 256, b, MemOp::Kind::Read, 0, rows);
    CHECK_EQ(rows.size(), std::size_t(4));
}

TEST(core_cube_time_is_analytic) {
    // 128x128x64 tile: m_frac 8 x k_frac 4 x n_frac 8 x cycle_ratio 1 = 256.
    // Compute time must not depend on the memory latency; the block must.
    double blockNs[2];
    int i = 0;
    for (double memNs : {20.0, 400.0}) {
        Rig rig(kOneTile, "", 1, memNs);
        CHECK(rig.run());
        const auto &c = rig.cores[0]->counters();
        CHECK_EQ(c.cubeBusyCycles, std::int64_t(256));
        const auto &ks = rig.cores[0]->trace().at(0).ksteps.at(0);
        CHECK_EQ(ks.cubeEnd - ks.cubeStart, 256 * rig.cores[0]->period());
        CHECK_EQ(ks.cubeStart % rig.cores[0]->period(), Tick(0)); // starts on a core edge
        blockNs[i++] = ticksToNs(rig.cores[0]->trace().at(0).end - rig.cores[0]->trace().at(0).start);
    }
    CHECK(blockNs[1] > blockNs[0] + 1.5 * 380); // read and write round trips both slower
    // cycle_ratio scales the cube time
    Rig rig(kOneTile, "cycle_ratio=2", 1, 20);
    CHECK(rig.run());
    CHECK_EQ(rig.cores[0]->counters().cubeBusyCycles, std::int64_t(512));
}

TEST(core_dependency_order) {
    Rig rig(kFourByFour, "", 1, 60);
    CHECK(rig.run());
    const auto &b = rig.cores[0]->trace().at(0);
    CHECK_EQ(b.ksteps.size(), std::size_t(16));
    CHECK_EQ(b.tiles.size(), std::size_t(4));
    for (std::size_t k = 0; k < b.ksteps.size(); k++) {
        const auto &s = b.ksteps[k];
        CHECK(s.loadsDone >= 0);
        CHECK(s.cubeStart > s.loadsDone); // MTE1 in between
        CHECK(s.cubeEnd > s.cubeStart);
        if (k) CHECK(s.cubeStart >= b.ksteps[k - 1].cubeEnd); // one cube
    }
    for (const auto &t : b.tiles) {
        CHECK(t.firstStore > t.lastCubeEnd); // MTE3 after the last k
        CHECK(t.lastWriteDone > t.firstStore);
        CHECK(b.end >= t.lastWriteDone);
    }
    // writes of a tile never start before its own last k-step: tile i ends at k-step 4i+3
    for (std::size_t t = 0; t < 4; t++) CHECK_EQ(b.tiles[t].lastCubeEnd, b.ksteps[4 * t + 3].cubeEnd);
}

TEST(core_double_buffer_overlaps) {
    auto blockNs = [](const char *params) {
        Rig rig("task M=128 N=128 K=256 tm=128 tn=128 tk=64 a=0 b=0x100000 c=0x200000", params, 1, 100);
        CHECK(rig.run());
        const auto &b = rig.cores[0]->trace().at(0);
        return ticksToNs(b.end - b.start);
    };
    const double single = blockNs("l1_buffers=1 l0ab_buffers=1 l0c_buffers=1");
    const double dbl = blockNs("l1_buffers=2");
    std::cout << "   4 k-steps: single buffer " << single << " ns, double buffer " << dbl << " ns" << std::endl;
    CHECK(dbl < single);
}

TEST(core_outstanding_limits) {
    // 32 reads and 16 writes of 512B (= 8 x 64B units each)
    const char *wl = "task M=64 N=64 K=64 tm=64 tn=64 tk=64 a=0 b=0x100000 c=0x200000";
    Rig rig(wl, "read_ostd_64b=16 stb_depth=2", 1, 40);
    CHECK(rig.run());
    const auto &c = rig.cores[0]->counters();
    CHECK_EQ(c.maxReadOstd64B, std::int64_t(16));
    CHECK_EQ(c.maxStoreBuffer, std::int64_t(2));
    CHECK_EQ(c.readsIssued, c.readsCompleted);
    Rig rob(wl, "rob_depth=1", 1, 40);
    CHECK(rob.run());
    CHECK_EQ(rob.cores[0]->counters().maxReadOstd64B, std::int64_t(8));
    // the limits really bound: unlimited runs keep more in flight and finish sooner
    Rig free(wl, "", 1, 40);
    CHECK(free.run());
    CHECK(free.cores[0]->counters().maxReadOstd64B > 16);
    CHECK(free.cores[0]->counters().maxStoreBuffer > 2);
    CHECK(free.k.now() < rig.k.now());
}

TEST(core_byte_conservation_and_handshake) {
    // ragged edges (partial tiles, unaligned rows) on 3 cores
    Rig rig("task M=200 N=136 K=100 tm=128 tn=64 tk=48 a=0x40 b=0x100020 c=0x200000 block_dim=3", "", 3, 50);
    CHECK(rig.run());
    auto c = rig.total();
    CHECK_EQ(static_cast<std::uint64_t>(c.bytesRead), rig.table.readBytes());
    CHECK_EQ(static_cast<std::uint64_t>(c.bytesWritten), rig.table.writeBytes());
    CHECK_EQ(c.readsIssued, c.readsCompleted);
    CHECK_EQ(c.writesIssued, c.writesCompleted);
    CHECK(c.partialRequests > 0);
    CHECK_EQ(c.blocksCompleted, std::int64_t(3));
    CHECK_EQ(rig.opcode(endpoints::ReadNoSnp), c.readsIssued);
    CHECK_EQ(rig.opcode(endpoints::WriteNoSnp), c.writesIssued);
    CHECK_EQ(rig.opcode(endpoints::NCBWrData), c.writesIssued);
    CHECK_EQ(rig.protocolErrors(), std::int64_t(0)); // no write data before its DBIDResp
    CHECK(c.requestsPort0 > 0 && c.requestsPort1 > 0); // both CA ports carry REQ
    CHECK_EQ(rig.fab.inFlight(), std::int64_t(0));
}

TEST(core_atomics) {
    {
        Rig rig("task M=128 N=128 K=128 tk=64 a=0 b=0x100000 c=0x200000 out=atomic_load", "", 1, 40);
        CHECK(rig.run());
        auto c = rig.cores[0]->counters();
        CHECK(c.atomicsIssued > 0);
        CHECK_EQ(c.atomicsIssued, c.atomicsCompleted);
        CHECK_EQ(c.writesIssued, std::int64_t(0));
        // atomic loads are never sent or counted as reads
        CHECK_EQ(rig.opcode(endpoints::AtomicLoad), c.atomicsIssued);
        CHECK_EQ(rig.opcode(endpoints::ReadNoSnp), c.readsIssued);
        CHECK_EQ(static_cast<std::uint64_t>(c.bytesRead), rig.table.readBytes());
        CHECK_EQ(rig.protocolErrors(), std::int64_t(0));
    }
    {
        Rig rig("task M=128 N=128 K=64 a=0 b=0x100000 c=0x200000 out=atomic_f32 vec=1", "", 1, 40);
        CHECK(rig.run());
        auto c = rig.cores[0]->counters();
        CHECK_EQ(rig.opcode(endpoints::AtomicStore), c.atomicsIssued);
        CHECK_EQ(static_cast<std::uint64_t>(c.bytesWritten), 128ull * 128 * 4);
        CHECK(c.vecBusyCycles > 0);
    }
}

// ---------------------------------------------------------------- dispatcher

TEST(core_dispatcher_round_robin) {
    const char *wl = "task M=128 N=896 K=64 tm=128 tn=128 tk=64 a=0 b=0x100000 c=0x200000 block_dim=7";
    auto once = [&] {
        Rig rig(wl, "task_ostd_num=1", 3, 50);
        CHECK(!rig.disp->done());
        CHECK(rig.run());
        CHECK(rig.disp->done());
        CHECK_EQ(rig.disp->dispatched(), std::uint64_t(7));
        std::set<std::uint32_t> seen;
        std::ostringstream order;
        for (const auto &e : rig.disp->ends()) {
            CHECK(seen.insert(e.blockId).second); // every block exactly once
            order << e.blockId << '@' << e.coreId << ' ';
        }
        CHECK_EQ(seen.size(), std::size_t(7));
        // the first round goes to cores 0, 1, 2 in order
        for (std::uint32_t c = 0; c < 3; c++) CHECK_EQ(rig.cores[c]->trace().at(0).dispatch.blockId, c);
        std::size_t blocks = 0;
        for (auto *a : rig.cores) blocks += a->trace().size();
        CHECK_EQ(blocks, std::size_t(7));
        return order.str();
    };
    CHECK_EQ(once(), once()); // deterministic
}

TEST(core_dispatcher_task_ostd) {
    // task_ostd_num=2: a core accepts two blocks, runs them back to back
    Rig rig("task M=128 N=512 K=64 a=0 b=0x100000 c=0x200000 block_dim=4", "task_ostd_num=2", 2, 50);
    CHECK(rig.run());
    CHECK_EQ(rig.cores[0]->trace().size(), std::size_t(2));
    CHECK_EQ(rig.cores[1]->trace().size(), std::size_t(2));
    CHECK_EQ(rig.cores[0]->trace()[0].dispatch.blockId, 0u);
    CHECK_EQ(rig.cores[1]->trace()[0].dispatch.blockId, 1u);
    CHECK_EQ(rig.cores[0]->trace()[1].dispatch.blockId, 2u);
    CHECK(rig.cores[0]->trace()[1].start >= rig.cores[0]->trace()[0].end);
    // empty blocks (more blocks than output tiles) end immediately
    Rig idle("task M=128 N=128 K=64 a=0 b=0x100000 c=0x200000 block_dim=3", "", 1, 50);
    CHECK(idle.run());
    CHECK_EQ(idle.disp->completed(), std::uint64_t(3));
}

// ---------------------------------------------------------------- cbusy

TEST(core_cbusy_throttles_reads) {
    const char *wl = "task M=64 N=64 K=128 tm=64 tn=64 tk=64 a=0 b=0x100000 c=0x200000";
    const char *params = "cbusy_en=1 read_ostd_64b=64 cbusy_rd_ostd_waterline=64,48,32,16 cbusy_update_win_num=16";
    Rig rig(wl, params, 1, 100, 3);
    CHECK(rig.run());
    const auto &c = rig.cores[0]->counters();
    CHECK(c.throttleStalls > 0);
    CHECK(c.cbusyWindowUpdates > 0);
    CHECK(c.maxReadOstd64B <= 64);
    CHECK(c.cbusyHist.count(3) && c.cbusyHist.at(3) == c.readsCompleted + 2 * c.writesCompleted);
    // the same run without cbusy on the responses is never throttled
    Rig calm(wl, params, 1, 100, 0);
    CHECK(calm.run());
    CHECK_EQ(calm.cores[0]->counters().throttleStalls, std::int64_t(0));
    CHECK(calm.k.now() < rig.k.now());
}

TEST(core_cbusy_disabled_is_bit_identical) {
    const char *wl = "task M=128 N=256 K=128 a=0 b=0x100000 c=0x200000 block_dim=2";
    Rig stamped(wl, "cbusy_en=0", 2, 70, 3);
    Rig plain(wl, "cbusy_en=0", 2, 70, 0);
    CHECK(stamped.run());
    CHECK(plain.run());
    CHECK_EQ(stamped.timeline(), plain.timeline());
    CHECK_EQ(stamped.cores[0]->counters().throttleStalls, std::int64_t(0));
}

TEST(core_cbusy_reaches_core_through_bridge) {
    // A cbusy stamped by the memory must survive the ring and the 3DIO
    // (Bridge keeps the max of transaction and flit cbusy).
    Rig rig(kOneTile, "", 1, 30, 2);
    CHECK(rig.run());
    const auto &h = rig.cores[0]->counters().cbusyHist;
    CHECK(h.count(2) && h.size() == 1);
}

// ---------------------------------------------------------------- CoreProtocol

namespace {
CoreRunResult runSpec(const std::string &text, const std::string &workload, const std::string &params = "",
                      ring::Mechanisms mech = ring::Mechanisms()) {
    auto spec = CoreWorkloadSpec::parse("workload=inline " + text);
    ring::MultiRingFabric fab(dv200(), mech);
    CoreParams p = CoreParams::parse(params);
    const CoreParams overrides = spec.coreParams();
    for (const auto &kv : overrides.values()) p.set(kv.first, kv.second);
    return runCoreWorkload(fab, spec, TaskTable::parse(workload), p, "", "t");
}
} // namespace

TEST(core_protocol_spec_parse) {
    CHECK_THROWS(CoreWorkloadSpec::parse("cores=2"));
    CHECK_THROWS(CoreWorkloadSpec::parse("workload=x bogus=1"));
    CHECK_THROWS(CoreWorkloadSpec::parse("workload=x core.=1"));
    auto s = CoreWorkloadSpec::parse("workload=a/b/gemm.cfg cores=4 core.l1_buffers=1");
    CHECK_EQ(s.coreParams().str("l1_buffers", ""), std::string("1"));
    CHECK(s.tag().find("gemm") != std::string::npos);
    CHECK(s.tag().find("l1_buffers1") != std::string::npos);
    // invalid core parameters surface as exceptions from the run
    CHECK_THROWS(runSpec("cores=1 core.no_such=1", kOneTile));
}

TEST(core_protocol_drains_and_conserves) {
    auto r = runSpec("cores=20 memNs=80", std::string(kFourByFour) + " block_dim=4\n" + kOneTile + " block_dim=2");
    CHECK(r.drained);
    const Stats &s = r.stats;
    CHECK_EQ(s.get("cores"), 20.0);
    CHECK_EQ(s.get("blocksCompleted"), 6.0);
    CHECK_EQ(s.get("blocksTotal"), 6.0);
    CHECK_EQ(s.get("bytesRead"), s.get("bytesReadExpected"));
    CHECK_EQ(s.get("bytesWritten"), s.get("bytesWrittenExpected"));
    CHECK_EQ(s.get("readsIssued"), s.get("readsCompleted"));
    CHECK_EQ(s.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(s.get("leakedFlits"), 0.0);
    CHECK(s.get("averageCoreReadLatencyNs") > 80);
}

TEST(core_protocol_closed_loop_memory_latency) {
    // Slower memory stretches the run, compute time stays the same.
    auto a = runSpec("cores=4 memNs=40", std::string(kFourByFour) + " block_dim=4", "", ring::Mechanisms::none());
    auto b = runSpec("cores=4 memNs=400", std::string(kFourByFour) + " block_dim=4", "", ring::Mechanisms::none());
    CHECK(a.drained && b.drained);
    CHECK_EQ(a.stats.get("cubeBusyCycles"), b.stats.get("cubeBusyCycles"));
    CHECK(b.stats.get("simulatedNs") > a.stats.get("simulatedNs") + 1000);
    CHECK(b.stats.get("cubeUtilization") < a.stats.get("cubeUtilization"));
}

TEST(core_protocol_deterministic) {
    const std::string wl = std::string(kFourByFour) + " block_dim=4 out=atomic_f32 vec=1";
    auto a = runSpec("cores=6 memNs=60 percore=1", wl);
    auto b = runSpec("cores=6 memNs=60 percore=1", wl);
    CHECK(a.drained);
    CHECK_EQ(stats(a.stats), stats(b.stats));
}

TEST(core_protocol_cycle_memory_and_atomics) {
    auto r = runSpec("cores=2 mem=cycle memNs=40",
                     std::string(kOneTile) + " out=atomic_load block_dim=1\n" +
                         "task M=128 N=128 K=64 a=0x800000 b=0x900000 c=0xa00000 out=atomic_f32");
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("atomicsIssued"), r.stats.get("atomicsCompleted"));
    CHECK(r.stats.get("atomicsIssued") > 0);
    CHECK_EQ(r.stats.get("bytesWritten"), r.stats.get("bytesWrittenExpected"));
}

TEST(core_protocol_partial_cores_with_sinks) {
    // Only 2 of 120 AIC port pairs get cores; the rest get sinks.
    auto r = runSpec("cores=2", std::string(kFourByFour) + " block_dim=5");
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("cores"), 2.0);
    CHECK_EQ(r.stats.get("blocksCompleted"), 5.0);
}

TEST(core_protocol_grid_rejected) {
    Mesh mesh(4, 4);
    RoutingAlgorithmCreator algoc = [](const Graph &g) { return std::make_unique<DijkstraRouting>(g); };
    ArbiterCreator arbc = [](RoutingAlgorithm &a) { return std::make_unique<MinimumAverageArbiter>(a); };
    GraphFabric fab(mesh, algoc, arbc, GraphFabric::Params{});
    auto spec = CoreWorkloadSpec::parse("workload=inline");
    CHECK_THROWS(runCoreWorkload(fab, spec, TaskTable::parse(kOneTile), CoreParams(), "", "t"));
}

TEST(core_protocol_shipped_files) {
    const std::string dir = CORESIM_DATA_DIR;
    auto spec = CoreWorkloadSpec::parse("workload=" + dir + "/workloads/gemm_small.cfg corecfg=" + dir +
                                        "/dv200_aicore.cfg cores=20 memNs=80 maxNs=2e6");
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms());
    auto r = runCoreWorkload(fab, spec, "", "t");
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("blocksCompleted"), 28.0);
    CHECK_EQ(r.stats.get("bytesRead"), r.stats.get("bytesReadExpected"));
    std::cout << "   gemm_small on 20 cores: " << r.stats.get("simulatedNs") << " ns, cube utilization "
              << r.stats.get("cubeUtilization") << std::endl;
}

TEST(core_12top_calibration_knobs) {
    // Verify issue_interval_cycles, overhead_cycles, and port_select=rr.
    const std::string wl = "microbench id=0 kernel=nz a=0x100000 c=0x200000 req=256 stride=1024 "
                           "rd_tile=4096 wr_tile=4096 rd=4096 wr=4096 loop=1 block_dim=1 block_offset=1 out=write";
    auto base = runSpec("cores=1 memNs=20", wl, "", ring::Mechanisms::none());
    auto paced = runSpec("cores=1 memNs=20", wl, "issue_interval_cycles=8", ring::Mechanisms::none());
    auto over = runSpec("cores=1 memNs=20", wl, "overhead_cycles=1000", ring::Mechanisms::none());
    auto rr = runSpec("cores=1 memNs=20", wl, "port_select=rr", ring::Mechanisms::none());
    CHECK(base.drained && paced.drained && over.drained && rr.drained);
    CHECK_EQ(base.stats.get("bytesRead"), base.stats.get("bytesReadExpected"));
    CHECK_EQ(paced.stats.get("bytesRead"), paced.stats.get("bytesReadExpected"));
    CHECK_EQ(over.stats.get("bytesRead"), over.stats.get("bytesReadExpected"));
    CHECK_EQ(rr.stats.get("bytesRead"), rr.stats.get("bytesReadExpected"));
    // issue_interval_cycles=8 stretches execution over unlimited issue.
    CHECK(paced.stats.get("simulatedNs") > base.stats.get("simulatedNs") + 50.0);
    // overhead_cycles=1000 @ 1.5 GHz adds ~666.7 ns to block duration.
    const double deltaNs = over.stats.get("simulatedNs") - base.stats.get("simulatedNs");
    CHECK(deltaNs >= 650.0 && deltaNs <= 690.0);
    // Stride 1024 B (= 2 x 512 B burst) pins addr-select to port 0 only; rr splits 50/50!
    CHECK(base.stats.get("requestsPort0") > 0 && base.stats.get("requestsPort1") == 0.0);
    CHECK(rr.stats.get("requestsPort0") > 0 && rr.stats.get("requestsPort1") > 0);
    CHECK(std::abs(rr.stats.get("requestsPort0") - rr.stats.get("requestsPort1")) <= 1.0);
}
