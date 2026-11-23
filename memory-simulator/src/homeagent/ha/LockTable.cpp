#include "memsim/homeagent/ha/LockTable.h"
#include "Utils.h"
#include <algorithm>

namespace memsim {
namespace ha {

std::uint64_t LockTable::conflict(std::uint64_t b, std::uint64_t e) const {
    for (std::uint64_t l = b; l < e; l++) {
        auto it = owner_.find(l);
        if (it != owner_.end()) return it->second;
    }
    return 0;
}

void LockTable::lock(std::uint64_t id, std::uint64_t b, std::uint64_t e) {
    ASSERT(!full(), "HA lock table overflow");
    ASSERT(id != 0, "HA lock table: id 0 is reserved");
    for (std::uint64_t l = b; l < e; l++) {
        const bool fresh = owner_.emplace(l, id).second;
        ASSERT(fresh, "HA lock table: line " << l << " is already locked");
    }
    Entry &en = entries_[id];
    en.b = b;
    en.e = e;
    peak_ = std::max(peak_, size());
}

void LockTable::park(std::uint64_t owner, std::uint64_t waiter) { entries_.at(owner).waiters.push_back(waiter); }

std::vector<std::uint64_t> LockTable::release(std::uint64_t id) {
    auto it = entries_.find(id);
    ASSERT(it != entries_.end(), "HA lock table: release of unknown entry " << id);
    for (std::uint64_t l = it->second.b; l < it->second.e; l++) owner_.erase(l);
    std::vector<std::uint64_t> w = std::move(it->second.waiters);
    entries_.erase(it);
    return w;
}

} // namespace ha
} // namespace memsim
