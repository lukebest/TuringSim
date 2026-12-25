// Unit tests for srcfc_dfw (v2 reference tests + v3 L1.5 confirmed/timer/lsize tests).
#include "CoreProtocol.h"
#include "coresim/api/TaskTable.h"
#include "coresim/srcfc/SrcfcDfw.h"
#include "graphs/ring/MultiRingFabric.h"
#include "test_main.h"
#include "test_paths.h"
#include <random>
#include <vector>

namespace {

using namespace srcfc_dfw;

Params v2Defaults() {
    Params p;
    p.enabled = true;
    return p;
}

Params v3Defaults() {
    Params p;
    p.enabled = true;
    p.wq_at_dbid = true;
    p.mark_reset_l15 = true;
    p.ltmo_cycles = 96; // 64 ns at 1.5 GHz
    p.ltmode = 1;
    p.lsize = 2;
    return p;
}

constexpr uint32_t kDio = 0;

} // namespace

TEST(srcfc_dfw_level_of) {
    Params p; // 40/64/128, unit 8
    CHECK(level_of(p, 319) == 0);
    CHECK(level_of(p, 320) == 1);
    CHECK(level_of(p, 511) == 1);
    CHECK(level_of(p, 512) == 2);
    CHECK(level_of(p, 1023) == 2);
    CHECK(level_of(p, 1024) == 3);
    for (uint32_t c = 0; c <= 4095; ++c) {
        const uint32_t t = c >> 3;
        CHECK(level_of(p, c) == (t >= 128 ? 3u : t >= 64 ? 2u : t >= 40 ? 1u : 0u));
    }
}

TEST(srcfc_dfw_dio_monitor) {
    Params p;
    DioMonitor d;
    d.on_read_dat();
    CHECK(d.owed_beats() == 0);
    d.on_read_req(p, 1);
    d.on_read_req(p, 8);
    CHECK(d.owed_beats() == 9);
    for (int i = 0; i < 9; ++i) d.on_read_dat();
    CHECK(d.owed_beats() == 0);
    d.on_read_req(p, 4000);
    d.on_read_req(p, 200);
    CHECK(d.owed_beats() == 4095);
    CHECK(d.level(p) == 3);
}

TEST(srcfc_dfw_read_beats_512) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    CHECK(c.read_kind(0) == Kind::DioRead);
    for (int i = 0; i < 3; ++i) {
        CHECK(c.can_issue_read(0, 8));
        c.on_issue_read(0, 8);
    }
    CHECK(c.rd_inflight(0) == 24);
    CHECK(c.rd_pool_used() == 0);
    CHECK(c.can_issue_read(0, 8));
    c.on_issue_read(0, 8);
    CHECK(c.rd_pool_used() == 8);
    for (int i = 0; i < 23; ++i) {
        CHECK(c.can_issue_read(0, 8));
        c.on_issue_read(0, 8);
    }
    CHECK(c.rd_pool_used() == 192);
    CHECK(!c.can_issue_read(0, 8));
    CHECK(!c.can_issue_read(0, 1));
    for (int i = 0; i < 3; ++i) c.on_issue_read(1, 8);
    CHECK(c.can_issue_read(1, 1) == false);
    c.on_read_done(0, Kind::DioRead, 8);
    CHECK(c.rd_pool_used() == 184);
    CHECK(c.invariant_ok());
}

TEST(srcfc_dfw_read_beats_64_and_straddle) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    for (int i = 0; i < 24; ++i) {
        CHECK(c.can_issue_read(2, 1));
        c.on_issue_read(2, 1);
    }
    CHECK(c.rd_pool_used() == 0);
    c.reset(v2Defaults());
    c.on_issue_read(3, 8);
    c.on_issue_read(3, 8);
    c.on_issue_read(3, 1); // 17 beats
    CHECK(c.can_issue_read(3, 8));
    c.on_issue_read(3, 8);
    CHECK(c.rd_pool_used() == 1);
    CHECK(c.invariant_ok());
    c.on_read_done(3, Kind::DioRead, 8);
    CHECK(c.rd_pool_used() == 0);
    CHECK(c.rd_inflight(3) == 17);
}

TEST(srcfc_dfw_hold_gate) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    for (int i = 0; i < 3; ++i) c.on_issue_read(0, 8);
    c.on_read_beat(0, 1, kDio);
    CHECK(c.can_issue_read(0, 8)); // not visible before end_cycle
    Latch l = c.end_cycle();
    CHECK(l.busy);
    CHECK(l.loads == 1);
    CHECK(c.hold(0) == 4);
    CHECK(!c.can_issue_read(0, 8));
    c.on_read_done(0, Kind::DioRead, 8);
    CHECK(c.can_issue_read(0, 8)); // private room never gated
    int open_at = -1;
    for (int i = 0; i < 400 && open_at < 0; ++i) {
        c.begin_cycle();
        if (c.gate_open(0)) open_at = i;
    }
    CHECK(open_at == 191); // 4 strobes x 48 cycles
}

TEST(srcfc_dfw_coc_beats_do_not_gate) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    c.on_read_beat(0, 3, kSrcCocL15);
    c.end_cycle();
    CHECK(c.hold(0) == 0);
    CHECK(c.mark(0));
    CHECK(c.confirmed(0));
}

TEST(srcfc_dfw_mark_classes) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    CHECK(c.on_read_beat(4, 0, kSrcCocL15));
    CHECK(!c.on_read_beat(4, 0, kSrcCocL15));
    CHECK(c.read_kind(4) == Kind::L15Read);
    CHECK(c.read_kind(5) == Kind::DioRead);
    CHECK(c.on_read_beat(4, 0, kDio));
    CHECK(c.read_kind(4) == Kind::DioRead);
    Params r = v2Defaults();
    r.mark_reset_l15 = true;
    c.reset(r);
    CHECK(c.read_kind(0) == Kind::L15Read);
    Params off = v2Defaults();
    off.lwin = 0;
    c.reset(off);
    c.on_read_beat(4, 0, kSrcCocL15);
    CHECK(c.read_kind(4) == Kind::DioRead);
}

TEST(srcfc_dfw_l15_window_and_pool) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    c.on_read_beat(0, 0, kSrcCocL15);
    c.on_read_beat(1, 0, kSrcCocL15);
    CHECK(c.weight(Kind::L15Read, 1) == 3);
    CHECK(c.weight(Kind::L15Read, 8) == 8);
    for (int i = 0; i < 11; ++i) {
        CHECK(c.can_issue_read(0, 1));
        CHECK(c.on_issue_read(0, 1) == Kind::L15Read);
    }
    CHECK(c.l15_inflight(0) == 33);
    CHECK(c.l15_pool_used() == 1);
    for (int i = 0; i < 11; ++i) {
        CHECK(c.can_issue_read(0, 1));
        c.on_issue_read(0, 1);
    }
    CHECK(c.l15_pool_used() == 34);
    CHECK(!c.can_issue_read(0, 1));
    CHECK(c.l15_inflight(0) == 66);
    CHECK(c.can_issue_read(1, 1));
    CHECK(c.rd_inflight(0) == 0);
    for (int i = 0; i < 4; ++i) {
        CHECK(c.can_issue_read(1, 8));
        c.on_issue_read(1, 8);
    }
    CHECK(c.l15_inflight(1) == 32);
    CHECK(!c.can_issue_read(1, 8));
    CHECK(c.invariant_ok());
    Params np = v2Defaults();
    np.lpool = 0;
    c.reset(np);
    c.on_read_beat(0, 0, kSrcCocL15);
    for (int i = 0; i < 4; ++i) c.on_issue_read(0, 8);
    CHECK(!c.can_issue_read(0, 1));
}

TEST(srcfc_dfw_release_uses_issue_class) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    const Kind k1 = c.on_issue_read(0, 8);
    c.on_read_beat(0, 0, kSrcCocL15);
    const Kind k2 = c.on_issue_read(0, 8);
    CHECK(k1 == Kind::DioRead);
    CHECK(k2 == Kind::L15Read);
    c.on_read_done(0, k1, 8);
    CHECK(c.rd_inflight(0) == 0);
    CHECK(c.l15_inflight(0) == 8);
    c.on_read_done(0, k2, 8);
    CHECK(c.l15_inflight(0) == 0);
    CHECK(c.invariant_ok());
}

TEST(srcfc_dfw_write_window_and_borrow) {
    DfwCore<8> c;
    c.reset(v2Defaults());
    for (int i = 0; i < 4; ++i) {
        CHECK(c.can_issue_write(0, 8));
        c.on_issue_write(0, 8);
    }
    CHECK(c.wr_inflight(0) == 32);
    CHECK(c.wr_unsent() == 32);
    CHECK(c.can_issue_write(0, 8));
    for (int i = 0; i < 4; ++i) c.on_issue_write(0, 8);
    CHECK(c.wr_unsent() == 64);
    CHECK(c.can_issue_write(0, 8)); // wq == wbusy still borrows
    c.on_issue_write(0, 8);
    CHECK(c.wr_unsent() == 72);
    CHECK(!c.can_issue_write(0, 8)); // wq > wbusy
    CHECK(c.can_issue_write(1, 8));  // private room on another link
    for (int i = 0; i < 8; ++i) c.on_write_beat_sent();
    CHECK(c.can_issue_write(0, 8));
    c.reset(v2Defaults());
    for (uint32_t l = 0; l < 8; ++l)
        for (int i = 0; i < 6; ++i) c.on_issue_write(l, 8); // 384 beats
    for (int i = 0; i < 400; ++i) c.on_write_beat_sent();
    CHECK(c.wr_total() == 384);
    CHECK(!c.can_issue_write(0, 1));
    c.on_write_done(3, 8);
    CHECK(c.wr_total() == 376);
    CHECK(c.can_issue_write(0, 8));
    CHECK(c.invariant_ok());
    Params nb = v2Defaults();
    nb.wtot = 0;
    c.reset(nb);
    for (int i = 0; i < 4; ++i) c.on_issue_write(0, 8);
    CHECK(!c.can_issue_write(0, 1));
    Params db = v2Defaults();
    db.wq_at_dbid = true;
    c.reset(db);
    for (int i = 0; i < 9; ++i) c.on_issue_write(0, 8);
    CHECK(c.wr_unsent() == 0);
    CHECK(c.can_issue_write(0, 8));
    for (int i = 0; i < 9; ++i) c.on_write_dbid(8);
    CHECK(c.wr_unsent() == 72);
    CHECK(!c.can_issue_write(0, 8));
    c.reset(v2Defaults());
    c.on_write_dbid(8);
    CHECK(c.wr_unsent() == 0);
}

TEST(srcfc_dfw_txn_table) {
    TxnTable t;
    t.add(7, 5, Kind::L15Read, 8);
    t.add(9, 2, Kind::Write, 8);
    for (int i = 0; i < 7; ++i) {
        auto b = t.on_read_beat(7);
        CHECK(b.tracked);
        CHECK(!b.last);
        CHECK(b.e.link == 5);
    }
    auto b = t.on_read_beat(7);
    CHECK(b.last);
    CHECK(b.e.kind == Kind::L15Read);
    CHECK(b.e.beats == 8);
    CHECK(!t.on_read_beat(9).tracked);
    TxnTable::Entry e;
    CHECK(t.on_write_comp(9, e));
    CHECK(e.link == 2);
    CHECK(!t.on_write_comp(9, e));
    CHECK(t.size() == 0);
}

TEST(srcfc_dfw_v3_confirmed_timer_and_lsize) {
    DfwCore<8> c;
    c.reset(v3Defaults());

    // After v3 reset: marks are L1.5, nothing confirmed, nothing armed.
    for (uint32_t g = 0; g < 8; ++g) {
        CHECK(c.mark(g));
        CHECK(!c.confirmed(g));
        CHECK(!c.armed(g));
    }

    // lsize=2 on unconfirmed group: 64B (1 beat) -> L15, 128B/256B/512B (>=2 beats) -> DioRead.
    CHECK(c.read_kind(0, 1) == Kind::L15Read);
    CHECK(c.read_kind(0, 2) == Kind::DioRead);
    CHECK(c.read_kind(0, 4) == Kind::DioRead);
    CHECK(c.read_kind(0, 8) == Kind::DioRead);

    // Issuing a 128B read on unconfirmed group 1 goes to 3DIO and does NOT arm timer.
    CHECK(c.on_issue_read(1, 2) == Kind::DioRead);
    CHECK(!c.armed(1));

    // Issuing a 64B read on unconfirmed group 0 goes to L1.5 and arms timer for prescaler + 96.
    c.begin_cycle(); // prescaler == 1
    CHECK(c.on_issue_read(0, 1) == Kind::L15Read);
    CHECK(c.armed(0));

    // Second 64B read on group 0 keeps original deadline (does not push deadline out).
    for (int i = 0; i < 50; ++i) c.begin_cycle(); // prescaler == 51
    CHECK(c.expire_timers() == 0);
    CHECK(c.on_issue_read(0, 1) == Kind::L15Read);
    for (int i = 0; i < 45; ++i) c.begin_cycle(); // prescaler == 96 (< 97)
    CHECK(c.expire_timers() == 0);
    CHECK(c.mark(0));
    c.begin_cycle(); // prescaler == 97 == 1 + 96 -> expires!
    CHECK(c.expire_timers() == 1);
    CHECK(!c.mark(0));
    CHECK(!c.confirmed(0));
    CHECK(!c.armed(0));
    CHECK(c.read_kind(0, 1) == Kind::DioRead); // flipped to 3DIO

    // Group 2: 64B read arms timer, then COC-marked DAT arrives before timeout -> disarms & confirms.
    CHECK(c.on_issue_read(2, 1) == Kind::L15Read);
    CHECK(c.armed(2));
    CHECK(!c.on_read_beat(2, 0, kSrcCocL15)); // mark already true -> no flip
    CHECK(c.mark(2));
    CHECK(c.confirmed(2));
    CHECK(!c.armed(2));

    // Now group 2 is confirmed: 128B/512B reads go to L1.5 AND ltmode=1 does NOT arm timer.
    CHECK(c.read_kind(2, 2) == Kind::L15Read);
    CHECK(c.read_kind(2, 8) == Kind::L15Read);
    CHECK(c.on_issue_read(2, 8) == Kind::L15Read);
    CHECK(!c.armed(2)); // ltmode=1 skips arming for confirmed group

    // Unmarked DAT on confirmed group 2 flips to 3DIO and clears confirmed.
    CHECK(c.on_read_beat(2, 1, kDio));
    CHECK(!c.mark(2));
    CHECK(!c.confirmed(2));

    // Clean up all issued reads using their recorded issue kinds.
    c.on_read_done(1, Kind::DioRead, 2);
    c.on_read_done(0, Kind::L15Read, 1);
    c.on_read_done(0, Kind::L15Read, 1);
    c.on_read_done(2, Kind::L15Read, 1);
    c.on_read_done(2, Kind::L15Read, 8);
    CHECK(c.invariant_ok());
    CHECK(c.total_residual() == 0);
}

TEST(srcfc_dfw_random_invariant) {
    Params p = v3Defaults();
    p.hold_div = 1;
    p.ltmo_cycles = 4;
    p.ltmode = 0; // exercise timer expiry under random beats as well
    DfwCore<8> c;
    c.reset(p);
    std::mt19937 rng(0x5EED1234u);
    struct Out {
        uint32_t link;
        Kind kind;
        uint32_t beats;
    };
    std::vector<Out> rd, wr;
    uint64_t borrows = 0, l15 = 0, timeouts = 0;
    for (int step = 0; step < 20000; ++step) {
        c.begin_cycle();
        timeouts += c.expire_timers();
        for (int k = 0; k < 3; ++k) {
            const uint32_t L = rng() % 8;
            const uint32_t beats = (rng() % 3 == 0) ? 1 : ((rng() % 2 == 0) ? 2 : 8);
            if (rng() % 2) {
                if (c.can_issue_read(L, beats)) {
                    if (c.read_kind(L, beats) == Kind::DioRead && c.rd_inflight(L) + beats > p.priv) ++borrows;
                    const Kind kd = c.on_issue_read(L, beats);
                    if (kd == Kind::L15Read) ++l15;
                    rd.push_back({L, kd, beats});
                }
            } else if (c.can_issue_write(L, beats)) {
                c.on_issue_write(L, beats);
                c.on_write_dbid(beats);
                wr.push_back({L, Kind::Write, beats});
            }
        }
        for (int k = 0; k < 3; ++k) {
            const uint32_t L = rng() % 8;
            if (step % 20 < 12) c.on_read_beat(L, rng() % 4, rng() % 3 == 0 ? kSrcCocL15 : kDio);
            c.on_write_beat_sent();
            if (!rd.empty() && rng() % 2) {
                const size_t i = rng() % rd.size();
                c.on_read_done(rd[i].link, rd[i].kind, rd[i].beats);
                rd.erase(rd.begin() + static_cast<std::ptrdiff_t>(i));
            }
            if (!wr.empty() && rng() % 2) {
                const size_t i = rng() % wr.size();
                c.on_write_done(wr[i].link, wr[i].beats);
                wr.erase(wr.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
        c.end_cycle();
        CHECK(c.invariant_ok());
    }
    for (auto &o : rd) c.on_read_done(o.link, o.kind, o.beats);
    for (auto &o : wr) c.on_write_done(o.link, o.beats);
    while (c.wr_unsent() > 0) c.on_write_beat_sent();
    CHECK(c.invariant_ok());
    CHECK(c.total_residual() == 0);
    CHECK(borrows > 0);
    CHECK(l15 > 0);
    CHECK(timeouts > 0);
}

namespace {

CoreRunResult runDv200Dfw(const std::string &extraSpec, const std::string &workloadText) {
    static auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;
    const std::string specStr = "workload=inline cores=4 corecfg=" + core + "/dv200_aicore.cfg mem=ha hacfg=" + mem +
                                "/dv200_hha.cfg l2cfg=" + mem + "/dv200_l2buffer.cfg hbmcfg=" + mem +
                                "/dv200_hbm.cfg coc=on coccfg=" + mem + "/dv200_coc.cfg intlv=daw dawcfg=" + mem +
                                "/dv200_daw.cfg daw.msd_window_base=0x8000000000 " + extraSpec;
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(topo, ring::Mechanisms::none());
    return runCoreWorkload(fab, spec, coresim::TaskTable::parse(workloadText), spec.coreParams(), "", "dfw_test");
}

} // namespace

TEST(srcfc_dfw_dv200_read_write_invariants) {
    const std::string wl =
        "microbench id=0 kernel=nz a=0x90c0000000 c=0x90d0000000 req=256 stride=512 "
        "rd_tile=8192 wr_tile=8192 rd=16384 wr=16384 block_dim=4\n";
    auto r = runDv200Dfw("dfw=on", wl);
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("dfwPoolMismatch"), 0.0);
    CHECK_EQ(r.stats.get("dfwTxnResidual"), 0.0);
    CHECK_EQ(r.stats.get("dfwResidual"), 0.0);
    CHECK_EQ(r.stats.get("dfwOwedBeatsEnd"), 0.0);
    CHECK(r.stats.get("dfwWqMax") > 0.0);
    CHECK(r.stats.get("dfwLvHist0") + r.stats.get("dfwLvHist1") + r.stats.get("dfwLvHist2") +
              r.stats.get("dfwLvHist3") >
          0.0);
    CHECK_EQ(r.stats.get("dfwL15BeatsMarked"), 0.0);
    CHECK_EQ(r.stats.get("dfwL15Timeouts"), 0.0);
    CHECK_EQ(r.stats.get("dfwMispredict"), 0.0);
}

TEST(srcfc_dfw_dv200_coc_l15_mark) {
    const std::string wl =
        "microbench id=0 kernel=nz a=0x90c0000000 req=256 stride=512 rd_tile=8192 rd=65536 block_dim=4\n";
    auto r = runDv200Dfw("coc.p_tag_enable=1 coc.p_tag_always_hit=1 dfw=on", wl);
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("dfwPoolMismatch"), 0.0);
    CHECK_EQ(r.stats.get("dfwTxnResidual"), 0.0);
    CHECK_EQ(r.stats.get("dfwResidual"), 0.0);
    CHECK_EQ(r.stats.get("dfwOwedBeatsEnd"), 0.0);
    CHECK(r.stats.get("dfwL15BeatsMarked") > 0.0);
    CHECK(r.stats.get("dfwL15Issues") > 0.0);
}

TEST(srcfc_dfw_dv200_v2_lwin_equivalence) {
    const std::string wl =
        "microbench id=0 kernel=nz a=0x90c0000000 req=256 stride=512 rd_tile=4096 rd=8192 block_dim=4\n";
    auto a = runDv200Dfw("dfw=on dfw.lpred=1 dfw.lwin=32", wl);
    auto b = runDv200Dfw("dfw=on dfw.lpred=1 dfw.lwin=0", wl);
    CHECK(a.drained && b.drained);
    CHECK_EQ(a.stats.get("dfwMarkFlips"), 0.0);
    CHECK_EQ(a.stats.get("dfwL15Issues"), 0.0);
    CHECK_EQ(a.stats.get("simulatedNs"), b.stats.get("simulatedNs"));
    CHECK_EQ(a.stats.get("readsCompleted"), b.stats.get("readsCompleted"));
}

TEST(srcfc_dfw_dv200_64b_timeout) {
    const std::string wl =
        "microbench id=0 kernel=nz a=0x90c0000000 req=64 stride=512 rd_tile=1024 rd=2048 block_dim=4\n";
    auto r = runDv200Dfw("dfw=on", wl);
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("dfwPoolMismatch"), 0.0);
    CHECK_EQ(r.stats.get("dfwTxnResidual"), 0.0);
    CHECK_EQ(r.stats.get("dfwResidual"), 0.0);
    CHECK_EQ(r.stats.get("dfwOwedBeatsEnd"), 0.0);
    CHECK(r.stats.get("dfwL15Timeouts") > 0.0);
    CHECK(r.stats.get("dfwMarkFlips") > 0.0);
}

// l15open: on a group confirmed as L1.5, reads of at most l15_open beats skip
// the window. Larger reads, unconfirmed groups, and l15_open 0 stay windowed.
TEST(srcfc_dfw_l15_open_confirmed_group) {
    Params p = v3Defaults();
    p.l15_open = 2;
    p.lpool = 0;
    DfwCore<8> c;
    c.reset(p);
    // One beat stays inside lsize, so an unconfirmed group still classifies it
    // as L1.5. Eight beats would be pushed to the 3DIO window by the size gate.
    CHECK(c.read_kind(0, 1) == Kind::L15Read);
    CHECK(!c.confirmed(0));
    // Admission looks at the occupancy before the new request: each one-beat
    // read weighs lfloor (3), so the eleventh takes the window from 30 to 33 and
    // the twelfth, seeing 33 >= lwin, is refused when there is no pool to borrow.
    for (int i = 0; i < 11; ++i) {
        CHECK(c.can_issue_read(0, 1));
        CHECK(c.on_issue_read(0, 1) == Kind::L15Read);
    }
    CHECK(!c.can_issue_read(0, 1)); // unconfirmed: lwin still binds, lpool is 0
    c.on_read_beat(0, 0, kSrcCocL15);
    CHECK(c.confirmed(0));
    CHECK(c.can_issue_read(0, 1));  // one beat: within l15_open, admitted past the window
    CHECK(!c.can_issue_read(0, 8)); // eight beats: above l15_open, still windowed
    CHECK(c.on_issue_read(0, 1) == Kind::L15Read);
    CHECK(c.invariant_ok());

    p.l15_open = 0;
    c.reset(p);
    c.on_read_beat(0, 0, kSrcCocL15);
    for (int i = 0; i < 4; ++i) c.on_issue_read(0, 8);
    CHECK(!c.can_issue_read(0, 1)); // flag off: a confirmed group is windowed too
}

// lt: the read ceiling starts open and shrinks only while completions stay at least as fast.
// The first slower interval reopens the last step and holds. Clamped to [pool, pool_max].
TEST(srcfc_dfw_pool_tracks_read_latency) {
    Params p = v3Defaults();
    p.lat_target = 2; // hold for two intervals after a step that lost rate
    p.pool_max = 192 + 32;
    p.pool_step = 16;
    p.pool_int = 4;
    DfwCore<8> c;
    c.reset(p);
    CHECK(c.pool_cap() == p.pool_max);

    // The first interval only records the rate, so the ceiling stays open.
    for (int i = 0; i < 4; ++i) c.on_read_latency(100);
    CHECK(c.pool_cap() == p.pool_max);

    // Completions stay just as fast: the ceiling shrinks, and stops at the floor.
    for (int i = 0; i < 4; ++i) c.on_read_latency(100);
    CHECK(c.pool_cap() == p.pool_max - 16);
    for (int i = 0; i < 4; ++i) c.on_read_latency(100);
    CHECK(c.pool_cap() == p.pool);

    // A slower interval reopens the last step and holds there.
    for (int i = 0; i < 4; ++i) c.on_read_latency(150);
    CHECK(c.pool_cap() == p.pool + 16);
    for (int i = 0; i < 8; ++i) c.on_read_latency(100); // held even though fast again
    CHECK(c.pool_cap() == p.pool + 16);

    // Admission borrows against the ceiling that is open right now.
    c.reset(p);
    for (int i = 0; i < 8; ++i) c.on_read_latency(100); // record, then one step down
    CHECK(c.pool_cap() == p.pool_max - 16);
    while (c.can_issue_read(0, 8)) c.on_issue_read(0, 8);
    CHECK(c.rd_pool_used() == p.pool_max - 16);
    CHECK(c.invariant_ok());

    // No target: the ceiling stays put however the reads behave.
    p.lat_target = 0;
    c.reset(p);
    for (int i = 0; i < 20; ++i) c.on_read_latency(1);
    CHECK(c.pool_cap() == p.pool);
}


// wt: the shared write ceiling starts open and only closes once this core's own write latency
// has grown past its baseline. With wt unset the ceiling never moves.
TEST(srcfc_dfw_write_ceiling_tracks_write_latency) {
    Params p = v3Defaults();
    p.wlat_target = 2;
    p.wtot_max = p.wtot + 32;
    p.pool_step = 16;
    p.pool_int = 4;
    DfwCore<8> c;
    c.reset(p);
    CHECK(c.wtot_cap() == p.wtot_max);

    for (int i = 0; i < 4; ++i) c.on_write_latency(100); // rate only
    CHECK(c.wtot_cap() == p.wtot_max);
    for (int i = 0; i < 4; ++i) c.on_write_latency(100); // still as fast: step down
    CHECK(c.wtot_cap() == p.wtot_max - 16);
    for (int i = 0; i < 4; ++i) c.on_write_latency(150); // slower: reopen and hold
    CHECK(c.wtot_cap() == p.wtot_max);

    // A write past the private window borrows against the open ceiling, not wtot.
    while (c.can_issue_write(0, 8)) c.on_issue_write(0, 8);
    CHECK(c.wr_total() == p.wtot_max);
    CHECK(c.invariant_ok());

    p.wlat_target = 0;
    c.reset(p);
    for (int i = 0; i < 20; ++i) c.on_write_latency(1);
    CHECK(c.wtot_cap() == p.wtot);
}

TEST(srcfc_dfw_bridge_per_channel_no_req_dat_deadlock) {
    // Regression test: flooding writes past HomeAgent lockTable + rxReqBuffer must not
    // deadlock REQ against DAT (NCBWrData) inside Bridge::drain().
    const std::string wl =
        "microbench id=0 kernel=aic_access a=0x90c0000000 c=0x90c0000000 req=256 stride=256 "
        "wr_tile=4096 rd=0 wr=16384 instr_offset=0x1000 loop=1 block_dim=4 block_offset=0 "
        "stride_backward=1 stride_backward_unit=256 out=write\n";
    // p_lock_table_capacity is per L2 slice now, so pin the per-pipeline table to 1 directly.
    auto r = runDv200Dfw("ha.p_lock_table_per_pipe=1 ha.p_rx_req_buffer_depth=2 maxNs=200000", wl);
    CHECK(r.drained);
    CHECK_EQ(r.stats.get("bytesWritten"), r.stats.get("bytesWrittenExpected"));
    CHECK(r.stats.get("haRxFull") > 0.0 || r.stats.get("haLockFull") > 0.0);
}

TEST(srcfc_dfw_lock_level_decoupled) {
    Params p = v2Defaults();
    p.priv = 1000;
    p.pool = 1000;
    p.lcred = 2;
    p.lborrow = 2;
    p.lgate = 2;
    p.l15_free = false;
    DfwCore<8> c;
    c.reset(p);
    // The 3DIO owed-beat level feeds the read gate only; it must not move the lock level.
    c.on_read_beat(0, 3, kDio);
    c.end_cycle();
    CHECK(c.level(0) == 3);
    CHECK(c.lock_level(0) == 0);
    CHECK(c.can_issue_read(0, 1));
    c.on_issue_read(0, 1);
    CHECK(c.can_issue_read(0, 1));
    c.on_issue_read(0, 1);
    // Two requests in flight == lcred; two more may borrow only below lgate.
    CHECK(c.lock_ok(0));
    c.on_lock_level(0, 2);
    CHECK(c.lock_ok(0)); // latched only at end_cycle
    c.end_cycle();
    CHECK(c.lock_level(0) == 2);
    CHECK(!c.lock_ok(0));
    c.on_lock_level(0, 1);
    c.end_cycle();
    CHECK(c.lock_ok(0));
    // Read beats (non-COC) still leave the lock level alone.
    c.on_read_beat(1, 2, kDio);
    c.end_cycle();
    CHECK(c.level(1) == 2);
    CHECK(c.lock_level(1) == 0);
    // Write levels use the same independent latch.
    c.on_write_level(2, 3);
    c.end_cycle();
    CHECK(c.lock_level(2) == 3);
    CHECK(c.lock_level(0) == 1);
    // lgate controls borrowing on the independent lock level.
    Params g = p;
    g.wcnt = 1;
    g.wgate = 2;
    g.wgate_tmo = 0;
    c.reset(g);
    CHECK(c.lock_ok_write(0));
    c.on_write_level(0, 2);
    c.end_cycle();
    CHECK(!c.lock_ok_write(0));
    c.on_write_level(0, 1);
    c.end_cycle();
    CHECK(c.lock_ok_write(0));
    CHECK(c.invariant_ok());
}

TEST(srcfc_dfw_dv200_source_read_merge) {
    const std::string wl =
        "microbench id=0 kernel=aic_access a=0x90c0000000 req=64 stride=4096 rd_tile=128 rd=256 "
        "block_dim=4 stride_backward=1 stride_backward_unit=64\n";
    auto plain = runDv200Dfw("dfw=on", wl);
    auto merged = runDv200Dfw("dfw=on dfw.merge=512", wl);
    CHECK(plain.drained && merged.drained);
    CHECK_EQ(plain.stats.get("bytesRead"), merged.stats.get("bytesRead"));
    CHECK_EQ(plain.stats.get("readsCompleted"), merged.stats.get("readsCompleted"));
    CHECK_EQ(plain.stats.get("readsCompleted"), 16.0);
    CHECK_EQ(plain.stats.get("cocReadsIn"), 16.0);
    CHECK_EQ(merged.stats.get("cocReadsIn"), 8.0);
    CHECK_EQ(merged.stats.get("dfwPoolMismatch"), 0.0);
    CHECK_EQ(merged.stats.get("dfwTxnResidual"), 0.0);
    CHECK_EQ(merged.stats.get("dfwResidual"), 0.0);
}

TEST(srcfc_dfw_dv200_source_read_merge_l15) {
    const std::string wl =
        "microbench id=0 kernel=aic_access a=0x90c0000000 req=64 stride=4096 rd_tile=128 rd=256 "
        "block_dim=4 stride_backward=1 stride_backward_unit=64\n";
    auto merged = runDv200Dfw("coc.p_tag_enable=1 coc.p_tag_always_hit=1 dfw=on dfw.merge=512", wl);
    CHECK(merged.drained);
    CHECK_EQ(merged.stats.get("bytesRead"), 1024.0);
    CHECK_EQ(merged.stats.get("readsCompleted"), 16.0);
    CHECK_EQ(merged.stats.get("cocTagHit"), 8.0);
    CHECK_EQ(merged.stats.get("dfwL15BeatsMarked"), 16.0);
    CHECK_EQ(merged.stats.get("dfwPoolMismatch"), 0.0);
    CHECK_EQ(merged.stats.get("dfwTxnResidual"), 0.0);
    CHECK_EQ(merged.stats.get("dfwResidual"), 0.0);
}

TEST(srcfc_dfw_write_data_cap) {
    Params p = v2Defaults();
    p.wwin = 1000;
    p.wq_at_dbid = true;
    p.wq_cap = 16;
    DfwCore<8> c;
    c.reset(p);
    CHECK(c.can_issue_write(0, 8));
    c.on_issue_write(0, 8);
    CHECK(c.can_issue_write(0, 8));
    c.on_issue_write(0, 8);
    CHECK(!c.can_issue_write(0, 8)); // 16 beats outstanding
    c.on_write_dbid(8);
    c.on_write_done(0, 8); // moves 8 from in-flight REQ to unsent data
    CHECK(!c.can_issue_write(0, 8)); // still 16 beats outstanding
    for (int i = 0; i < 8; ++i) c.on_write_beat_sent();
    CHECK(c.can_issue_write(0, 8)); // only 8 beats remain
    c.on_write_beat_sent(); // no underflow
    CHECK(c.can_issue_write(0, 8));
    CHECK(c.invariant_ok());
}
TEST(srcfc_dfw_dv200_source_read_merge_two_waves) {
    const std::string wl =
        "microbench id=0 kernel=aic_access a=0x90c0000000 req=64 stride=4096 rd_tile=128 rd=512 "
        "block_dim=4 stride_backward=1 stride_backward_unit=64\n";
    auto merged = runDv200Dfw("dfw=on dfw.merge=512", wl);
    CHECK(merged.drained);
    CHECK_EQ(merged.stats.get("bytesRead"), 2048.0);
    CHECK_EQ(merged.stats.get("readsCompleted"), 32.0);
    CHECK_EQ(merged.stats.get("cocReadsIn"), 16.0); // both K-step pairs fully combined
    CHECK_EQ(merged.stats.get("dfwPoolMismatch"), 0.0);
    CHECK_EQ(merged.stats.get("dfwTxnResidual"), 0.0);
    CHECK_EQ(merged.stats.get("dfwResidual"), 0.0);
}



TEST(srcfc_dfw_write_skip_and_read_aware_window) {
    Params p = v2Defaults();
    p.wwin = 4;
    p.wtot = 4;
    p.wbusy = 0;
    p.wr_off_with_reads = true;
    p.write_skip = 1;
    DfwCore<8> c;
    c.reset(p);
    CHECK(c.can_issue_write(0, 4));
    c.on_issue_write(0, 4);
    CHECK(!c.can_issue_write(0, 4)); // private window and shared ceiling both full
    CHECK(c.write_skip_other());     // read-free core may pass a blocked head on another link
    c.on_issue_read(0, 1);
    CHECK(c.read_issued());
    CHECK(!c.write_skip_other());    // mixed core keeps the same-link order
    CHECK(c.can_issue_write(0, 4));  // the fixed write window is off after a read
    CHECK(c.invariant_ok());
}

TEST(srcfc_dfw_write_skip_always) {
    Params p = v2Defaults();
    p.write_skip = 2;
    DfwCore<8> c;
    c.reset(p);
    CHECK(c.write_skip_other());
    c.on_issue_read(0, 1);
    CHECK(c.write_skip_other());
}
