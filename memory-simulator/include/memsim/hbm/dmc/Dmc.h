#ifndef MEMSIM_HBM_DMC_DMC_H
#define MEMSIM_HBM_DMC_DMC_H

#include "fabric/Kernel.h"
#include "memsim/api/HbmIf.h"
#include "memsim/hbm/HbmConfig.h"
#include "memsim/hbm/dmc/AddressMap.h"
#include "memsim/hbm/dmc/BankState.h"
#include "memsim/hbm/dmc/Refresh.h"
#include <deque>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace memsim {
namespace hbm {

// One AXI request as the DMC sees it (split into BL8 bursts inside).
struct DmcReq {
    bool read = true;
    std::uint64_t addr = 0;
    std::uint32_t bytes = 0;
    fabric::Tick issued = 0, last = 0;
    int left = 0;      // bursts not yet completed / accepted
    IDmc::Done done;
};
using DmcReqPtr = std::shared_ptr<DmcReq>;

// DMC of one channel (DRAMSim MemorySystemTop behind LPINTF), one tick per
// DFI cycle while it has work:
//   arrivals ─▶ read / write burst queues (rd_queue_depth / wr_queue_depth;
//   full: the request waits at AR / AW) ─▶ per cycle one row command
//   (ACT / PRE) and one column command (RD / WR), HBM's separate row and
//   column command buses.
// Scheduling (ZHUQUE_ENABLE): FR-FCFS, row hits first, then the oldest; a
// request older than TIMEOUT_PRI_* goes first (and may close rows others hit). Writes are posted
// and drained in batches (wr_drain_high / wr_drain_low) or when no read
// waits; a read of a queued write burst is forwarded from the write queue.
class Dmc {
  public:
    // Read burst data off the DRAM bus (end tick) / write burst taken into
    // the write queue.
    using BurstCb = std::function<void(const DmcReqPtr &, fabric::Tick)>;

    Dmc(const HbmConfig &cfg, fabric::SimKernel &k, HbmCounters &ctr, BurstCb readData, BurstCb writeTaken);

    // `r` reaches the DMC (after the AXI address / data channels) at `at`.
    void submit(const DmcReqPtr &r, fabric::Tick at);
    bool busy() const;

  private:
    struct Burst {
        DmcReqPtr req;
        std::uint64_t addr = 0;
        DramAddr dram;
        fabric::Cycle enq = 0;
    };
    struct Pending {
        fabric::Tick at;
        DmcReqPtr req;
    };

    const HbmConfig &cfg_;
    fabric::SimKernel &k_;
    HbmCounters &ctr_;
    BurstCb readData_, writeTaken_;
    const fabric::Tick period_;
    const fabric::Cycle timeoutRd_, timeoutWr_; // DFI cycles
    AddressMap map_;
    BankState banks_;
    Refresh refresh_;
    std::deque<Pending> ar_, aw_;               // waiting for queue room (AXI order)
    std::vector<Burst> rdQ_, wrQ_;              // age order
    std::unordered_map<std::uint64_t, int> wrAddrs_; // queued write bursts per address
    // [read ? 0 : 1][bank][row] queued bursts: a row is kept open while bursts
    // of the queue being served still hit it.
    std::vector<std::unordered_map<std::uint64_t, int>> rowUsers_[2];
    bool draining_ = false;
    int inFlight_ = 0;                          // read data bursts on their way back
    fabric::Cycle wakeAt_ = -1, last_ = -1;

    fabric::Cycle cycleOf(fabric::Tick t) const { return (t + period_ - 1) / period_; }
    void wake(fabric::Cycle c);
    void tick(fabric::Cycle c);
    bool work() const { return !rdQ_.empty() || !wrQ_.empty(); }
    void admit(fabric::Cycle c);
    void enqueue(std::vector<Burst> &q, const DmcReqPtr &r, fabric::Cycle c);
    // `hold`: bank whose open row must not take new column commands (-1: none).
    int pickColumn(std::vector<Burst> &q, bool read, fabric::Cycle c, const DmcReq *only, int hold = -1);
    bool rowCommand(std::vector<Burst> &q, fabric::Cycle c, const DmcReq *only);
    void remove(std::vector<Burst> &q, int i);
};

} // namespace hbm
} // namespace memsim

#endif
