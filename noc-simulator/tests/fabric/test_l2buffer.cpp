// Tests of the TLM L2Buffer (memory-simulator/l2buffer) on its own: the HHA
// side is this bench calling IL2Buffer directly, no fabric.
#include "memsim/l2buffer/L2Buffer.h"
#include "test_main.h"
#include <cmath>
#include <limits>

using namespace fabric;
using memsim::L2BufferConfig;
using memsim::L2BufferCounters;
using memsim::MemParams;

namespace {

struct L2Bench {
    L2BufferConfig cfg;
    SimKernel k;
    L2BufferCounters ctr;
    std::unique_ptr<memsim::IL2Buffer> l2;
    Tick P;
    std::vector<std::pair<int, Tick>> done; // (request index, completion)
    int issued = 0;

    explicit L2Bench(const std::string &params = "")
        : cfg(L2BufferConfig::from(MemParams::parse(params))), P(periodFromGHz(cfg.ghz)) {
        l2 = memsim::makeL2Buffer(cfg, k, ctr);
    }
    // Request at L2 cycle `c`; returns its index.
    int readAt(Cycle c, std::uint64_t addr, std::uint32_t bytes) { return at(c, true, addr, bytes); }
    int writeAt(Cycle c, std::uint64_t addr, std::uint32_t bytes) { return at(c, false, addr, bytes); }
    int at(Cycle c, bool read, std::uint64_t addr, std::uint32_t bytes) {
        const int i = issued++;
        k.scheduleAt(c * P, [this, i, read, addr, bytes] {
            auto cb = [this, i](Tick t) { done.push_back({i, t}); };
            if (read) l2->read(addr, bytes, k.now(), cb);
            else l2->write(addr, bytes, k.now(), cb);
        });
        return i;
    }
    void run(double maxNs = 1e6) {
        int steps = 0;
        // Wait for every issued request (some are scheduled for a later cycle,
        // leaving idle gaps the sampler must not stop in).
        k.runUntil([&] { return ++steps % 16 == 0 && !l2->busy() && done.size() == static_cast<std::size_t>(issued); },
                   nsToTicks(maxNs));
    }
    Cycle cyclesOf(int i) const {
        for (const auto &d : done)
            if (d.first == i) return d.second / P;
        return -1;
    }
    Tick first() const {
        Tick t = std::numeric_limits<Tick>::max();
        for (const auto &d : done) t = std::min(t, d.second);
        return t;
    }
    Tick last() const {
        Tick t = 0;
        for (const auto &d : done) t = std::max(t, d.second);
        return t;
    }
};

} // namespace

TEST(l2b_config_defaults_and_shipped_file) {
    const L2BufferConfig d;
    CHECK_EQ(d.busBytes(), 64u);
    CHECK_EQ(d.banksPerGroup * d.bankGroups, 8); // bank_cnt is the physical total (answers 一.1)
    CHECK_EQ(d.snpDatCredits(), 3);
    const auto f = L2BufferConfig::from(MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_l2buffer.cfg"));
    CHECK_EQ(f.mixQueue, 64);
    CHECK_EQ(f.mergeBuffer, 32);
    CHECK_EQ(f.pipeDepth, 12);
    CHECK_EQ(f.rdBuf, 4);
    CHECK_EQ(f.corrBuf, 10);
    CHECK_EQ(f.rxDatBuf, 512);
    CHECK_EQ(f.txDatBuf, 13);
    CHECK_EQ(f.txRspBuf, 2);
    CHECK_EQ(f.wrBufLat, 5);
    CHECK_EQ(f.bankBusyCycles, 3);
    CHECK_EQ(f.subPorts[1], 2);
}

TEST(l2b_config_errors) {
    CHECK_THROWS(L2BufferConfig::from(MemParams::parse("bogus=1")));
    CHECK_THROWS(L2BufferConfig::from(MemParams::parse("l2_compression_enable=1")));
    CHECK_THROWS(L2BufferConfig::from(MemParams::parse("bank_group_schd_en=true")));
    CHECK_THROWS(L2BufferConfig::from(MemParams::parse("bank_schd_strategy=2")));
    CHECK_THROWS(L2BufferConfig::from(MemParams::parse("max_req_size=200")));
    CHECK_THROWS(L2BufferConfig::from(MemParams::parse("mix_queue_capacity=4")));
    CHECK_THROWS(L2BufferConfig::from(MemParams::parse("rx_dat_buf_capacity=2")));
    CHECK_EQ(L2BufferConfig::from(MemParams::parse("retry_threshold=7 l2_compression_enable=0")).mixQueue, 64);
}

TEST(l2b_zero_load_latency) {
    // Read: SNP sent in c0, rx stage -> txn and bank issue in c1, pipe 12 ->
    // tx DAT buffer in c13, first flit in c14. bank_frequency_ratio is the
    // dispatch conflict window, not an access latency (answers 一.2). 256B =
    // 4 units over 2 groups (one bank read per group and cycle) and 4 flits.
    L2Bench b;
    const int r = b.readAt(0, 0, 256);
    const int r64 = b.readAt(1000, 0x10000, 64);
    const int w = b.writeAt(2000, 0x20000, 256);
    const int w64 = b.writeAt(3000, 0x30000, 64);
    b.run();
    const Cycle rd = b.cyclesOf(r), rd64 = b.cyclesOf(r64) - 1000, wr = b.cyclesOf(w) - 2000, wr64 = b.cyclesOf(w64) - 3000;
    std::cout << "   L2Buffer zero-load: read 256B " << rd << ", read 64B " << rd64 << ", write 256B " << wr
              << ", write 64B " << wr64 << " L2 cycles" << std::endl;
    // 64B read: rx 1 + pipe 12 + tx stage 1 + 1 flit
    CHECK_EQ(rd64, 15);
    // 256B: 3 more flits, the 4 units issue over >= 2 cycles (2 groups)
    CHECK(rd >= 15 + 3 && rd <= 15 + 6);
    // write 64B: 1 flit + rx 1, wr buf 5, bank 3, rsp 1
    CHECK_EQ(wr64, 11);
    CHECK(wr >= 14 && wr <= 17);
    CHECK_EQ(b.ctr.rdBankSucc, 5);
    CHECK_EQ(b.ctr.wrBankSucc, 5);
    CHECK_EQ(b.ctr.txDatFlits, 5);
    CHECK_EQ(b.ctr.txWrRsp, 2);
}

TEST(l2b_streaming_bandwidth) {
    // 512 distinct 256B reads, all issued at once: 64B per cycle = 115.2 GB/s.
    L2Bench b;
    const int n = 512;
    for (int i = 0; i < n; i++) b.readAt(0, static_cast<std::uint64_t>(i) * 256, 256);
    b.run();
    CHECK_EQ(static_cast<int>(b.done.size()), n);
    const double gbps = 256.0 * (n - 1) / ticksToNs(b.last() - b.first());
    // writes, same pattern
    L2Bench w;
    for (int i = 0; i < n; i++) w.writeAt(0, static_cast<std::uint64_t>(i) * 256, 256);
    w.run();
    CHECK_EQ(static_cast<int>(w.done.size()), n);
    const double wgbps = 256.0 * (n - 1) / ticksToNs(w.last() - w.first());
    std::cout << "   L2Buffer streaming: read " << gbps << " GB/s, write " << wgbps << " GB/s (bus 115.2)" << std::endl;
    CHECK(gbps <= 115.2 * 1.01);
    CHECK(gbps >= 115.2 * 0.9);
    CHECK(wgbps <= 115.2 * 1.01);
    CHECK(wgbps >= 115.2 * 0.9);
    CHECK_EQ(b.ctr.txnPeak, 64);
    CHECK(b.ctr.txnFull > 0);
    CHECK(b.ctr.snpNoCreditCycles > 0);
}

TEST(l2b_mixed_read_write_bandwidth) {
    // Reads and writes use separate buses and per-group read / write slots.
    L2Bench b;
    const int n = 256;
    for (int i = 0; i < n; i++) {
        b.readAt(0, static_cast<std::uint64_t>(i) * 256, 256);
        b.writeAt(0, 0x1000000 + static_cast<std::uint64_t>(i) * 256, 256);
    }
    b.run();
    CHECK_EQ(static_cast<int>(b.done.size()), 2 * n);
    const double gbps = 256.0 * (2 * n - 1) / ticksToNs(b.last() - b.first());
    std::cout << "   L2Buffer mixed read+write: " << gbps << " GB/s total" << std::endl;
    CHECK(gbps > 115.2 * 1.3);
    CHECK(gbps <= 230.4 * 1.01);
}

TEST(l2b_bank_conflicts) {
    // Addresses that all map to one bank: one access per bank_frequency_ratio
    // cycles = 64B / 3 cycles = 38.4 GB/s.
    L2Bench b;
    std::vector<std::uint64_t> same;
    const memsim::l2b::BankMap map(b.cfg.bankGroups, b.cfg.banksPerGroup, b.cfg.bankLog, b.cfg.bankHash);
    const auto target = map.of(0);
    for (std::uint64_t a = 0; same.size() < 300; a += 64)
        if (map.of(a) == target) same.push_back(a);
    for (std::size_t i = 0; i < same.size(); i++) b.readAt(0, same[i], 64);
    b.run();
    CHECK_EQ(b.done.size(), same.size());
    const double gbps = 64.0 * static_cast<double>(same.size() - 1) / ticksToNs(b.last() - b.first());
    std::cout << "   L2Buffer single-bank reads: " << gbps << " GB/s (64B / 3 cycles = 38.4)" << std::endl;
    CHECK(gbps <= 38.4 * 1.02);
    CHECK(gbps >= 38.4 * 0.95);
    CHECK(b.ctr.rdBankDispatchFail > 0);
    // bank_conflict_en=0 removes the limit
    L2Bench nc("bank_conflict_en=0");
    for (std::size_t i = 0; i < same.size(); i++) nc.readAt(0, same[i], 64);
    nc.run();
    const double ncGbps = 64.0 * static_cast<double>(same.size() - 1) / ticksToNs(nc.last() - nc.first());
    CHECK(ncGbps > gbps * 1.5);
}

TEST(l2b_correlation_and_merge) {
    // Same-unit reads while the first is in the pipe: one bank read.
    L2Bench b;
    for (int i = 0; i < 4; i++) b.readAt(i, 0x4000, 64);
    b.run();
    CHECK_EQ(b.done.size(), std::size_t(4));
    CHECK_EQ(b.ctr.rdBankSucc, 1);
    CHECK_EQ(b.ctr.corrHit, 3);
    // Four 64B writes of one line inside the write buffer window: one entry.
    L2Bench w;
    for (int i = 0; i < 4; i++) w.writeAt(0, 0x8000 + 64 * static_cast<std::uint64_t>(i), 64);
    w.run();
    CHECK_EQ(w.done.size(), std::size_t(4));
    CHECK_EQ(w.ctr.merges, 3);
    CHECK_EQ(w.ctr.wrBankSucc, 4);
    CHECK_EQ(w.ctr.txWrRsp, 1);
    CHECK_EQ(w.ctr.mergePeak, 1);
    // Same unit written twice: the merged entry writes the bank once.
    L2Bench s;
    s.writeAt(0, 0x9000, 64);
    s.writeAt(0, 0x9000, 64);
    s.run();
    CHECK_EQ(s.ctr.wrBankSucc, 1);
}

TEST(l2b_order_and_write_strategy) {
    // A read after a write of the same line waits for the bank write and does
    // not correlate with older data; write-first strategy still drains.
    L2Bench b;
    const int w = b.writeAt(0, 0x1000, 256);
    const int r = b.readAt(0, 0x1000, 256);
    b.run();
    CHECK(b.cyclesOf(r) > b.cyclesOf(w));
    CHECK_EQ(b.ctr.corrHit, 0);
    // A write after a read of the same line does not pass it.
    L2Bench c;
    const int r2 = c.readAt(0, 0x2000, 64);
    const int w2 = c.writeAt(1, 0x2000, 64);
    c.run();
    CHECK(c.cyclesOf(r2) >= 0 && c.cyclesOf(w2) >= 0);
    CHECK_EQ(c.ctr.merges, 0);
    for (const std::string strat : {"bank_schd_strategy=0", "bank_schd_strategy=1"}) {
        L2Bench m(strat);
        for (int i = 0; i < 200; i++) {
            m.readAt(0, static_cast<std::uint64_t>(i % 16) * 64, 64);
            m.writeAt(0, static_cast<std::uint64_t>(i % 16) * 64 + 0x40000, 64);
        }
        m.run();
        CHECK_EQ(m.done.size(), std::size_t(400));
    }
}

TEST(l2b_small_buffers_drain) {
    L2Bench b("mix_queue_capacity=6 rd_buf_depth=1 merge_buffer_capacity=2 snp_fifo_capacity=1 tx_dat_buf_capacity=1 "
              "tx_rsp_buf_capacity=1 correlation_buffer_capacity=0 l2_pipe_depth=2 rx_dat_buf_capacity=4");
    for (int i = 0; i < 100; i++) {
        b.readAt(i % 7, static_cast<std::uint64_t>(i % 9) * 128, 128 + 64 * static_cast<std::uint32_t>(i % 3));
        b.writeAt(i % 5, static_cast<std::uint64_t>(i % 11) * 64, 64 * (1 + static_cast<std::uint32_t>(i % 4)));
    }
    b.run();
    CHECK_EQ(b.done.size(), std::size_t(200));
    CHECK(!b.l2->busy());
    CHECK(b.ctr.mergeFull + b.ctr.txnFull > 0);
}

TEST(l2b_12top_spec_bandwidth) {
    // BANDWIDTH_SPEC §9: rd_link_cnt=2 read direct-links on sub-port 0 ->
    // 128 B/cycle = 230.4 GB/s read @ 1.8 GHz (the 8 banks could serve
    // 170.7 B/cycle, so the direct links are the limit).
    const auto p = MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_l2buffer.cfg");
    std::string flat;
    for (const auto &kv : p.values()) flat += kv.first + "=" + kv.second + " ";
    const int n = 400;
    auto bytesPerCycle = [&](bool read) {
        L2Bench b(flat);
        for (int i = 0; i < n; i++) {
            const std::uint64_t addr = static_cast<std::uint64_t>(i) * 256ULL;
            read ? b.readAt(0, addr, 256) : b.writeAt(0, addr, 256);
        }
        b.run();
        CHECK_EQ(b.done.size(), static_cast<std::size_t>(n));
        return static_cast<double>(n - 1) * 256.0 / static_cast<double>(b.cyclesOf(n - 1) - b.cyclesOf(0));
    };
    const double rd = bytesPerCycle(true), wr = bytesPerCycle(false);
    std::cout << "   12top L2Buffer spec streaming: read " << rd << " B/cycle, write " << wr
              << " B/cycle (target 128 = 230.4 GB/s)" << std::endl;
    CHECK(rd >= 122.0 && rd <= 132.0);
    CHECK(wr >= 122.0 && wr <= 132.0);
}
