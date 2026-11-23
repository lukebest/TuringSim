#ifndef MEMSIM_L2BUFFER_L2B_TXN_MGR_H
#define MEMSIM_L2BUFFER_L2B_TXN_MGR_H

#include "fabric/Time.h"
#include "memsim/l2buffer/l2b/BankMap.h"
#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace memsim {
namespace l2b {

// Completion of one HHA call (split into several transactions when it is
// longer than max_req_size, or shared by the writes merged into one entry).
struct Join {
    int left = 0;
    fabric::Tick called = 0, last = 0;
    bool read = true;
    std::function<void(fabric::Tick)> done;
};
using JoinPtr = std::shared_ptr<Join>;

// One bank command (2^bank_log_size bytes).
struct Unit {
    std::uint64_t addr = 0; // unit-aligned
    std::uint32_t bytes = 0;
    BankId bank;
};

// One CHI transaction: a read (SNP_ONCE) or a write merge entry.
struct Txn {
    std::uint64_t id = 0;
    bool read = true;
    std::uint64_t line = 0;          // max_req_size line
    std::vector<Unit> pending;       // not yet issued to a bank / correlated
    int unitsLeft = 0;               // not yet completed (write: bank write; read: data sent)
    std::vector<JoinPtr> joins;      // HHA calls served by this transaction
    fabric::Cycle readyAt = 0;       // write: l2_wr_buf_latency elapsed
    bool open = true;                // write: more writes of the line may merge
};

// TL2TxnMgr: mix_queue_capacity transactions plus the per-unit order that
// keeps reads and writes of the same address in arrival order: a unit
// command may only issue when its transaction is the oldest one waiting on
// that unit.
class TxnMgr {
  public:
    explicit TxnMgr(int capacity) : cap_(capacity) {}

    bool full() const { return size() >= cap_; }
    int size() const { return static_cast<int>(txns_.size()); }
    int peak() const { return peak_; }
    bool empty() const { return txns_.empty(); }

    Txn &create(bool read, std::uint64_t line) {
        Txn &t = txns_[++next_];
        t.id = next_;
        t.read = read;
        t.line = line;
        peak_ = std::max(peak_, size());
        return t;
    }
    Txn &at(std::uint64_t id) { return txns_.at(id); }
    void erase(std::uint64_t id) { txns_.erase(id); }

    // Adds `u` to transaction `id` (queued behind the older users of u.addr).
    void addUnit(Txn &t, const Unit &u) {
        t.pending.push_back(u);
        t.unitsLeft++;
        order_[u.addr].push_back(t.id);
    }
    bool isOldest(std::uint64_t id, std::uint64_t unitAddr) const {
        auto it = order_.find(unitAddr);
        return it != order_.end() && !it->second.empty() && it->second.front() == id;
    }
    // The unit command of the oldest user left the queue (issued / correlated).
    void popUnit(std::uint64_t unitAddr) {
        auto it = order_.find(unitAddr);
        it->second.pop_front();
        if (it->second.empty()) order_.erase(it);
    }

  private:
    int cap_;
    int peak_ = 0;
    std::uint64_t next_ = 0;
    std::unordered_map<std::uint64_t, Txn> txns_;
    std::unordered_map<std::uint64_t, std::deque<std::uint64_t>> order_;
};

} // namespace l2b
} // namespace memsim

#endif
