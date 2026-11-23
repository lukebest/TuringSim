#ifndef MEMSIM_L2BUFFER_L2_BUFFER_H
#define MEMSIM_L2BUFFER_L2_BUFFER_H

// TLM L2Buffer (TL2Bufless, docs/external_impl/07_l2buffer.md).
//
// On AI_BOTTOM_DIE every HHA owns one L2Buffer through its direct link; it is
// not a ring node. It is the physical data store of the HHA's L2: it executes
// the reads (SNP_ONCE) and writes the HHA sends and knows nothing about
// coherence (tag, directory, fill and eviction decisions stay in the HHA).
// The HomeAgent owns it through IL2Buffer (memsim/api/L2BufferIf.h).
//
//   HHA SNP ─(credit rx_async_latency+3)─▶ SNP FIFO (snp_fifo_capacity)
//     ─▶ TxnMgr (mix_queue_capacity) ─▶ rd_buf (rd_buf_depth)
//     ─▶ per 64B unit: correlation (in-flight read of the unit) or bank read
//     ─▶ ReadPipe (l2_pipe_depth per group) ─▶ tx DAT buf (tx_dat_buf_capacity)
//     ─▶ one bus_width flit per cycle back to the HHA
//   HHA DAT ─(credit rx_async_latency+3 flits, one flit per cycle)─▶ rx DAT buf
//     ─▶ MergeBuffer (merge_buffer_capacity lines, open for l2_wr_buf_latency)
//     ─▶ per 64B unit bank write ─▶ tx RSP buf (tx_rsp_buf_capacity) ─▶ wr rsp
//   BankScheduler: per group and cycle 1 read + 1 write, bank busy
//   bank_frequency_ratio cycles, 2 groups x bank_cnt banks (peekAddrBank hash).
// Event driven: it ticks on L2 clock edges only while it has work.
#include "fabric/Kernel.h"
#include "memsim/api/L2BufferIf.h"
#include "memsim/l2buffer/L2BufferConfig.h"
#include "memsim/l2buffer/l2b/BankMap.h"
#include "memsim/l2buffer/l2b/BankScheduler.h"
#include "memsim/l2buffer/l2b/MergeBuffer.h"
#include "memsim/l2buffer/l2b/ReadPipe.h"
#include "memsim/l2buffer/l2b/TxnMgr.h"
#include <deque>
#include <memory>
#include <vector>

namespace memsim {

class L2Buffer final : public IL2Buffer {
  public:
    L2Buffer(const L2BufferConfig &cfg, fabric::SimKernel &k, L2BufferCounters &ctr);

    void read(std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) override;
    void write(std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) override;
    bool busy() const override;

    const L2BufferConfig &config() const { return cfg_; }

  private:
    // One max_req_size piece of an HHA call.
    struct Chunk {
        std::uint64_t addr = 0;
        std::uint32_t bytes = 0;
        l2b::JoinPtr join;
        fabric::Cycle from = 0; // first cycle the HHA may send it
        int flits = 0;          // DAT: flits still to send / to arrive
    };
    struct TxData {
        std::uint64_t txn = 0;
        int flits = 0;
        fabric::Cycle from = 0;
    };
    struct WrDone {
        fabric::Cycle at = 0;
        std::uint64_t txn = 0;
    };

    const L2BufferConfig cfg_;
    fabric::SimKernel &k_;
    L2BufferCounters &ctr_;
    const fabric::Tick period_;
    l2b::BankMap map_;
    l2b::BankScheduler sched_;
    l2b::TxnMgr txns_;
    l2b::MergeBuffer merge_;
    std::vector<l2b::ReadPipe> pipes_; // per group

    std::deque<Chunk> hhaSnp_, hhaDat_;          // HHA side, waiting for a credit
    std::deque<std::pair<fabric::Cycle, Chunk>> rxSnp_; // in the rx stage (holds a seat)
    std::deque<Chunk> snpFifo_;
    std::deque<Chunk> rxDat_;                    // write chunks arriving / complete in the rx DAT buffer
    int rxDatFlits_ = 0;                         // flits in the rx DAT buffer
    int datSeats_ = 0;                           // DAT flits in the rx stage
    std::deque<std::pair<fabric::Cycle, int>> datArrivals_; // (cycle, flits) leaving the rx stage
    std::deque<std::uint64_t> rdWait_;           // read txns without an rd_buf slot
    std::vector<std::uint64_t> rdBuf_;           // read txns with units left to dispatch, age order
    std::deque<TxData> txDat_;
    int txDatFlits_ = 0;
    std::deque<WrDone> wrDone_;                  // bank writes in progress (sorted by cycle)
    std::deque<std::pair<fabric::Cycle, std::uint64_t>> txRsp_; // write responses (ready cycle, txn)
    std::vector<std::uint64_t> pending_;         // scratch

    fabric::Cycle wakeAt_ = -1, last_ = -1;

    fabric::Cycle cycleOf(fabric::Tick t) const { return (t + period_ - 1) / period_; }
    void wake(fabric::Cycle c);
    void tick(fabric::Cycle c);
    bool work() const;
    void split(std::uint64_t addr, std::uint32_t bytes, bool read, fabric::Tick now, Done done);

    void txData(fabric::Cycle c);
    void txResponse(fabric::Cycle c);
    void rxSnoops(fabric::Cycle c);
    void rxData(fabric::Cycle c);
    void writesToMerge(fabric::Cycle c);
    void snoopsToTxns(fabric::Cycle c);
    void schedule(fabric::Cycle c);
    void pipesToTx(fabric::Cycle c);
    void bankWritesDone(fabric::Cycle c);
    void unitsFor(l2b::Txn &t, std::uint64_t addr, std::uint32_t bytes);
    void complete(std::uint64_t txn, fabric::Tick at);
};

std::unique_ptr<IL2Buffer> makeL2Buffer(const L2BufferConfig &cfg, fabric::SimKernel &k, L2BufferCounters &ctr);

} // namespace memsim

#endif
