#ifndef MEMSIM_L2BUFFER_L2B_READ_PIPE_H
#define MEMSIM_L2BUFFER_L2B_READ_PIPE_H

#include "fabric/Time.h"
#include <cstdint>
#include <deque>
#include <unordered_map>
#include <utility>
#include <vector>

namespace memsim {
namespace l2b {

// Read pipe of one bank group (l2_pipe_depth) with its pipe monitor and
// correlation buffer (correlation_buffer_capacity): a read of a unit that is
// already in flight in the pipe attaches to that entry instead of reading
// the bank again (rdDispatch, doc 4.4). Entries leave in issue order.
class ReadPipe {
  public:
    struct Entry {
        std::uint64_t unit = 0;
        fabric::Cycle exit = 0;                                    // cycle the data leaves the pipe
        std::vector<std::pair<std::uint64_t, std::uint32_t>> txns; // (transaction, bytes) served
    };

    ReadPipe(int depth, int corrCapacity) : depth_(depth), corrCap_(corrCapacity) {}

    // Reads issued and not yet handed to the tx data buffer.
    int occupancy() const { return static_cast<int>(q_.size()); }
    bool full() const { return occupancy() >= depth_; }
    void issue(std::uint64_t unit, std::uint64_t txn, std::uint32_t bytes, fabric::Cycle exit);
    // Attaches `txn` to the in-flight read of `unit` if there is one and the
    // correlation buffer has room.
    bool correlate(std::uint64_t unit, std::uint64_t txn, std::uint32_t bytes);
    // A write to `unit` was issued: in-flight data of it is stale for later reads.
    void invalidate(std::uint64_t unit) { live_.erase(unit); }
    // Oldest entry whose data has left the pipe by cycle c, nullptr if none.
    Entry *ready(fabric::Cycle c) { return !q_.empty() && q_.front().exit <= c ? &q_.front() : nullptr; }
    void pop();

  private:
    int depth_, corrCap_;
    int corrUsed_ = 0;
    std::uint64_t seq_ = 0, popped_ = 0; // q_.front() has sequence number popped_
    std::deque<Entry> q_;
    std::unordered_map<std::uint64_t, std::uint64_t> live_; // unit -> sequence number of its latest read
};

} // namespace l2b
} // namespace memsim

#endif
