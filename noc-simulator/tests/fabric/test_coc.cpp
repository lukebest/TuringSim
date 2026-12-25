// Tests of the TLM COC (memory-simulator): the coalesce buffer on its own
// (fake host, no fabric), its configuration, the IO ports of the TOP 3DIO
// gateways it binds to, and the closed loop cores -> COC -> 3DIO -> HA.
#include "CoreProtocol.h"
#include "coresim/api/CoreNodeIf.h"
#include "coresim/api/Dispatcher.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/CocNodeIf.h"
#include "memsim/api/Interleave.h"
#include "memsim/coc/CoalesceBuffer.h"
#include "memsim/coc/coalesce/RateLimiter.h"
#include "test_main.h"
#include "test_paths.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <tuple>

using namespace fabric;
using memsim::CocConfig;
using memsim::CocCounters;
using memsim::CocKind;
using memsim::CocReq;
using memsim::CocReqPtr;
using memsim::DownReqPtr;
using memsim::ICoalesceBuffer;
using memsim::MemParams;

namespace {

// ---------------------------------------------------------------- buffer bench

struct FakeHost : ICoalesceBuffer::Host {
    struct Grant {
        std::uint64_t req, down;
        Tick at;
    };
    std::vector<Grant> grants;
    std::vector<std::pair<DownReqPtr, Tick>> issues;
    bool open = true;
    bool openSnp = true;
    bool splitOpen = false;
    void onGrant(const CocReq &r, const DownReqPtr &d, Tick at) override { grants.push_back({r.id, d->id, at}); }
    void onIssue(const DownReqPtr &d, Tick at) override { issues.push_back({d, at}); }
    bool canIssue() const override { return open; }
    bool canIssue(bool useSnp) const override { return splitOpen ? (useSnp ? openSnp : open) : open; }
};

struct Bench {
    CocConfig cfg;
    SimKernel k;
    FakeHost host;
    CocCounters ctr;
    std::unique_ptr<ICoalesceBuffer> cb;
    Tick P;
    std::uint64_t nextId = 0;

    explicit Bench(CocConfig c = {}, std::shared_ptr<const memsim::Interleaver> intlv = nullptr, int topDie = -1)
        : cfg(c), P(periodFromGHz(c.ghz)) {
        cb = memsim::makeCoalesceBuffer(cfg, k, host, ctr, std::move(intlv), topDie);
    }

    CocReqPtr req(CocKind kind, std::uint64_t addr, std::uint32_t size) {
        auto r = std::make_shared<CocReq>();
        r->id = ++nextId;
        r->kind = kind;
        r->addr = addr;
        r->size = size;
        r->upTag = r->id;
        return r;
    }
    // Push a request delivered at cycle `c`.
    CocReqPtr pushAt(fabric::Cycle c, CocKind kind, std::uint64_t addr, std::uint32_t size) {
        CocReqPtr r = req(kind, addr, size);
        k.scheduleAt(c * P, [this, r] {
            r->arrived = k.now();
            CHECK(cb->canAccept());
            cb->push(r, k.now());
        });
        return r;
    }
    void retireAt(fabric::Cycle c, std::uint64_t down) {
        k.scheduleAt(c * P, [this, down] { cb->retire(down, k.now()); });
    }
    void run(fabric::Cycle c) { k.runUntil(c * P); }
    fabric::Cycle cycleOf(Tick t) const { return t / P; }
};

// ---------------------------------------------------------------- fabric helpers

std::shared_ptr<const ring::MultiDieTopology> dv200() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    return t;
}

struct Probe : TlmEndpoint {
    using TlmEndpoint::TlmEndpoint;
    std::vector<TxnPtr> got;
    bool transit = false;
    void onReceive(TxnPtr t, Tick) override { got.push_back(std::move(t)); }
    bool takesTransit() const override { return transit; }
    bool busy() const override { return pendingSends() > 0; }
    void send(TxnPtr t, Tick at) { submit(std::move(t), at); }
    const GlobalPortId &id() const { return ports_.at(0)->info().id; }
};

TxnPtr readReq(const GlobalPortId &src, const GlobalPortId &dst, std::uint64_t tag, std::uint64_t addr,
               std::uint32_t size) {
    auto info = std::make_shared<endpoints::ReqInfo>();
    info->requestId = tag;
    info->size = size;
    info->kind = endpoints::ReqKind::Read;
    info->addr = addr;
    return endpoints::makeTxn(Channel::REQ, endpoints::ReadNoSnp, src, dst, tag, 0, info);
}

std::vector<GlobalPortId> memoryIds(ring::MultiRingFabric &fab) {
    std::vector<GlobalPortId> ids;
    for (auto *m : fab.portsWithRole(Role::Memory)) ids.push_back(m->info().id);
    std::sort(ids.begin(), ids.end());
    return ids;
}

// Binds one COC per link with an IO port (TOP gateway bridges, then the IO port).
std::vector<memsim::ICocNode *> bindCocs(ring::MultiRingFabric &fab, endpoints::NodeSet &nodes, const MemParams &p) {
    std::vector<memsim::ICocNode *> out;
    for (const ring::LinkDef &l : fab.topology().links) {
        if (!l.ioPort) continue;
        const int die = l.die[l.topSide];
        memsim::ICocNode *cn = nullptr;
        auto &e = nodes.adopt(memsim::createCocNode(p, static_cast<std::uint32_t>(out.size()), &cn));
        for (std::uint32_t port : l.ports[l.topSide]) nodes.bind(e, *fab.port(GlobalPortId{die, port}));
        nodes.bind(e, *fab.port(GlobalPortId{die, *l.ioPort}));
        out.push_back(cn);
    }
    return out;
}

// Fixed-latency memory that checks the CHI handshakes and counts opcodes.
struct CheckingMemory : TlmEndpoint {
    CheckingMemory(std::string n, double latNs) : TlmEndpoint(std::move(n)), lat(latNs) {}
    double lat;
    std::map<std::uint16_t, std::int64_t> opcodes;
    std::set<std::tuple<int, std::uint32_t, std::uint64_t>> dbid;
    std::int64_t protocolErrors = 0;
    TxnPtr reply(const Transaction &in, endpoints::Opcode op, Channel ch, std::uint32_t size) {
        auto r = endpoints::makeTxn(ch, op, in.dst, in.src, in.tag, size);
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

// N cores on the first N AIC port pairs, CheckingMemory on every HA and,
// optionally, a COC on every link with an IO port.
struct LoopRig {
    ring::MultiRingFabric fab;
    SimKernel k;
    endpoints::NodeSet nodes;
    coresim::TaskTable table;
    std::unique_ptr<coresim::AddressMap> amap;
    std::vector<coresim::ICoreNode *> cores;
    std::vector<CheckingMemory *> mems;
    std::vector<memsim::ICocNode *> cocs;
    std::unique_ptr<coresim::RoundRobinDispatcher> disp;

    LoopRig(const std::string &workload, int nCores, bool coc, const std::string &cocParams = "")
        : fab(dv200(), ring::Mechanisms::none()), nodes(fab), table(coresim::TaskTable::parse(workload)) {
        fab.elaborate(k);
        std::map<std::pair<int, std::uint32_t>, std::vector<NocPort *>> groups;
        for (auto *p : fab.portsWithRole(Role::Requester)) groups[{p->info().id.die, p->info().id.port >> 1}].push_back(p);
        amap = std::make_unique<coresim::AddressMap>(memoryIds(fab), 512);
        auto g = groups.begin();
        for (int i = 0; i < nCores; i++, ++g) {
            coresim::ICoreNode *cn = nullptr;
            auto &e = nodes.adopt(coresim::createCoreNode(coresim::CoreParams(), static_cast<std::uint32_t>(i), *amap, &cn));
            nodes.bind(e, *g->second[0]);
            nodes.bind(e, *g->second[1]);
            cores.push_back(cn);
        }
        for (auto *m : fab.portsWithRole(Role::Memory)) {
            auto &tm = nodes.add<CheckingMemory>("mem_" + m->info().name, 40);
            nodes.bind(tm, *m);
            mems.push_back(&tm);
        }
        if (coc) cocs = bindCocs(fab, nodes, MemParams::parse(cocParams));
        nodes.finalize(k);
        disp = std::make_unique<coresim::RoundRobinDispatcher>(table, cores);
    }
    bool run(double maxNs = 2e6) {
        disp->start();
        int steps = 0;
        k.runUntil([&] { return ++steps % 64 == 0 && disp->done() && !nodes.busy() && fab.quiescent(); }, nsToTicks(maxNs));
        return disp->done() && !nodes.busy() && fab.quiescent();
    }
    coresim::CoreCounters coreTotal() const {
        coresim::CoreCounters c;
        for (auto *a : cores) c.merge(a->counters());
        return c;
    }
    CocCounters cocTotal() const {
        CocCounters c;
        for (auto *a : cocs) c.merge(a->counters());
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
};

// 4 output tiles on 4 cores: tiles in the same row / column read the same A /
// B panels, so the cores share read data.
const char *kShared = "task M=256 N=256 K=256 tm=128 tn=128 tk=64 a=0 b=0x100000 c=0x200000 block_dim=4";

std::string text(const Stats &s) {
    std::ostringstream os;
    s.write(os);
    return os.str();
}

CoreRunResult runSpec(const std::string &spec, const std::string &workload) {
    auto s = CoreWorkloadSpec::parse("workload=inline " + spec);
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    return runCoreWorkload(fab, s, coresim::TaskTable::parse(workload), coresim::CoreParams(), "", "t");
}

} // namespace

// ---------------------------------------------------------------- configuration

TEST(coc_config_defaults_and_shipped_file) {
    const CocConfig d = CocConfig::from(MemParams());
    CHECK_EQ(d.scheduleBuffer, 32);
    CHECK_EQ(d.lockTable, 96);
    CHECK_EQ(d.maxCoalesce, 10);
    CHECK_EQ(d.datFlitBytes(), 64u);
    CHECK_EQ(d.sectorBytes(), 64u);
    const CocConfig f = CocConfig::from(MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_coc.cfg"));
    CHECK_EQ(f.ghz, d.ghz);
    CHECK_EQ(f.pipeLanes, d.pipeLanes);
    CHECK_EQ(f.txReqBuffer, d.txReqBuffer);
    CHECK_EQ(f.bypassFifo, d.bypassFifo);
    CHECK_EQ(f.rdReqLimitBytesPerCycle, d.rdReqLimitBytesPerCycle);
    CHECK_EQ(f.rdReqLimitThreshold, d.rdReqLimitThreshold);
    CHECK_EQ(f.schdBufFullPolicy, 0);
}

TEST(coc_config_errors) {
    auto from = [](const std::string &t) { return CocConfig::from(MemParams::parse(t)); };
    CHECK_THROWS(MemParams::parse("p_frequency"));
    CHECK_THROWS(from("no_such_key=1"));
    CHECK_THROWS(from("p_frequency=fast"));
    CHECK_THROWS(from("p_local_pipeline_cnt=3"));
    CHECK_THROWS(from("p_io_port_cnt=2"));
    CHECK_THROWS(from("p_schdbuf_full_policy=2"));
    CHECK_THROWS(from("p_sector_cnt=3"));
    CHECK_THROWS(from("p_doze_req_bypass_en=maybe"));
    // features that are not modelled: only their "off" value is accepted
    CHECK_THROWS(from("p_tag_enable=true"));
    CHECK_THROWS(from("p_cache_port_cnt=4"));
    CHECK_THROWS(from("p_didt_monitor_enable=1"));
    CHECK_THROWS(from("p_lock_table_timeout_cycle=40000"));
    CHECK(from("p_top_use_snp_channel_for_req=true").topUseSnpForReq);
    from("p_tag_enable=false p_cache_port_cnt=0 p_didt_monitor_enable=0");
    CHECK_THROWS(memsim::createCocNode(MemParams::parse("p_tag_enable=1"), 0, nullptr));
}

// ---------------------------------------------------------------- coalesce buffer

TEST(coc_buffer_zero_load_latency) {
    Bench b;
    b.pushAt(10, CocKind::Read, 0x1000, 256);
    b.run(100);
    CHECK_EQ(b.host.issues.size(), std::size_t(1));
    // rx latency + 4 pipe stages; the shell adds the tx latency
    CHECK_EQ(b.cycleOf(b.host.issues[0].second), 10 + b.cfg.rxReqLat + 4);
    CHECK_EQ(b.host.grants.size(), std::size_t(1));
    CHECK_EQ(b.ctr.nonCoalesce, 1);
    CHECK(b.cb->busy());
    b.retireAt(200, b.host.issues[0].first->id);
    b.run(300);
    CHECK(!b.cb->busy());
}

TEST(coc_buffer_merges_same_range) {
    Bench b;
    b.pushAt(0, CocKind::Read, 0x1000, 256);
    b.pushAt(1, CocKind::Read, 0x1000, 256);
    b.pushAt(30, CocKind::Read, 0x1080, 64); // after the first was sent: reads still join
    b.run(100);
    CHECK_EQ(b.host.issues.size(), std::size_t(1));
    CHECK_EQ(b.host.issues[0].first->members.size(), std::size_t(3));
    CHECK_EQ(b.ctr.coalesceSucc, 2);
    CHECK_EQ(b.host.grants.size(), std::size_t(3));
    b.retireAt(120, b.host.issues[0].first->id);
    b.run(200);
    CHECK(!b.cb->busy());
}

TEST(coc_buffer_sector_containment) {
    Bench b;
    b.pushAt(0, CocKind::Read, 0x1000, 128);  // sectors 0..1 of line 0x1000
    b.pushAt(1, CocKind::Read, 0x1040, 64);   // inside: merges
    b.pushAt(2, CocKind::Read, 0x1080, 64);   // same line, outside the range: waits
    b.run(100);
    CHECK_EQ(b.host.issues.size(), std::size_t(1));
    CHECK_EQ(b.ctr.coalesceSucc, 1);
    CHECK_EQ(b.ctr.coalesceFail, 1);
    b.retireAt(150, b.host.issues[0].first->id);
    b.run(300);
    CHECK_EQ(b.host.issues.size(), std::size_t(2));
    CHECK(b.cycleOf(b.host.issues[1].second) > 150);
    CHECK_EQ(b.ctr.reschedules, 1);
}

TEST(coc_buffer_max_coalesce_number) {
    Bench b;
    for (int i = 0; i < 11; i++) b.pushAt(0, CocKind::Read, 0x2000, 256);
    b.run(100);
    CHECK_EQ(b.host.issues.size(), std::size_t(1));
    CHECK_EQ(b.host.issues[0].first->members.size(), std::size_t(10));
    CHECK_EQ(b.ctr.coalesceSucc, 9);
    CHECK_EQ(b.ctr.coalesceFail, 1);
    b.retireAt(120, b.host.issues[0].first->id);
    b.run(200);
    CHECK_EQ(b.host.issues.size(), std::size_t(2));
    CHECK_EQ(b.host.issues[1].first->members.size(), std::size_t(1));
}

TEST(coc_buffer_writes_merge_only_before_issue) {
    Bench b;
    b.host.open = false; // IO port blocked: the first write stays in the tx request buffer
    b.pushAt(0, CocKind::Write, 0x3000, 256);
    b.pushAt(1, CocKind::Write, 0x3000, 128);
    b.run(50);
    CHECK_EQ(b.ctr.coalesceSucc, 1);
    CHECK(b.ctr.ioStallCycles > 0);
    b.k.scheduleAt(50 * b.P, [&] { b.host.open = true; });
    b.pushAt(60, CocKind::Write, 0x3000, 256); // the entry is sent by now: no merge
    b.run(100);
    CHECK_EQ(b.host.issues.size(), std::size_t(1));
    CHECK_EQ(b.host.issues[0].first->members.size(), std::size_t(2));
    CHECK_EQ(b.ctr.coalesceFail, 1);
    b.retireAt(120, b.host.issues[0].first->id);
    b.run(200);
    CHECK_EQ(b.host.issues.size(), std::size_t(2));
    // atomics never merge
    Bench a;
    a.pushAt(0, CocKind::AtomicStore, 0x4000, 64);
    a.pushAt(1, CocKind::AtomicStore, 0x4000, 64);
    a.run(50);
    CHECK_EQ(a.ctr.coalesceSucc, 0);
    CHECK_EQ(a.host.issues.size(), std::size_t(1));
}

TEST(coc_buffer_read_write_conflict_order) {
    Bench b;
    b.pushAt(0, CocKind::Write, 0x5000, 256);
    b.pushAt(1, CocKind::Read, 0x5000, 256);
    b.run(80);
    CHECK_EQ(b.host.issues.size(), std::size_t(1));
    CHECK(b.host.issues[0].first->kind == CocKind::Write);
    b.retireAt(100, b.host.issues[0].first->id);
    b.run(200);
    CHECK_EQ(b.host.issues.size(), std::size_t(2));
    CHECK(b.host.issues[1].first->kind == CocKind::Read);
    CHECK(b.cycleOf(b.host.issues[1].second) > 100);
}

TEST(coc_buffer_lock_table_full) {
    CocConfig c;
    c.lockTable = 2;
    Bench b(c);
    for (int i = 0; i < 3; i++) b.pushAt(0, CocKind::Read, 0x10000 + 0x1000u * i, 256);
    b.run(50);
    // doze bypass: the third request leaves through the bypass FIFO
    CHECK_EQ(b.host.issues.size(), std::size_t(3));
    CHECK_EQ(b.ctr.bypassLockFull, 1);
    CHECK(b.host.issues[2].first->bypass);
    b.retireAt(60, b.host.issues[2].first->id);
    b.run(70);

    c.dozeBypass = false;
    Bench n(c);
    for (int i = 0; i < 3; i++) n.pushAt(0, CocKind::Read, 0x10000 + 0x1000u * i, 256);
    n.run(50);
    CHECK_EQ(n.host.issues.size(), std::size_t(2));
    CHECK_EQ(n.ctr.lockFullCancels, 1);
    n.retireAt(60, n.host.issues[0].first->id);
    n.run(100);
    CHECK_EQ(n.host.issues.size(), std::size_t(3));
    CHECK(!n.host.issues[2].first->bypass);
}

TEST(coc_buffer_lock_waiters_no_starvation) {
    CHECK(!CocConfig{}.dozeDirectBypass);
    CHECK(!CocConfig::from(MemParams::parse("p_doze_direct_bypass=0")).dozeDirectBypass);
    CHECK(CocConfig::from(MemParams::parse("p_doze_direct_bypass=1")).dozeDirectBypass);

    CocConfig c;
    c.lockTable = 2;
    c.scheduleBuffer = 4;
    c.bypassFifo = 2;
    c.dozeBypass = true;
    c.dozeDirectBypass = true;
    c.rdReqLimit = false;
    c.pipeLanes = 1;
    Bench b(c);

    // Fill the lock table with 2 unretired requests.
    b.pushAt(0, CocKind::Read, 0x10000, 256);
    b.pushAt(0, CocKind::Read, 0x11000, 256);
    b.run(10);
    CHECK_EQ(b.host.issues.size(), std::size_t(2));

    // Close host issue and fill bypassFifo=2 first (pipeLanes=1, rxReqLat=1, kStages=4 -> full at cycle 16).
    b.host.open = false;
    b.pushAt(10, CocKind::Read, 0x12000, 256);
    b.pushAt(10, CocKind::Read, 0x13000, 256);
    b.run(16);
    const std::uint64_t parkedAddrs[] = {0x14000, 0x15000, 0x16000, 0x17000};
    for (std::uint64_t addr : parkedAddrs) b.pushAt(16, CocKind::Read, addr, 256);
    b.run(25);
    CHECK_EQ(b.ctr.lockFullCancels, 4);

    // Re-open host at cycle 25 and stream 100 new requests starting at cycle 27 (after bypass drains 1 slot)
    // while keeping the lock entries unretired.
    b.k.scheduleAt(25 * b.P, [&] { b.host.open = true; });
    for (int i = 0; i < 100; ++i) b.pushAt(27 + i, CocKind::Read, 0x20000ULL + 0x1000ULL * i, 256);
    b.run(250);

    CHECK_EQ(b.host.issues.size(), std::size_t(108));
    for (std::uint64_t addr : parkedAddrs) {
        bool found = false;
        for (const auto &is : b.host.issues) {
            if (is.first->addr == addr) {
                found = true;
                CHECK(b.cycleOf(is.second) <= 45);
                break;
            }
        }
        CHECK(found);
    }
    CHECK(b.ctr.reschedules <= 8);
}

TEST(coc_buffer_per_pipe_lock_table) {
    CocConfig c;
    c.lockTable = 2; // 2 entries per local pipe x 4 pipes = 8 total
    c.pipeLanes = 4;
    c.interleaveBytes = 512;
    c.scheduleBuffer = 32;
    Bench b(c);
    for (int lane = 0; lane < 4; ++lane) {
        b.pushAt(0, CocKind::Read, 0x10000ULL + static_cast<std::uint64_t>(lane) * 512ULL, 256);
        b.pushAt(0, CocKind::Read, 0x11000ULL + static_cast<std::uint64_t>(lane) * 512ULL, 256);
    }
    b.run(50);
    CHECK_EQ(b.host.issues.size(), std::size_t(8));
    CHECK_EQ(b.ctr.lockTableFull, 0);
    CHECK_EQ(b.ctr.bypassLockFull, 0);

    // 3rd entry on lane 0 exceeds p_lock_table_capacity=2 per pipe and triggers bypass.
    b.pushAt(50, CocKind::Read, 0x12000ULL, 256);
    b.run(80);
    CHECK_EQ(b.host.issues.size(), std::size_t(9));
    CHECK_EQ(b.ctr.lockTableFull, 1);
    CHECK_EQ(b.ctr.bypassLockFull, 1);
    CHECK(b.host.issues.back().first->bypass);
}

TEST(coc_buffer_schedule_buffer_full_policies) {
    CocConfig c;
    c.scheduleBuffer = 2;
    Bench b(c); // policy 0: the third request is bypassed
    b.k.scheduleAt(0, [&] {
        for (int i = 0; i < 3; i++) {
            auto r = b.req(CocKind::Read, 0x20000 + 0x1000u * i, 64);
            CHECK(b.cb->canAccept());
            b.cb->push(r, 0);
        }
    });
    b.run(50);
    CHECK_EQ(b.ctr.bypassSchdFull, 1);
    CHECK_EQ(b.host.issues.size(), std::size_t(3));

    c.schdBufFullPolicy = 1;
    Bench p(c); // policy 1: back-pressure instead
    bool refused = false;
    p.k.scheduleAt(0, [&] {
        for (int i = 0; i < 2; i++) p.cb->push(p.req(CocKind::Read, 0x20000 + 0x1000u * i, 64), 0);
        refused = !p.cb->canAccept();
    });
    p.run(50);
    CHECK(refused);
    CHECK(p.cb->canAccept());
    CHECK_EQ(p.ctr.bypassSchdFull, 0);
}

TEST(coc_buffer_read_rate_limit) {
    memsim::RateLimiter l(true, 62, 4096);
    CHECK(l.canSend(0));
    l.onSend(4096, 0);
    CHECK(!l.canSend(0));
    CHECK_EQ(l.nextFree(0), 1); // 4096 - 62 < 4096
    l.onSend(512, 1);
    CHECK(!l.canSend(1));
    const fabric::Cycle f = l.nextFree(1);
    CHECK(l.canSend(f) && !l.canSend(f - 1));

    CocConfig c;
    c.scheduleBuffer = 256;
    c.lockTable = 256;
    Bench b(c);
    for (int i = 0; i < 200; i++) b.pushAt(0, CocKind::Read, 0x100000 + 512u * i, 512);
    b.run(20000);
    CHECK_EQ(b.host.issues.size(), std::size_t(200));
    double bytes = 0;
    for (auto &is : b.host.issues) {
        bytes += is.first->size;
        // long-run 62 B/cycle plus a burst up to the threshold (and the request that crosses it)
        CHECK(bytes <= 62.0 * static_cast<double>(b.cycleOf(is.second)) + 4096 + 512);
    }
    CHECK(b.ctr.rateLimitStallCycles > 0);
    const double cycles = static_cast<double>(b.cycleOf(b.host.issues.back().second));
    CHECK(bytes / cycles > 55); // the limiter, not the buffer, sets the rate
}

TEST(coc_buffer_dual_channel_req_snp_rate_limit) {
    const auto intlv = memsim::makeInterleaver(
        memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg"), 188);
    std::vector<std::uint64_t> reqAddrs, snpAddrs;
    for (std::uint64_t i = 0; i < 65536 && (reqAddrs.size() < 100 || snpAddrs.size() < 100); ++i) {
        const std::uint64_t a = 0x90C0000000ULL + i * 512ULL;
        try {
            const memsim::DawResult d = intlv->daw(a, 1);
            if (d.cobSuperPipeId != 0) continue;
            if ((d.ioPortId & 1) && reqAddrs.size() < 100) reqAddrs.push_back(a);
            else if (!(d.ioPortId & 1) && snpAddrs.size() < 100) snpAddrs.push_back(a);
        } catch (const std::out_of_range &) {
        }
    }
    CHECK_EQ(reqAddrs.size(), std::size_t(100));
    CHECK_EQ(snpAddrs.size(), std::size_t(100));

    CocConfig c;
    c.scheduleBuffer = 256;
    c.lockTable = 256;
    c.topUseSnpForReq = true;
    c.rdReqLimit = true;
    c.rdReqLimitBytesPerCycle = 62;
    c.rdReqLimitThreshold = 4096;
    Bench b(c, intlv, 1);
    for (int i = 0; i < 100; ++i) {
        b.pushAt(0, CocKind::Read, reqAddrs[static_cast<std::size_t>(i)], 512);
        b.pushAt(0, CocKind::Read, snpAddrs[static_cast<std::size_t>(i)], 512);
    }
    b.run(20000);
    CHECK_EQ(b.host.issues.size(), std::size_t(200));
    const double totalBytes = 200.0 * 512.0;
    const double cycles = static_cast<double>(b.cycleOf(b.host.issues.back().second));
    const double rate = totalBytes / cycles;
    CHECK(rate > 95.0);
    CHECK(totalBytes <= 124.0 * cycles + 2.0 * (4096.0 + 512.0));

    // Verify independent canIssue(useSnp): blocking REQ (ioPortId == 1) must not HOL-block SNP (ioPortId == 0).
    Bench h(c, intlv, 1);
    h.host.splitOpen = true;
    h.host.open = false;
    h.host.openSnp = true;
    h.pushAt(0, CocKind::Read, reqAddrs[0], 64);
    h.pushAt(1, CocKind::Read, snpAddrs[0], 64);
    h.run(40);
    CHECK_EQ(h.host.issues.size(), std::size_t(1));
    CHECK_EQ(h.host.issues[0].first->addr, snpAddrs[0]);
    h.host.open = true;
    h.run(80);
    CHECK_EQ(h.host.issues.size(), std::size_t(2));
}

TEST(coc_buffer_strict_order_write_bypass) {
    CocConfig c;
    c.strictOrderEn = true;
    c.writeBypass = true;
    Bench b(c);
    b.pushAt(0, CocKind::Write, 0x6000, 256);
    b.run(20);
    CHECK_EQ(b.host.issues.size(), std::size_t(1));
    CHECK(b.host.issues[0].first->bypass);
    CHECK_EQ(b.ctr.schdBufPeak, std::int64_t(0));
    CHECK_EQ(b.ctr.lockTablePeak, std::int64_t(0));
    b.retireAt(20, b.host.issues[0].first->id);

    // Same-line conflict with an active LockTable entry must NOT bypass ahead.
    Bench ord(c);
    ord.pushAt(0, CocKind::Read, 0x7000, 256);
    ord.run(20);
    CHECK_EQ(ord.host.issues.size(), std::size_t(1));
    const std::uint64_t rdId = ord.host.issues[0].first->id;
    ord.pushAt(21, CocKind::Write, 0x7000, 256);
    ord.run(50);
    CHECK_EQ(ord.host.issues.size(), std::size_t(1)); // parked behind Read in LockTable
    ord.retireAt(60, rdId);
    ord.run(120);
    CHECK_EQ(ord.host.issues.size(), std::size_t(2));
    CHECK(!ord.host.issues[1].first->bypass);
    CHECK(ord.host.issues[1].first->kind == CocKind::Write);
}

// ---------------------------------------------------------------- fabric (IO ports)

TEST(coc_fabric_io_ports) {
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    SimKernel k;
    fab.elaborate(k);
    const GlobalPortId ha = memoryIds(fab).at(0);
    int io = 0;
    for (const ring::LinkDef &l : fab.topology().links) {
        CHECK(l.ioPort.has_value());
        const GlobalPortId id{l.die[l.topSide], *l.ioPort};
        NocPort *p = fab.port(id);
        CHECK(p);
        CHECK_EQ(p->info().deviceType, std::string("COC_IO"));
        CHECK(p->info().nocDomain.period > 0);
        CHECK(p->costTo(ha, Channel::REQ) >= 0);
        CHECK(p->costTo(GlobalPortId{l.die[l.topSide], 0x40}, Channel::REQ) < 0); // only across the link
        io++;
    }
    CHECK_EQ(io, 48);
}

TEST(coc_fabric_link_io_syntax) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "coc_io_sys";
    fs::create_directories(dir);
    const std::string d = ft::dataDir() + "/dv200/";
    auto write = [&](const std::string &links) {
        std::ofstream(dir / "system.cfg") << "die 0 bottom " << d << "parameter_AI_bottom/ring_cfg/manyring.csv 1.8 128 dv200\n"
                                          << "die 1 top " << d << "parameter_AI_top/ring_cfg/manyring.csv 2.5 64 any top\n"
                                          << "3dio " << d << "parameter_base/3Dio.cfg\n"
                                          << links;
        return (dir / "system.cfg").string();
    };
    auto ok = ring::MultiDieTopology::load(write("link a 0 0x100,0x101 1 0x40,0x41 io=0x50\n"));
    CHECK(ok->links[0].ioPort && *ok->links[0].ioPort == 0x50u);
    CHECK(!ring::MultiDieTopology::load(write("link a 0 0x100,0x101 1 0x40,0x41\n"))->links[0].ioPort);
    CHECK_THROWS(ring::MultiDieTopology::load(write("link a 0 0x100,0x101 1 0x40,0x41 io=0x42\n"))); // ring device
    CHECK_THROWS(ring::MultiDieTopology::load(write("link a 0 0x100,0x101 1 0x40,0x41 io=0x50\n"
                                                    "link b 0 0x102,0x103 1 0x42,0x43 io=0x50\n")));
    CHECK_THROWS(ring::MultiDieTopology::load(write("link a 0 0x100,0x101 1 0x40,0x41 iox=0x50\n")));
    CHECK_THROWS(ring::MultiDieTopology::load(write("link a 0 0x100,0x101 1 0x40,0x41 io=0x50 io=0x51\n")));
}

TEST(coc_fabric_transit_needs_take) {
    // A core's request to an HA passes the TOP gateway bridge; a node bound
    // there only sees it when it asks for transit traffic.
    for (bool take : {false, true}) {
        ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
        SimKernel k;
        fab.elaborate(k);
        endpoints::NodeSet nodes(fab);
        NocPort *aic = fab.portsWithRole(Role::Requester)[0];
        auto &core = nodes.add<Probe>("core");
        nodes.bind(core, *aic);
        auto &mem = nodes.add<Probe>("mem");
        const GlobalPortId ha = memoryIds(fab)[0];
        nodes.bind(mem, *fab.port(ha));
        std::vector<Probe *> gws;
        for (const ring::LinkDef &l : fab.topology().links) {
            if (l.die[l.topSide] != aic->info().id.die) continue;
            for (std::uint32_t p : l.ports[l.topSide]) {
                auto &g = nodes.add<Probe>("gw");
                g.transit = take;
                nodes.bind(g, *fab.port(GlobalPortId{l.die[l.topSide], p}));
                gws.push_back(&g);
            }
        }
        nodes.finalize(k);
        core.send(readReq(aic->info().id, ha, 1, 0, 64), 0);
        k.runUntil(nsToTicks(2000));
        std::size_t seen = 0;
        for (auto *g : gws) seen += g->got.size();
        CHECK_EQ(seen, take ? std::size_t(1) : std::size_t(0));
        CHECK_EQ(mem.got.size(), take ? std::size_t(0) : std::size_t(1));
    }
}

TEST(coc_fabric_io_port_routes_on_its_link) {
    // IO ports talk to HAs straight through their own 3DIO: no TOP ring
    // traffic, one die crossing per transaction, back-pressure but no loss.
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    std::vector<Probe *> ios;
    for (const ring::LinkDef &l : fab.topology().links) {
        if (l.die[l.topSide] != 1) continue;
        auto &p = nodes.add<Probe>("io");
        nodes.bind(p, *fab.port(GlobalPortId{1, *l.ioPort}));
        ios.push_back(&p);
    }
    const auto mems = memoryIds(fab);
    for (auto *m : fab.portsWithRole(Role::Memory))
        nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("mem_" + m->info().name, 30.0), *m);
    nodes.finalize(k);
    const int perPort = 40;
    std::uint64_t tag = 0;
    k.scheduleAt(0, [&] {
        for (auto *p : ios)
            for (int i = 0; i < perPort; i++, tag++) p->send(readReq(p->id(), mems[tag % mems.size()], tag, 0, 256), 0);
    });
    int steps = 0;
    k.runUntil([&] { return ++steps % 64 == 0 && !nodes.busy() && fab.quiescent(); }, nsToTicks(1e5));
    CHECK(fab.quiescent());
    std::size_t got = 0;
    for (auto *p : ios) {
        got += p->got.size();
        for (auto &t : p->got) {
            CHECK_EQ(t->dieCrossings, 1u);
            CHECK(t->opcode == endpoints::CompData);
        }
    }
    CHECK_EQ(got, ios.size() * perPort);
    Stats s;
    fab.collectStats(s);
    CHECK_EQ(s.get("die1_FlitInjections"), 0.0);
    CHECK_EQ(s.get("dio3dTransactions"), 2.0 * static_cast<double>(got));
}

// ---------------------------------------------------------------- closed loop

TEST(coc_loop_coalesces_shared_reads) {
    LoopRig off(kShared, 4, false);
    CHECK(off.run());
    LoopRig on(kShared, 4, true);
    CHECK(on.run());
    const auto c = on.coreTotal();
    CHECK_EQ(c.bytesRead, static_cast<std::int64_t>(on.table.readBytes()));
    CHECK_EQ(c.readsIssued, c.readsCompleted);
    CHECK_EQ(c.readsIssued, off.coreTotal().readsIssued);
    // the memories see fewer reads than the cores issue, the COC accounts for all
    CHECK(on.opcode(endpoints::ReadNoSnp) < c.readsIssued);
    CHECK_EQ(off.opcode(endpoints::ReadNoSnp), c.readsIssued);
    const CocCounters cc = on.cocTotal();
    CHECK_EQ(cc.readsIn, c.readsIssued);
    CHECK_EQ(cc.readsOut, on.opcode(endpoints::ReadNoSnp));
    CHECK(cc.coalesceSucc > 0);
    CHECK(cc.readBytesOut < cc.readBytesIn);
    CHECK_EQ(on.protocolErrors(), 0);
    CHECK_EQ(on.fab.inFlight(), 0);
}

TEST(coc_loop_writes_and_atomics) {
    const std::string wl = std::string(kShared) + "\n" +
                           "task M=128 N=128 K=64 a=0x800000 b=0x900000 c=0xa00000 out=atomic_load\n"
                           "task M=128 N=128 K=64 a=0x800000 b=0x900000 c=0xb00000 out=atomic_f32";
    LoopRig r(wl, 6, true);
    CHECK(r.run());
    const auto c = r.coreTotal();
    CHECK_EQ(c.writesIssued, c.writesCompleted);
    CHECK_EQ(c.atomicsIssued, c.atomicsCompleted);
    CHECK(c.atomicsIssued > 0);
    CHECK_EQ(c.bytesWritten, static_cast<std::int64_t>(r.table.writeBytes()));
    CHECK_EQ(r.protocolErrors(), 0);
    const CocCounters cc = r.cocTotal();
    CHECK_EQ(cc.atomicsIn, c.atomicsIssued);
    CHECK_EQ(cc.atomicsOut, c.atomicsIssued);
    CHECK_EQ(cc.writesIn, c.writesIssued);
    CHECK_EQ(r.opcode(endpoints::NCBWrData), cc.writesOut + cc.atomicsOut);
}

TEST(coc_loop_small_buffers_drain) {
    // Tiny buffers force bypass, cancels and tx back-pressure; the loop must still drain.
    LoopRig r(std::string(kShared) + " out=atomic_f32", 4, true,
              "p_schedule_buffer_size=2 p_lock_table_capacity=2 p_tx_req_buf_capacity=1 p_bypass_fifo_size=1");
    CHECK(r.run());
    const CocCounters cc = r.cocTotal();
    CHECK(cc.bypassSchdFull + cc.bypassLockFull > 0);
    CHECK_EQ(r.coreTotal().bytesRead, static_cast<std::int64_t>(r.table.readBytes()));
    CHECK_EQ(r.protocolErrors(), 0);
}

TEST(coc_loop_zero_load_latency) {
    // One read from one core port. With a COC the response returns on the
    // COC's own link (without, on the interleaved one), so the paths differ;
    // the rx / tx buffer latencies must add exactly their cycles.
    auto latency = [](bool coc, const std::string &params = "") {
        ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
        SimKernel k;
        fab.elaborate(k);
        endpoints::NodeSet nodes(fab);
        NocPort *aic = fab.portsWithRole(Role::Requester)[0];
        auto &core = nodes.add<Probe>("core");
        nodes.bind(core, *aic);
        for (auto *m : fab.portsWithRole(Role::Memory))
            nodes.bind(nodes.add<endpoints::FixedLatencyMemory>("mem_" + m->info().name, 30.0), *m);
        if (coc) bindCocs(fab, nodes, MemParams::parse(params));
        nodes.finalize(k);
        core.send(readReq(aic->info().id, memoryIds(fab)[0], 1, 0, 256), 0);
        k.runUntil(nsToTicks(5000));
        CHECK_EQ(core.got.size(), std::size_t(1));
        return ticksToNs(core.got[0]->delivered);
    };
    const double off = latency(false), on = latency(true);
    const double slow = latency(true, "p_rx_req_buffer_lat=5 p_tx_req_buffer_lat=5 p_rx_dat_buffer_lat=5 "
                                      "p_tx_dat_buffer_lat=5");
    const double cyc = 1.0 / CocConfig().ghz;
    std::cout << "   zero-load read: " << off << " ns without COC, " << on << " ns with COC, " << slow
              << " ns with 5-cycle COC buffers" << std::endl;
    CHECK(std::abs(slow - on - 16 * cyc) <= cyc + 1e-6);
    CHECK(std::abs(on - off) < 20);
}

TEST(coc_protocol_spec_and_stats) {
    CHECK_THROWS(CoreWorkloadSpec::parse("workload=x coc=maybe"));
    auto s = CoreWorkloadSpec::parse("workload=a/b/gemm.cfg coc=on coc.p_lock_table_capacity=48");
    CHECK(s.cocEnabled());
    CHECK_EQ(s.cocParams().str("p_lock_table_capacity", ""), std::string("48"));
    CHECK(s.tag().find("_coc_p_lock_table_capacity48") != std::string::npos);
    CHECK(CoreWorkloadSpec::parse("workload=a/b/gemm.cfg").tag() ==
          CoreWorkloadSpec::parse("workload=a/b/gemm.cfg coc=off").tag());
    CHECK_THROWS(runSpec("cores=1 coc=on coc.p_tag_enable=1", kShared));

    auto off = runSpec("cores=4 memNs=40", kShared);
    auto off2 = runSpec("cores=4 memNs=40 coc=off", kShared);
    CHECK_EQ(text(off.stats), text(off2.stats));
    CHECK(!off.stats.has("cocNodes"));

    auto on = runSpec("cores=4 memNs=40 coc=on percoc=1", kShared);
    auto on2 = runSpec("cores=4 memNs=40 coc=on percoc=1", kShared);
    CHECK(on.drained);
    CHECK_EQ(text(on.stats), text(on2.stats));
    CHECK_EQ(on.stats.get("cocNodes"), 48.0);
    CHECK_EQ(on.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(on.stats.get("bytesRead"), on.stats.get("bytesReadExpected"));
    CHECK(on.stats.get("cocCoalesceSucc") > 0);
    CHECK(on.stats.get("cocReadBytesOut") <= on.stats.get("cocReadBytesIn"));
    CHECK(on.stats.has("coc0_ReadsIn"));
    CHECK(on.stats.get("dio3dTransactions") < off.stats.get("dio3dTransactions"));
}

TEST(coc_protocol_shipped_files) {
    const std::string core = CORESIM_DATA_DIR, mem = MEMSIM_DATA_DIR;
    auto spec = CoreWorkloadSpec::parse("workload=" + core + "/workloads/gemm_small.cfg corecfg=" + core +
                                        "/dv200_aicore.cfg cores=20 memNs=80 maxNs=2e6 coc=on coccfg=" + mem +
                                        "/dv200_coc.cfg");
    ring::MultiRingFabric fab(dv200(), ring::Mechanisms());
    auto r = runCoreWorkload(fab, spec, "", "t");
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("blocksCompleted"), 28.0);
    CHECK_EQ(r.stats.get("bytesRead"), r.stats.get("bytesReadExpected"));
    CHECK_EQ(r.stats.get("leakedFlits"), 0.0);
    std::cout << "   gemm_small on 20 cores with COC: " << r.stats.get("simulatedNs") << " ns, "
              << r.stats.get("cocReadsIn") << " core reads -> " << r.stats.get("cocReadsOut") << " HA reads"
              << std::endl;
}

TEST(coc_ncbwr_compack_alternates_subchannel) {
    const auto intlv = memsim::makeInterleaver(
        memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg"), 188);
    std::vector<std::uint64_t> port0Addrs, port1Addrs;
    for (std::uint64_t i = 0; i < 65536 && (port0Addrs.size() < 4 || port1Addrs.size() < 4); ++i) {
        const std::uint64_t a = 0x90C0000000ULL + i * 512ULL;
        try {
            const memsim::DawResult d = intlv->daw(a, 1);
            if (d.cobSuperPipeId != 0) continue;
            if (d.ioPortId == 0 && port0Addrs.size() < 4) port0Addrs.push_back(a);
            else if (d.ioPortId == 1 && port1Addrs.size() < 4) port1Addrs.push_back(a);
        } catch (const std::out_of_range &) {
        }
    }
    CHECK_EQ(port0Addrs.size(), std::size_t(4));
    CHECK_EQ(port1Addrs.size(), std::size_t(4));

    struct CoreResponder : TlmEndpoint {
        explicit CoreResponder(std::string n) : TlmEndpoint(std::move(n)) {}
        void send(TxnPtr t, Tick at) { submit(std::move(t), at); }
        const GlobalPortId &id() const { return ports_.at(0)->info().id; }
        void onReceive(TxnPtr t, Tick now) override {
            if (t->opcode == endpoints::DBIDResp || t->opcode == endpoints::CompDBIDResp) {
                auto wd = endpoints::makeTxn(Channel::DAT, endpoints::NCBWrData, id(), t->src, t->tag, 256);
                submit(std::move(wd), now);
            }
        }
        bool busy() const override { return pendingSends() > 0; }
    };

    struct Record {
        std::uint64_t addr;
        std::uint8_t subChannel;
    };
    std::vector<Record> ncbwrGot, compackGot;

    struct MemRecorder : TlmEndpoint {
        std::vector<Record> &ncbwr;
        std::vector<Record> &compack;
        MemRecorder(std::string n, std::vector<Record> &w, std::vector<Record> &a)
            : TlmEndpoint(std::move(n)), ncbwr(w), compack(a) {}
        void onReceive(TxnPtr t, Tick now) override {
            auto info = std::static_pointer_cast<endpoints::ReqInfo>(t->payload);
            switch (t->opcode) {
            case endpoints::WriteNoSnpFull:
            case endpoints::WriteNoSnp:
                submit(endpoints::makeTxn(Channel::RSP, endpoints::CompDBIDResp, t->dst, t->src, t->tag, 0), now);
                break;
            case endpoints::ReadNoSnp:
                submit(endpoints::makeTxn(Channel::DAT, endpoints::CompData, t->dst, t->src, t->tag,
                                          info ? info->size : 256),
                       now);
                break;
            case endpoints::NCBWrData: ncbwr.push_back({t->addr, t->subChannel}); break;
            case endpoints::CompAck: compack.push_back({t->addr, t->subChannel}); break;
            default: break;
            }
        }
        bool busy() const override { return pendingSends() > 0; }
    };

    ring::MultiRingFabric fab(dv200(), ring::Mechanisms::none());
    SimKernel k;
    fab.elaborate(k);
    endpoints::NodeSet nodes(fab);
    const auto mems = memoryIds(fab);
    NocPort *reqPort = nullptr;
    for (auto *p : fab.portsWithRole(Role::Requester)) {
        if (p->info().id.die == 1) {
            reqPort = p;
            break;
        }
    }
    CHECK(reqPort != nullptr);
    auto &core = nodes.add<CoreResponder>("core");
    nodes.bind(core, *reqPort);
    for (auto *m : fab.portsWithRole(Role::Memory))
        nodes.bind(nodes.add<MemRecorder>("mem_" + m->info().name, ncbwrGot, compackGot), *m);

    const MemParams cocParams = MemParams::parse("p_strict_order_en=true p_top_use_snp_channel_for_req=true");
    std::uint32_t cocIdx = 0;
    for (const ring::LinkDef &l : fab.topology().links) {
        if (!l.ioPort || l.die[l.topSide] != 1) continue;
        auto &e = nodes.adopt(memsim::createCocNode(cocParams, cocIdx++, nullptr, intlv, 1));
        for (std::uint32_t port : l.ports[l.topSide]) nodes.bind(e, *fab.port(GlobalPortId{1, port}));
        nodes.bind(e, *fab.port(GlobalPortId{1, *l.ioPort}));
    }
    nodes.finalize(k);

    std::uint64_t tag = 1;
    auto sendWrite = [&](std::uint64_t addr, Tick at) {
        auto info = std::make_shared<endpoints::ReqInfo>();
        info->requestId = tag;
        info->size = 256;
        info->kind = endpoints::ReqKind::Write;
        info->addr = addr;
        core.send(endpoints::makeTxn(Channel::REQ, endpoints::WriteNoSnpFull, core.id(), mems[0], tag++, 0, info), at);
    };
    Tick at = 0;
    for (std::uint64_t a : port0Addrs) {
        sendWrite(a, at);
        at += nsToTicks(10);
    }
    for (std::uint64_t a : port1Addrs) {
        sendWrite(a, at);
        at += nsToTicks(10);
    }
    for (std::uint64_t a : port0Addrs) {
        core.send(readReq(core.id(), mems[0], tag++, a, 256), at);
        at += nsToTicks(10);
    }
    for (std::uint64_t a : port1Addrs) {
        core.send(readReq(core.id(), mems[0], tag++, a, 256), at);
        at += nsToTicks(10);
    }

    int steps = 0;
    k.runUntil([&] {
        return ++steps % 64 == 0 && ncbwrGot.size() == 8 && compackGot.size() == 8 && !nodes.busy() &&
               fab.quiescent();
    }, nsToTicks(20000));

    CHECK_EQ(ncbwrGot.size(), std::size_t(8));
    CHECK_EQ(compackGot.size(), std::size_t(8));
    int wrSub[2] = {0, 0};
    int wrPort0Sub[2] = {0, 0};
    for (const auto &r : ncbwrGot) {
        CHECK(r.addr != 0);
        CHECK(r.subChannel < 2);
        wrSub[r.subChannel]++;
        if (intlv->daw(r.addr, 1).ioPortId == 0) wrPort0Sub[r.subChannel]++;
    }
    CHECK_EQ(wrSub[0], 4);
    CHECK_EQ(wrSub[1], 4);
    CHECK_EQ(wrPort0Sub[0], 2);
    CHECK_EQ(wrPort0Sub[1], 2);

    int ackSub[2] = {0, 0};
    for (const auto &r : compackGot) {
        CHECK(r.addr != 0);
        CHECK(r.subChannel < 2);
        ackSub[r.subChannel]++;
    }
    CHECK_EQ(ackSub[0], 4);
    CHECK_EQ(ackSub[1], 4);
}
