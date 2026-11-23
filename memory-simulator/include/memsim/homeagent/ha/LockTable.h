#ifndef MEMSIM_HOMEAGENT_HA_LOCK_TABLE_H
#define MEMSIM_HOMEAGENT_HA_LOCK_TABLE_H

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace memsim {
namespace ha {

// p_lock_table_capacity in-flight transactions. Each entry locks every cache
// line [lineBegin, lineEnd) of its request, so a line has at most one owner
// and accesses to one line are serialised. A request that hits a locked line
// parks on the owner and is handed back when the owner releases.
class LockTable {
  public:
    explicit LockTable(int capacity) : cap_(capacity) {}

    bool full() const { return size() >= cap_; }
    int size() const { return static_cast<int>(entries_.size()); }
    int peak() const { return peak_; }
    // Owner of the first locked line in [b, e), 0 if none is locked.
    std::uint64_t conflict(std::uint64_t b, std::uint64_t e) const;
    void lock(std::uint64_t id, std::uint64_t b, std::uint64_t e);
    void park(std::uint64_t owner, std::uint64_t waiter);
    // Unlocks `id` and returns its parked waiters in arrival order.
    std::vector<std::uint64_t> release(std::uint64_t id);

  private:
    struct Entry {
        std::uint64_t b = 0, e = 0;
        std::vector<std::uint64_t> waiters;
    };
    int cap_;
    int peak_ = 0;
    std::unordered_map<std::uint64_t, Entry> entries_;
    std::unordered_map<std::uint64_t, std::uint64_t> owner_; // line -> entry id
};

} // namespace ha
} // namespace memsim

#endif
