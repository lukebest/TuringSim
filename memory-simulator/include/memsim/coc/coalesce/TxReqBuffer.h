#ifndef MEMSIM_COC_COALESCE_TX_REQ_BUFFER_H
#define MEMSIM_COC_COALESCE_TX_REQ_BUFFER_H

#include "Utils.h"
#include "memsim/coc/CoalesceBuffer.h"
#include <deque>

namespace memsim {

struct TxSlot {
    DownReqPtr down;
    fabric::Cycle readyAt = 0; // first cycle it may be sent
};

// Bounded FIFO of downstream requests waiting to leave the COC. Used for the
// tx request buffer (p_tx_req_buf_capacity, lock table entries) and for the
// bypass FIFO (p_bypass_fifo_size).
class TxQueue {
  public:
    explicit TxQueue(int capacity) : cap_(capacity) {}

    bool full() const { return size() >= cap_; }
    bool empty() const { return q_.empty(); }
    int size() const { return static_cast<int>(q_.size()); }
    bool ready(fabric::Cycle c) const { return !q_.empty() && q_.front().readyAt <= c; }
    const TxSlot &front() const { return q_.front(); }

    void push(TxSlot s) {
        ASSERT(!full(), "tx queue overflow");
        q_.push_back(std::move(s));
    }
    TxSlot pop() {
        TxSlot s = std::move(q_.front());
        q_.pop_front();
        return s;
    }

  private:
    int cap_;
    std::deque<TxSlot> q_;
};

using TxReqBuffer = TxQueue;
using BypassFifo = TxQueue;

} // namespace memsim

#endif
