#ifndef MEMSIM_HOMEAGENT_HA_PROTOCOL_QUEUE_H
#define MEMSIM_HOMEAGENT_HA_PROTOCOL_QUEUE_H

#include <algorithm>
#include <cstdint>
#include <deque>
#include <vector>

namespace memsim {
namespace ha {

// p_protocol_que_depth slots shared by all pipelines. A request holds its slot
// from ingress until it owns a lock table entry; requests parked on a line
// lock (removed from the per-pipe FIFO) keep their slot. When the queue is
// full the rx buffer stops draining and the NoC is back-pressured.
class ProtocolQueue {
  public:
    ProtocolQueue(int capacity, int pipelines) : cap_(capacity), fifo_(static_cast<std::size_t>(pipelines)) {}

    bool full() const { return used_ >= cap_; }
    int size() const { return used_; }
    int peak() const { return peak_; }
    bool empty() const { return used_ == 0; }

    void push(int pipe, std::uint64_t id) {
        fifo_[static_cast<std::size_t>(pipe)].push_back(id);
        used_++;
        peak_ = std::max(peak_, used_);
    }
    // Waiting (not parked) requests of `pipe`, oldest first.
    std::deque<std::uint64_t> &fifo(int pipe) { return fifo_[static_cast<std::size_t>(pipe)]; }
    const std::deque<std::uint64_t> &fifo(int pipe) const { return fifo_[static_cast<std::size_t>(pipe)]; }
    // A request (waiting or parked) got its lock entry and leaves the queue.
    void release() { used_--; }

  private:
    int cap_;
    int used_ = 0, peak_ = 0;
    std::vector<std::deque<std::uint64_t>> fifo_;
};

} // namespace ha
} // namespace memsim

#endif
