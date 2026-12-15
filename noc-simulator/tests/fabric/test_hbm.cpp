// Tests of the TLM HBM model (memory-simulator/hbm) on its own: the HHA side
// is this bench calling IDmc on the channels directly, no fabric.
#include "memsim/hbm/Hbm.h"
#include "test_main.h"
#include <cmath>
#include <limits>

using namespace fabric;
using memsim::HbmConfig;
using memsim::HbmCounters;
using memsim::IDmc;
using memsim::MemParams;

namespace {

struct HbmBench {
    HbmConfig cfg;
    SimKernel k;
    HbmCounters ctr;
    std::unique_ptr<memsim::Hbm> hbm;
    std::vector<std::pair<int, Tick>> done;
    int issued = 0;

    explicit HbmBench(const std::string &params = "", int channels = 2)
        : cfg(HbmConfig::from(MemParams::parse(params))) {
        hbm = memsim::makeHbm(cfg, k, ctr, channels);
    }
    int at(double ns, bool read, std::uint64_t addr, std::uint32_t bytes, int ch = 0) {
        const int i = issued++;
        k.scheduleAt(nsToTicks(ns), [this, i, read, addr, bytes, ch] {
            hbm->channel(ch).issue(read ? IDmc::Op::Read : IDmc::Op::Write, addr, bytes, k.now(),
                                   [this, i](Tick t) { done.push_back({i, t}); });
        });
        return i;
    }
    void run(double maxNs = 1e6) {
        int steps = 0;
        // Requests may be scheduled after idle gaps: wait for all of them.
        k.runUntil([&] { return ++steps % 16 == 0 && static_cast<int>(done.size()) == issued && !hbm->busy(); },
                   nsToTicks(maxNs));
    }
    double ns(int i) const {
        for (const auto &d : done)
            if (d.first == i) return ticksToNs(d.second);
        return -1;
    }
    double gbps(std::uint64_t bytes) const {
        Tick first = std::numeric_limits<Tick>::max(), last = 0;
        for (const auto &d : done) {
            first = std::min(first, d.second);
            last = std::max(last, d.second);
        }
        return static_cast<double>(bytes) / ticksToNs(last);
    }
};

// Addresses of `n` distinct rows of the bank that holds address 0.
std::vector<std::uint64_t> sameBankRows(const HbmConfig &c, int n) {
    const memsim::hbm::AddressMap m(c.banks, c.banksPerBg, c.intlvLog, c.rowBytes);
    const auto ref = m.of(0);
    std::vector<std::uint64_t> out{0};
    std::uint64_t lastRow = ref.row;
    for (std::uint64_t a = 512; static_cast<int>(out.size()) < n; a += 512) {
        const auto d = m.of(a);
        if (d.bank == ref.bank && d.row != lastRow) {
            out.push_back(a);
            lastRow = d.row;
        }
    }
    return out;
}

} // namespace

TEST(hbm_config_defaults_and_shipped_file) {
    const HbmConfig d;
    CHECK_EQ(d.burstBytes(), 32u);
    CHECK(std::abs(d.peakGBps() - 38.37) < 0.05);
    const auto f = HbmConfig::from(MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_hbm.cfg"));
    CHECK_EQ(f.rl, 37);
    CHECK_EQ(f.wl, 9);
    CHECK_EQ(f.tRCD, 22);
    CHECK_EQ(f.tRPpb, 23);
    CHECK_EQ(f.tCCD_L, 3);
    CHECK_EQ(f.tFAW, 12);
    CHECK_EQ(f.banks, 48);
    CHECK_EQ(f.intlvLog, 9);
    CHECK_EQ(f.tdmTh, 159);
    CHECK_EQ(f.tdmSlot[1], 63);
    CHECK_EQ(f.tdmSlot[3], 127);
    CHECK_EQ(f.timeoutRd, 256);
    CHECK(!f.tdmBypass);
}

TEST(hbm_config_errors) {
    CHECK_THROWS(HbmConfig::from(MemParams::parse("bogus=1")));
    CHECK_THROWS(HbmConfig::from(MemParams::parse("ECC_MERGE_ENABLE=1")));
    CHECK_THROWS(HbmConfig::from(MemParams::parse("DDR_TYPE=lpddr5")));
    CHECK_THROWS(HbmConfig::from(MemParams::parse("DMC_RATE=6400")));
    CHECK_THROWS(HbmConfig::from(MemParams::parse("NUM_CHANS=2")));
    CHECK_THROWS(HbmConfig::from(MemParams::parse("DMC_DATA_BUS_BITS=512"))); // != 32 x BL8
    CHECK_THROWS(HbmConfig::from(MemParams::parse("TDM_IDEL2BUSY_CH1_TH=200")));
    CHECK_THROWS(HbmConfig::from(MemParams::parse("wr_drain_low=100")));
    CHECK_EQ(HbmConfig::from(MemParams::parse("TIMEOUT_PRI_RD=[512,1024,3072] DDR_TYPE=\"hbm3\"")).timeoutRd, 512);
}

TEST(hbm_zero_load_latency) {
    // TDM bypassed; closed bank, then a row hit, then a row conflict.
    HbmBench b("TDM_BYP=1 AREF_EN=0");
    const auto rows = sameBankRows(b.cfg, 2);
    const int miss = b.at(0, true, rows[0], 64);
    const int hit = b.at(1000, true, rows[0] + 64, 64);
    const int conflict = b.at(2000, true, rows[1], 64);
    const int wr = b.at(3000, false, 0x100000, 64);
    b.run();
    const double tMiss = b.ns(miss), tHit = b.ns(hit) - 1000, tConf = b.ns(conflict) - 2000, tWr = b.ns(wr) - 3000;
    std::cout << "   HBM zero-load 64B: miss " << tMiss << " ns, row hit " << tHit << " ns, row conflict " << tConf
              << " ns, write " << tWr << " ns" << std::endl;
    const double dfi = b.cfg.tDfiNs, dmc = 1 / b.cfg.dmcGhz;
    // AR 1 + ctrl 4 DMC cycles, then bursts: 2 x 32B in one bank -> tCCD_L, RL, 1 beat, R 1 DMC cycle
    const double front = 5 * dmc, data = (b.cfg.tCCD_L + b.cfg.rl + 1) * dfi + dmc;
    CHECK(std::abs(tHit - (front + data)) < 2 * dfi);
    CHECK(std::abs((tMiss - tHit) - b.cfg.tRCD * dfi) < 2 * dfi);
    CHECK(std::abs((tConf - tMiss) - b.cfg.tRPpb * dfi) < 2 * dfi);
    // posted write: AW + W (2 beats) + ctrl + B
    CHECK(tWr < 6 * dmc + 2 * dfi + dmc);
    // 2 bursts per 64B request; the second always hits the row the first opened
    CHECK_EQ(b.ctr.rowHit + b.ctr.rowMiss + b.ctr.rowConflict, 8);
    CHECK(b.ctr.rowHit >= 5);     // miss + 2 x hit + conflict second bursts, plus the write
    CHECK(b.ctr.rowMiss >= 1);
    CHECK(b.ctr.rowConflict >= 1);
}

TEST(hbm_peak_bandwidth) {
    // Sequential 256B reads (the HHA's line size): FR-FCFS interleaves the
    // banks, the data bus approaches one 32B burst per DFI cycle.
    auto run = [](const std::string &p, bool read, int channels) {
        HbmBench b(p, channels);
        const int n = 2000;
        for (int ch = 0; ch < channels; ch++)
            for (int i = 0; i < n; i++)
                b.at(0, read, (static_cast<std::uint64_t>(i) + static_cast<std::uint64_t>(ch) * n) * 256, 256, ch);
        b.run(1e7);
        CHECK_EQ(static_cast<int>(b.done.size()), n * channels);
        return std::make_pair(b.gbps(256ull * n * static_cast<std::uint64_t>(channels)), b.ctr);
    };
    const auto rd = run("AREF_EN=0", true, 1), wr = run("AREF_EN=0", false, 1), two = run("AREF_EN=0", true, 2);
    const auto ref = run("", true, 1), allBank = run("PBR_EN=0", true, 1);
    std::cout << "   HBM sequential read " << rd.first << " GB/s, write " << wr.first << " GB/s, 2 channels "
              << two.first << " GB/s (peak 38.4 / channel); with refresh: per-bank " << ref.first << ", all-bank "
              << allBank.first << " GB/s" << std::endl;
    CHECK(rd.first <= 38.4 * 1.01 && rd.first >= 38.4 * 0.9);
    CHECK(wr.first <= 38.4 * 1.01 && wr.first >= 38.4 * 0.9);
    CHECK(two.first <= 76.8 * 1.01 && two.first >= 76.8 * 0.9);
    const double eff = static_cast<double>(rd.second.dataCycles) / static_cast<double>(rd.second.activeCycles);
    CHECK(eff >= 0.9);
    // refresh costs bandwidth: all-bank about tRFC / tREFI (9%), per-bank less
    CHECK(ref.second.ref > 0);
    CHECK(allBank.first < rd.first * 0.97 && allBank.first > rd.first * 0.85);
    // per-bank refresh hides behind the other 47 banks under FR-FCFS
    CHECK(ref.first > rd.first * 0.98 && ref.first > allBank.first);
}

TEST(hbm_bank_limits) {
    // One bank, one row: every burst in the same bank group -> tCCD_L = 3.
    HbmBench b("AREF_EN=0 TDM_BYP=1");
    for (int i = 0; i < 400; i++) b.at(0, true, static_cast<std::uint64_t>(i % 8) * 64, 64);
    b.run();
    const double oneBank = b.gbps(400 * 64);
    // A distinct row per access in one bank: ACT / PRE every access whatever the order.
    HbmBench r("AREF_EN=0 TDM_BYP=1");
    const auto rows = sameBankRows(r.cfg, 256);
    for (int i = 0; i < 256; i++) r.at(0, true, rows[static_cast<std::size_t>(i)], 64);
    r.run();
    const double conflict = r.gbps(256 * 64);
    std::cout << "   HBM one bank one row " << oneBank << " GB/s (tCCD_L: 38.4/3 = 12.8), row conflicts " << conflict
              << " GB/s" << std::endl;
    CHECK(oneBank <= 12.8 * 1.02 && oneBank >= 12.8 * 0.85);
    CHECK(conflict < oneBank / 2);
    CHECK(r.ctr.rowConflict > 200);
    CHECK(r.ctr.pre > 200);
}

TEST(hbm_tdm_wake_up) {
    // An idle channel wakes up at its slot of the 160-cycle TDM frame.
    auto stall = [](const std::string &p, int ch, double atNs) {
        HbmBench b(p, 4);
        b.at(0, true, 0, 64, ch);
        b.at(atNs, true, 64, 64, ch);
        b.run();
        CHECK_EQ(b.done.size(), std::size_t(2));
        return b.ctr;
    };
    const double dmc = 1 / 1.6;
    // request 2 at DMC cycle 400 (= 2*160 + 80): CH0 waits to 480, CH1 (slot 63) to 543
    const auto c0 = stall("AREF_EN=0", 0, 400 * dmc), c1 = stall("AREF_EN=0", 1, 400 * dmc);
    CHECK_EQ(c0.tdmWakeups, 2);
    CHECK_EQ(c0.tdmWakeStallCycles, 80);
    CHECK_EQ(c1.tdmWakeStallCycles, (63 - 0) + (543 - 400)); // the first request also waits for slot 63
    const auto byp = stall("AREF_EN=0 TDM_BYP=1", 1, 400 * dmc);
    CHECK_EQ(byp.tdmWakeStallCycles, 0);
    CHECK_EQ(byp.tdmWakeups, 0);
    // busy channel: no wake-up between back-to-back requests
    HbmBench busy("AREF_EN=0", 1);
    for (int i = 0; i < 50; i++) busy.at(i * 2.0, true, static_cast<std::uint64_t>(i) * 256, 256);
    busy.run();
    CHECK_EQ(busy.ctr.tdmWakeups, 1);
}

TEST(hbm_scheduling) {
    // FR-FCFS serves the row hit before an older conflicting request; FCFS does not.
    auto order = [](const std::string &p) {
        HbmBench b("AREF_EN=0 TDM_BYP=1 " + p);
        const auto rows = sameBankRows(b.cfg, 2);
        b.at(0, true, rows[0], 64);            // opens row 0
        const int conflict = b.at(0.1, true, rows[1], 64);
        const int hit = b.at(0.2, true, rows[0] + 128, 64);
        b.run();
        return b.ns(hit) < b.ns(conflict);
    };
    CHECK(order(""));
    CHECK(!order("ZHUQUE_ENABLE=0"));
    // Timeout: a request older than TIMEOUT_PRI_RD is not starved by a stream of row hits.
    HbmBench t("AREF_EN=0 TDM_BYP=1 TIMEOUT_PRI_RD=32");
    const auto rows = sameBankRows(t.cfg, 2);
    for (int i = 0; i < 400; i++) t.at(i * 1.0, true, rows[0] + static_cast<std::uint64_t>(i % 16) * 32, 32);
    const int victim = t.at(1.5, true, rows[1], 32);
    t.run();
    CHECK(t.ns(victim) < 200);
    // Write drain: W (51.2 GB/s) outruns the DRAM (38.4 GB/s), the write
    // queue reaches wr_drain_high.
    HbmBench w("AREF_EN=0 TDM_BYP=1");
    for (int i = 0; i < 64; i++) w.at(0, false, static_cast<std::uint64_t>(i) * 256, 256);
    w.run();
    CHECK(w.ctr.wrDrains > 0);
    CHECK_EQ(w.done.size(), std::size_t(64));
    // Forwarding: a write of X is posted and stays queued behind a stream of
    // reads (below wr_drain_high); a later read of X takes the queued data.
    HbmBench f("AREF_EN=0 TDM_BYP=1");
    const std::uint64_t x = 0x900000;
    f.at(0, false, x, 256);
    for (int i = 0; i < 100; i++) f.at(0, true, static_cast<std::uint64_t>(i) * 256, 256);
    const int fwd = f.at(20, true, x, 64);
    f.run();
    CHECK_EQ(f.ctr.wrForward, 2);
    CHECK(f.ns(fwd) > 0);
    CHECK_EQ(f.ctr.wr, 8); // the write itself still goes to the DRAM
}

TEST(hbm_perfect_dmc_and_small_queues) {
    HbmBench p("PERFECT_DMC_EN=1 TDM_BYP=1");
    const auto rows = sameBankRows(p.cfg, 8);
    for (int i = 0; i < 8; i++) p.at(i * 200.0, true, rows[static_cast<std::size_t>(i)], 32);
    p.run();
    // no row effects: equal latency up to the DFI / DMC clock-edge alignment
    for (int i = 1; i < 8; i++) CHECK(std::abs((p.ns(i) - 200.0 * i) - p.ns(0)) < 2 * p.cfg.tDfiNs + 1 / p.cfg.dmcGhz);
    CHECK_EQ(p.ctr.act, 0);
    HbmBench s("rd_queue_depth=2 wr_queue_depth=4 wr_drain_high=3 wr_drain_low=1");
    for (int i = 0; i < 300; i++)
        s.at(i * 0.3, i % 3 != 0, static_cast<std::uint64_t>(i * 7 % 50) * 128, 32u * (1 + static_cast<std::uint32_t>(i % 8)),
             i % 2);
    s.run(1e7);
    CHECK_EQ(s.done.size(), std::size_t(300));
    CHECK(!s.hbm->busy());
    CHECK(s.ctr.axiStallCycles > 0);
}

TEST(hbm_12top_spec_calibration) {
    // ESL-aligned 12top HBM3-12800M: PERFECT_DMC_EN=0, tDFI=0.625, RL=57, tRCD=31,
    // tCMD_PHY=7, tDAT_PHY=13, write_ack_latency_ns=20, ZHUQUE_ENABLE=1, TDM_BYP=0, AREF_EN=1, PBR_EN=1.
    const auto p = MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_hbm.cfg");
    std::string flat;
    for (const auto &kv : p.values()) flat += kv.first + "=" + kv.second + " ";
    HbmBench b(flat);
    const int r32 = b.at(0, true, 0x0, 32);
    const int r256 = b.at(200.0, true, 0x1000, 256);
    const int w256 = b.at(400.0, false, 0x2000, 256);
    b.run();
    const double rd32Ns = b.ns(r32);
    const double rd256Ns = b.ns(r256) - 200.0;
    const double wrAckNs = b.ns(w256) - 400.0;
    std::cout << "   12top HBM aligned: idle rd32=" << rd32Ns << " ns, rd256=" << rd256Ns << " ns, wrAck="
              << wrAckNs << " ns" << std::endl;
    CHECK(rd32Ns >= 65.0 && rd32Ns <= 75.0);
    CHECK(rd256Ns >= 85.0 && rd256Ns <= 105.0);
    CHECK(wrAckNs >= 19.0 && wrAckNs <= 21.0);

    // Streaming read bandwidth at tDFI=0.625 ns (32 B / 0.625 ns = 51.2 GB/s theoretical).
    HbmBench bw(flat);
    const int n = 256;
    for (int i = 0; i < n; i++) bw.at(0, true, static_cast<std::uint64_t>(i) * 256ULL, 256);
    bw.run();
    const double gbps = static_cast<double>(n - 1) * 256.0 / (bw.ns(n - 1) - bw.ns(0));
    std::cout << "   12top HBM aligned streaming read: " << gbps << " GB/s" << std::endl;
    CHECK(gbps >= 45.0 && gbps <= 52.0);
}

TEST(hbm_close_page_auto_precharge) {
    const auto p = MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_hbm.cfg");
    std::string flat;
    for (const auto &kv : p.values()) flat += kv.first + "=" + kv.second + " ";

    const int n = 128;
    const auto rowsOpen = sameBankRows(HbmConfig::from(p), n);

    HbmBench openRd(flat + "AREF_EN=0 TDM_BYP=1");
    for (int i = 0; i < n; i++) openRd.at(i * 150.0, true, rowsOpen[static_cast<std::size_t>(i)], 128);
    openRd.run(1e7);
    const double openLat = openRd.ctr.readLatencyNs.avg();

    HbmBench closeRd(flat + "AREF_EN=0 TDM_BYP=1 close_page_ap=1");
    for (int i = 0; i < n; i++) closeRd.at(i * 150.0, true, rowsOpen[static_cast<std::size_t>(i)], 128);
    closeRd.run(1e7);
    const double closeLat = closeRd.ctr.readLatencyNs.avg();

    std::cout << "   12top HBM 128B spaced row-conflicting reads: open=" << openLat << " ns (pre=" << openRd.ctr.pre
              << "), close_page_ap=" << closeLat << " ns (pre=" << closeRd.ctr.pre << ")" << std::endl;
    CHECK_EQ(openRd.ctr.pre, n - 1);
    CHECK_EQ(openRd.ctr.rowConflict, n - 1);
    CHECK_EQ(closeRd.done.size(), std::size_t(n));
    CHECK_EQ(closeRd.ctr.pre, 0);
    CHECK_EQ(closeRd.ctr.rowConflict, 0);
    CHECK_EQ(closeRd.ctr.act, n);
    CHECK_EQ(closeRd.ctr.rd, 4 * n);
    CHECK(openLat - closeLat >= 18.0);

    HbmBench closeWr(flat + "AREF_EN=0 TDM_BYP=1 close_page_ap=1");
    for (int i = 0; i < n; i++) closeWr.at(0, false, rowsOpen[static_cast<std::size_t>(i)], 256);
    closeWr.run(1e7);
    CHECK_EQ(closeWr.done.size(), std::size_t(n));
    CHECK(!closeWr.hbm->busy());
    CHECK_EQ(closeWr.ctr.pre, 0);
    CHECK_EQ(closeWr.ctr.wr, 8 * n);
}
