#ifndef MEMSIM_L2BUFFER_L2B_MERGE_BUFFER_H
#define MEMSIM_L2BUFFER_L2B_MERGE_BUFFER_H

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace memsim {
namespace l2b {

// merge_buffer_capacity write entries, one per line (max_req_size). A write
// whose line has an entry that is still open (inside l2_wr_buf_latency and
// not passed by a read of the line) joins it; otherwise it needs a new entry
// (and a transaction). Entries are kept in age order for the bank scheduler.
class MergeBuffer {
  public:
    explicit MergeBuffer(int capacity) : cap_(capacity) {}

    bool full() const { return static_cast<int>(entries_.size()) >= cap_; }
    int size() const { return static_cast<int>(entries_.size()); }
    int peak() const { return peak_; }
    // Open entry of `line`, 0 if none.
    std::uint64_t open(std::uint64_t line) const {
        auto it = open_.find(line);
        return it == open_.end() ? 0 : it->second;
    }
    void add(std::uint64_t line, std::uint64_t txn) {
        entries_.push_back(txn);
        open_[line] = txn;
        peak_ = std::max(peak_, size());
    }
    // No more merging into the entry of `line` (it left the write buffer, or
    // a read of the line arrived and must not be passed).
    void close(std::uint64_t line) { open_.erase(line); }
    void remove(std::uint64_t txn) { entries_.erase(std::find(entries_.begin(), entries_.end(), txn)); }
    const std::vector<std::uint64_t> &entries() const { return entries_; }

  private:
    int cap_;
    int peak_ = 0;
    std::vector<std::uint64_t> entries_;
    std::unordered_map<std::uint64_t, std::uint64_t> open_;
};

} // namespace l2b
} // namespace memsim

#endif
