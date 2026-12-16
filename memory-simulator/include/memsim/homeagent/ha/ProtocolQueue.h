#ifndef MEMSIM_HOMEAGENT_HA_PROTOCOL_QUEUE_H
#define MEMSIM_HOMEAGENT_HA_PROTOCOL_QUEUE_H

#include <algorithm>
#include <cstdint>
#include <deque>
#include <vector>

namespace memsim {
namespace ha {

// p_protocol_que_depth slots per pipeline. A request holds its pipe's slot
// from ingress until it owns a lock table entry; requests parked on a line
// lock (removed from the per-pipe FIFO) keep their slot. When a pipe's queue
// is full the rx buffer stops draining that pipe and the NoC is back-pressured.
class ProtocolQueue {
  public:
    ProtocolQueue(int capacity, int pipelines)
        : cap_(capacity), used_(static_cast<std::size_t>(pipelines), 0), peak_(static_cast<std::size_t>(pipelines), 0),
          fifo_(static_cast<std::size_t>(pipelines)) {}

    bool full(int pipe) const { return used_[static_cast<std::size_t>(pipe)] >= cap_; }
    int size(int pipe) const { return used_[static_cast<std::size_t>(pipe)]; }
    int size() const {
        int total = 0;
        for (int u : used_) total += u;
        return total;
    }
    int peak() const {
        int m = 0;
        for (int p : peak_) m = std::max(m, p);
        return m;
    }
    bool empty() const { return size() == 0; }

    void push(int pipe, std::uint64_t id) {
        const auto pu = static_cast<std::size_t>(pipe);
        fifo_[pu].push_back(id);
        used_[pu]++;
        peak_[pu] = std::max(peak_[pu], used_[pu]);
    }
    // Waiting (not parked) requests of `pipe`, oldest first.
    std::deque<std::uint64_t> &fifo(int pipe) { return fifo_[static_cast<std::size_t>(pipe)]; }
    const std::deque<std::uint64_t> &fifo(int pipe) const { return fifo_[static_cast<std::size_t>(pipe)]; }
    // A request (waiting or parked) got its lock entry and leaves the queue.
    void release(int pipe) { used_[static_cast<std::size_t>(pipe)]--; }

  private:
    int cap_;
    std::vector<int> used_, peak_;
    std::vector<std::deque<std::uint64_t>> fifo_;
};

} // namespace ha
} // namespace memsim

#endif
