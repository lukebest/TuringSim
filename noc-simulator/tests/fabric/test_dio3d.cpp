// Unit tests of the 3DIO model (dio3d::Dio3d) against docs/external_impl/
// 04_3dio.md, driven through the fixed fabric::DieLink interface by stub NoC
// peers (no ring code involved).
#include "dio3d/Dio3d.h"
#include "graphs/ring/MultiDieTopology.h"
#include "test_main.h"
#include "test_paths.h"
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <sstream>

using namespace fabric;
using dio3d::Dio3d;
using dio3d::Dio3dConfig;

namespace {

// NoC side of one link port: configurable credits / reachability, records
// every flit handed over by the link.
struct StubPeer : LinkPeer {
    int window = 1000; // credits on every (channel, sub)
    bool reachable = true;
    struct Got {
        LinkFlit f;
        Tick at;
    };
    std::vector<Got> got;
    int credits(Channel, int) const override { return window; }
    void accept(LinkFlit f, Tick now) override { got.push_back({std::move(f), now}); }
    double costTo(const GlobalPortId &, Channel) const override { return reachable ? 1 : -1; }
};

// NoC commit side: sends queued flits into the link ports, at most one per
// (port, channel, sub) per cycle and only under link credits.
struct Driver : Clocked {
    Dio3d *io = nullptr;
    std::vector<std::deque<LinkFlit>> queue;
    std::map<const Transaction *, Tick> sentAt;
    std::function<void()> check; // optional per-cycle invariant
    void evaluate(Cycle) override {}
    void commit(Cycle) override;
    SimKernel *k = nullptr;
};

void Driver::commit(Cycle) {
    for (int p = 0; p < static_cast<int>(queue.size()); p++) {
        std::set<std::pair<int, int>> used;
        auto &q = queue[p];
        for (auto it = q.begin(); it != q.end();) {
            const Channel ch = it->txn->channel;
            const int sub = it->txn->subChannel;
            if (used.count({idx(ch), sub}) || io->port(p).credits(ch, sub) <= 0) {
                used.insert({idx(ch), sub}); // keep per-(ch, sub) order
                ++it;
                continue;
            }
            used.insert({idx(ch), sub});
            if (it->seq == 0) sentAt[it->txn.get()] = k->now();
            io->port(p).send(std::move(*it), k->now());
            it = q.erase(it);
        }
    }
    if (check) check();
}

struct Bench {
    SimKernel k;
    Dio3d io;
    std::vector<StubPeer> peers;
    Driver drv;
    Tick period;
    std::uint64_t nextId = 1;

    explicit Bench(const Dio3dConfig &cfg = {}, int src = 1, int tgt = 2)
        : io("3dio_t", cfg, src, tgt), peers(src + tgt), period(periodFromGHz(cfg.ghz)) {
        for (int p = 0; p < io.portCount(); p++) io.port(p).bind(&peers[p]);
        io.elaborate(k);
        drv.io = &io;
        drv.k = &k;
        drv.queue.resize(io.portCount());
        k.addClocked(k.addDomain("noc", cfg.ghz), &drv);
    }
    // Queues one transaction on `port`; DAT is split into 128 B link flits.
    TxnPtr send(int port, Channel ch, std::uint32_t dstPort, int sub = 0, std::uint32_t size = 0) {
        auto t = std::make_shared<Transaction>();
        t->id = nextId++;
        t->channel = ch;
        t->subChannel = static_cast<std::uint8_t>(sub);
        t->dst = GlobalPortId{0, dstPort};
        t->sizeBytes = size;
        const std::uint32_t n = ch == Channel::DAT ? std::max<std::uint32_t>(1, (size + 127) / 128) : 1;
        for (std::uint32_t s = 0; s < n; s++) {
            LinkFlit f;
            f.txn = t;
            f.seq = s;
            f.total = n;
            f.bytes = ch == Channel::DAT ? std::min<std::uint32_t>(128, size - s * 128) : 0;
            drv.queue[port].push_back(std::move(f));
        }
        return t;
    }
    void run(int cycles) { k.runUntil(k.now() + cycles * period); }
    std::size_t received() const {
        std::size_t n = 0;
        for (auto &p : peers) n += p.got.size();
        return n;
    }
    Stats stats() const {
        Stats s;
        io.collectStats(s);
        return s;
    }
};

std::string cfgPath() { return ft::dataDir() + "/dv200/parameter_base/3Dio.cfg"; }

} // namespace

TEST(dio3d_config_file_matches_documented_defaults) {
    const Dio3dConfig f = Dio3dConfig::load(cfgPath()), d;
    CHECK_EQ(f.ghz, d.ghz);
    CHECK_EQ(f.perfLogEnable, d.perfLogEnable);
    CHECK_EQ(f.perfInterval, d.perfInterval);
    CHECK_EQ(f.limitEnable, d.limitEnable);
    CHECK(f.rxBuf == d.rxBuf);
    CHECK(f.txBuf == d.txBuf);
    CHECK(f.pipeSize == d.pipeSize);
    CHECK(f.transLatency == d.transLatency);
    CHECK(f.rxTransLatency == d.rxTransLatency);
    CHECK_EQ(f.resourcePoolSize, d.resourcePoolSize);
    CHECK(f.tgtPortSelect == d.tgtPortSelect);
    CHECK(f.subChannels == d.subChannels);
    CHECK_EQ(f.botRxBufRR, d.botRxBufRR);
    CHECK_EQ(f.maxCredit2Noc, d.maxCredit2Noc);
    CHECK(f.cbusyRxThd == d.cbusyRxThd);
    CHECK(f.cbusyTxThd == d.cbusyTxThd);
    CHECK_EQ(f.cbusyEn, d.cbusyEn);
    CHECK_EQ(f.cbusyDatRxBufToDat, d.cbusyDatRxBufToDat);
    // 04_3dio.md 3.2 values and the derived link figures.
    CHECK_EQ(f.ghz, 2.5);
    CHECK_EQ(f.rxBuf[dio3d::Top][idx(Channel::REQ)], 7);
    CHECK_EQ(f.rxBuf[dio3d::Bottom][idx(Channel::DAT)], 12);
    CHECK_EQ(f.transitCycles(Channel::REQ), 9);
    CHECK_EQ(f.transitCycles(Channel::RSP), 10);
    CHECK_EQ(f.transitCycles(Channel::SNP), 9);
    CHECK_EQ(f.transitCycles(Channel::DAT), 10);
    CHECK_EQ(f.creditWindow(dio3d::Top, Channel::REQ), 7);
    CHECK_EQ(f.creditWindow(dio3d::Bottom, Channel::REQ), 7); // p_limit_enable: min(12, p_max_credit2NOC)
    Dio3dConfig nolimit = f;
    nolimit.limitEnable = false;
    CHECK_EQ(nolimit.creditWindow(dio3d::Bottom, Channel::REQ), 12);
    CHECK_EQ(Dio3dConfig::level(f.cbusyRxThd, 3), 0);
    CHECK_EQ(Dio3dConfig::level(f.cbusyRxThd, 4), 1);
    CHECK_EQ(Dio3dConfig::level(f.cbusyRxThd, 8), 2);
    CHECK_EQ(Dio3dConfig::level(f.cbusyRxThd, 12), 3);
    CHECK_EQ(Dio3dConfig::level(f.cbusyTxThd, 7), 3);
}

TEST(dio3d_config_rejects_invalid_and_unsupported) {
    CHECK_THROWS(Dio3dConfig::parse("p_unknown_key 1\n", "t"));
    CHECK_THROWS(Dio3dConfig::parse("p_frequency fast\n", "t"));
    CHECK_THROWS(Dio3dConfig::parse("p_req_pipe_size 0\n", "t"));
    CHECK_THROWS(Dio3dConfig::parse("p_tgt_port_select_strategy RANDOM\n", "t"));
    CHECK_THROWS(Dio3dConfig::parse("p_cbusy_thd_heavy 6\n", "t")); // heavy < middle
    CHECK_THROWS(Dio3dConfig::parse("p_3dio_has_xbar true\n", "t"));
    CHECK_THROWS(Dio3dConfig::parse("p_dat_flit_merge_enable true\n", "t"));
    CHECK_THROWS(Dio3dConfig::parse("p_sub_channel_cnt 1,2\n", "t"));
    CHECK(Dio3dConfig::parse("# comment\np_tgt_port_select_strategy MAXCREDIT\n", "t").tgtPortSelect ==
          dio3d::PortSelect::MaxCredit);
    CHECK_THROWS(Dio3d("x", Dio3dConfig{}, 2, 1)); // fewer tgt than src ports
    // The old transaction-level link key is gone.
    const auto dir = std::filesystem::temp_directory_path() / "dio3d_test_sys";
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "system.cfg") << "linkparam 2.5 32 32 40 64\n";
    CHECK_THROWS(ring::MultiDieTopology::load((dir / "system.cfg").string()));
}

TEST(dio3d_zero_load_transit_per_channel) {
    // Flit sent by the NoC at edge c reaches recvChiFlit at c+1 and leaves
    // sendChiFlit rx + trans + 1 cycles later (REQ/SNP 9, RSP/DAT 10).
    const Dio3dConfig cfg;
    for (int dir = 0; dir < 2; dir++)
        for (Channel ch : {Channel::REQ, Channel::RSP, Channel::SNP, Channel::DAT}) {
            Bench b;
            const int in = dir == 0 ? 0 : 1, out = dir == 0 ? 2 : 0;
            auto t = b.send(in, ch, dir == 0 ? 1 : 0, 0, ch == Channel::DAT ? 128 : 0);
            b.run(40);
            CHECK_EQ(b.peers[out].got.size(), std::size_t(1));
            const Tick dt = b.peers[out].got[0].at - b.drv.sentAt.at(t.get());
            CHECK_EQ(dt, (cfg.transitCycles(ch) + 1) * b.period);
            const Stats s = b.stats();
            CHECK_EQ(s.get(std::string("maxDio3dTransitCycles_") + channelName(ch)), double(cfg.transitCycles(ch)));
            CHECK(b.io.idle());
        }
}

TEST(dio3d_saturated_throughput_one_flit_per_cycle) {
    // The credit loop (rx latency + 1 + 1 crossing) is shorter than the 7
    // credits, so one input sustains one flit per cycle per (channel, sub).
    Bench b;
    const int n = 200;
    for (int i = 0; i < n; i++) b.send(0, Channel::REQ, static_cast<std::uint32_t>(i));
    b.run(n + 40);
    CHECK_EQ(b.received(), std::size_t(n));
    Tick first = std::numeric_limits<Tick>::max(), last = 0;
    for (int p : {1, 2})
        for (auto &g : b.peers[p].got) {
            first = std::min(first, g.at);
            last = std::max(last, g.at);
        }
    CHECK_EQ(last - first, (n - 1) * b.period);
    // Both bottom ports into the single top port: rx2pipe moves one flit per
    // cycle into the top pipe, round robin over the two inputs.
    Bench u;
    for (int i = 0; i < n; i++) u.send(1 + i % 2, Channel::REQ, 0);
    u.run(n + 40);
    CHECK_EQ(u.peers[0].got.size(), std::size_t(n));
    CHECK_EQ(u.peers[0].got.back().at - u.peers[0].got.front().at, (n - 1) * u.period);
}

TEST(dio3d_backpressure_and_credit_recovery) {
    Bench b;
    const Dio3dConfig &c = b.io.config();
    b.drv.check = [&] {
        for (int p = 0; p < b.io.portCount(); p++) {
            const dio3d::Side s = b.io.side(p);
            for (int ch = 0; ch < kChannelCount; ch++)
                for (int sub = 0; sub < c.subChannels[ch]; sub++) {
                    CHECK(b.io.occupancy(p, Channel(ch), sub, dio3d::RxBuf) <= c.creditWindow(s, Channel(ch)));
                    CHECK(b.io.occupancy(p, Channel(ch), sub, dio3d::PipeBuf) <= c.pipeSize[ch]);
                    CHECK(b.io.occupancy(p, Channel(ch), sub, dio3d::TxBuf) <= c.txBuf[s][ch]);
                }
        }
    };
    for (auto &p : b.peers) p.window = 0; // NoC refuses everything
    const int n = 100;
    std::vector<TxnPtr> sent;
    for (int i = 0; i < n; i++) sent.push_back(b.send(0, Channel::DAT, 2 * static_cast<std::uint32_t>(i), 1, 256));
    b.run(200);
    CHECK_EQ(b.received(), std::size_t(0));
    // Stalled at exactly tx + pipe + rx credits of the one (DAT, 1) path.
    CHECK_EQ(b.io.occupancy(1, Channel::DAT, 1, dio3d::TxBuf), c.txBuf[dio3d::Bottom][idx(Channel::DAT)]);
    CHECK_EQ(b.io.occupancy(1, Channel::DAT, 1, dio3d::PipeBuf), c.pipeSize[idx(Channel::DAT)]);
    CHECK_EQ(b.io.occupancy(0, Channel::DAT, 1, dio3d::RxBuf), c.creditWindow(dio3d::Top, Channel::DAT));
    CHECK_EQ(b.io.port(0).credits(Channel::DAT, 1), 0);
    CHECK_EQ(b.io.port(0).credits(Channel::DAT, 0), 7); // other sub-channel unaffected
    CHECK(b.stats().get("dio3dTxBlockedCycles") > 0);
    for (auto &p : b.peers) p.window = 1000;
    b.run(4 * n + 50);
    CHECK_EQ(b.peers[1].got.size(), std::size_t(2 * n));
    // No loss, per-path order kept, flits of a transaction consecutive.
    for (int i = 0; i < 2 * n; i++) {
        CHECK(b.peers[1].got[i].f.txn == sent[i / 2]);
        CHECK_EQ(b.peers[1].got[i].f.seq, std::uint32_t(i % 2));
        CHECK_EQ(b.peers[1].got[i].f.bytes, 128u);
    }
    CHECK(b.io.idle());
    CHECK_EQ(b.io.port(0).credits(Channel::DAT, 1), 7);
    const Stats s = b.stats();
    CHECK_EQ(s.get("dio3dDatBytes"), double(n * 256));
    CHECK_EQ(s.get("dio3dFlitsIn_DAT"), double(2 * n));
    CHECK_EQ(s.get("dio3dFlitsOut_DAT"), double(2 * n));
}

TEST(dio3d_port_select_interleave_and_maxcredit) {
    {
        // INTERLEAVE: (dst.port + 7 * dst.die) % reachable targets.
        Bench b;
        for (std::uint32_t p = 0; p < 20; p++) b.send(0, Channel::REQ, p);
        b.run(60);
        CHECK_EQ(b.peers[1].got.size(), std::size_t(10));
        for (auto &g : b.peers[1].got) CHECK_EQ(g.f.txn->dst.port % 2, 0u);
        for (auto &g : b.peers[2].got) CHECK_EQ(g.f.txn->dst.port % 2, 1u);
        // A target whose NoC side cannot reach the destination is skipped.
        Bench u;
        u.peers[1].reachable = false;
        for (std::uint32_t p = 0; p < 10; p++) u.send(0, Channel::REQ, p);
        u.run(60);
        CHECK_EQ(u.peers[2].got.size(), std::size_t(10));
    }
    Dio3dConfig mc;
    mc.tgtPortSelect = dio3d::PortSelect::MaxCredit;
    {
        // MAXCREDIT: the target with more NoC credits wins.
        Bench b(mc);
        b.peers[1].window = 1;
        b.peers[2].window = 5;
        for (int i = 0; i < 10; i++) b.send(0, Channel::REQ, 0);
        b.run(60);
        CHECK_EQ(b.peers[2].got.size(), std::size_t(10));
    }
    {
        // Equal credits: round robin per transaction, every flit of a
        // multi-flit transaction follows its first flit.
        Bench b(mc);
        auto a = b.send(0, Channel::DAT, 0, 0, 512);
        auto c = b.send(0, Channel::DAT, 0, 0, 512);
        b.run(60);
        CHECK_EQ(b.peers[1].got.size(), std::size_t(4));
        CHECK_EQ(b.peers[2].got.size(), std::size_t(4));
        for (auto &g : b.peers[1].got) CHECK(g.f.txn == a);
        for (auto &g : b.peers[2].got) CHECK(g.f.txn == c);
    }
}

TEST(dio3d_cbusy_levels) {
    // Requests towards bottom port 1 back up (pipe 6 + tx 2 >= tx heavy 7);
    // a response leaving the rx buffer of that port is stamped heavy.
    auto run = [](bool en) {
        Dio3dConfig cfg;
        cfg.cbusyEn = en;
        Bench b(cfg);
        b.peers[1].window = 0;
        for (int i = 0; i < 12; i++) b.send(0, Channel::REQ, 0);
        b.run(40);
        b.send(1, Channel::RSP, 0);
        b.run(40);
        CHECK_EQ(b.peers[0].got.size(), std::size_t(1));
        return std::make_pair(int(b.peers[0].got[0].f.cbusy), b.stats());
    };
    auto on = run(true);
    CHECK_EQ(on.first, 3);
    CHECK(on.second.get("dio3dCbusyLevel3") >= 1);
    auto off = run(false);
    CHECK_EQ(off.first, 0);
    CHECK_EQ(off.second.get("dio3dCbusyMarks"), 0.0);
    // Idle link: nothing stamped.
    Bench b;
    b.send(1, Channel::RSP, 0);
    b.run(40);
    CHECK_EQ(int(b.peers[0].got.at(0).f.cbusy), 0);
}

TEST(dio3d_idle_perf_sampling) {
    // p_perf_interval 2000: an idle link samples empty buffers at cycle 2000.
    Bench b;
    b.run(2100);
    CHECK(b.io.idle());
    std::ostringstream os;
    b.io.writeDetail(os);
    std::istringstream in(os.str());
    std::string line;
    int rows2000 = 0;
    while (std::getline(in, line)) {
        std::vector<std::string> f;
        std::stringstream ls(line);
        for (std::string x; std::getline(ls, x, ',');) f.push_back(x);
        CHECK_EQ(f.size(), std::size_t(13));
        CHECK(f[5] == "0" && f[6] == "0" && f[7] == "0");
        if (f[4] == "2000") rows2000++;
    }
    CHECK_EQ(rows2000, b.io.portCount() * kChannelCount);
    CHECK_EQ(b.io.detailHeader().substr(0, 15), std::string("link,port,side,"));
}
