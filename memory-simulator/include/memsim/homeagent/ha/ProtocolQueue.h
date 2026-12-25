#ifndef MEMSIM_HOMEAGENT_HA_PROTOCOL_QUEUE_H
#define MEMSIM_HOMEAGENT_HA_PROTOCOL_QUEUE_H

#include <algorithm>
#include <cstdint>
#include <deque>
#include <vector>

namespace memsim {
namespace ha {

// p_protocol_que_depth slots per HHA. By default (shared=true) the slots are a
// single per-HHA pool shared by all pipelines (06_hha_l2buf.md 3.3); split mode
// (shared=false) keeps one pool of `capacity` slots per pipeline (Round 19).
// A request holds its slot from ingress until it owns a lock table entry;
// requests parked on a line lock (removed from the per-pipe FIFO) keep their
// slot. When the pool is full the rx buffer stops draining and the NoC is
// back-pressured.
class ProtocolQueue {
  public:
    ProtocolQueue(int capacity, int pipelines, bool shared = true)
        : cap_(capacity), shared_(shared), used_(static_cast<std::size_t>(pipelines), 0),
          peak_(static_cast<std::size_t>(pipelines), 0), fifo_(static_cast<std::size_t>(pipelines)) {}

    bool full(int pipe) const {
        return shared_ ? total_ >= cap_ : used_[static_cast<std::size_t>(pipe)] >= cap_;
    }
    int size(int pipe) const {
        return shared_ ? total_ : used_[static_cast<std::size_t>(pipe)];
    }
    int size() const {
        if (shared_) return total_;
        int total = 0;
        for (int u : used_) total += u;
        return total;
    }
    int peak() const {
        if (shared_) return peakTotal_;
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
        total_++;
        peakTotal_ = std::max(peakTotal_, total_);
    }
    // Waiting (not parked) requests of `pipe`, oldest first.
    std::deque<std::uint64_t> &fifo(int pipe) { return fifo_[static_cast<std::size_t>(pipe)]; }
    const std::deque<std::uint64_t> &fifo(int pipe) const { return fifo_[static_cast<std::size_t>(pipe)]; }
    // A request (waiting or parked) got its lock entry and leaves the queue.
    void release(int pipe) {
        used_[static_cast<std::size_t>(pipe)]--;
        total_--;
    }

  private:
    int cap_;
    bool shared_;
    int total_ = 0, peakTotal_ = 0;
    std::vector<int> used_, peak_;
    std::vector<std::deque<std::uint64_t>> fifo_;
};

} // namespace ha
} // namespace memsim

#endif
