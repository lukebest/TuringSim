#ifndef MEMSIM_COC_COALESCE_LOCK_TABLE_H
#define MEMSIM_COC_COALESCE_LOCK_TABLE_H

#include "memsim/coc/CoalesceBuffer.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace memsim {

struct LockEntry {
    enum class Stage { WaitTx, InTx, Issued }; // waiting for / in the tx request buffer, sent
    DownReqPtr down;
    std::uint64_t sectorBegin = 0, sectorEnd = 0; // [begin, end) in sectors
    Stage stage = Stage::WaitTx;
    int lane = 0;
    std::vector<std::uint64_t> waiters; // parked schedule-buffer entries
};

// p_lock_table_capacity in-flight downstream requests per local pipe. Each
// entry locks every cache line its range touches (a 512B request locks two
// lines as one entry), so a line has at most one owner. Lookup decides the
// pipeline outcome:
//   Merge    exactly one owner, same kind (read or write, never atomics), the
//            request's sectors lie inside the entry's, fewer than
//            p_coalesce_buffer_max_coalesce_number members, and for writes
//            the entry has not been sent yet;
//   Conflict any other overlap (the request waits for that entry to retire);
//   Miss     no owner.
class LockTable {
  public:
    enum class Hit { Miss, Merge, Conflict };
    struct Lookup {
        Hit hit = Hit::Miss;
        std::uint64_t id = 0; // entry merged into / conflicting with
    };

    LockTable(int capacityPerPipe, std::uint32_t lineBytes, std::uint32_t sectorBytes, int maxMembers, int pipes = 1);

    Lookup lookup(const CocReq &r) const;
    bool full() const { return size() >= cap_ * static_cast<int>(pipeCount_.size()); }
    bool full(int lane) const { return pipeCount_[static_cast<std::size_t>(lane)] >= cap_; }
    int freeSlots(int lane) const { return std::max(0, cap_ - pipeCount_[static_cast<std::size_t>(lane)]); }
    int totalFreeSlots() const { return std::max(0, cap_ * static_cast<int>(pipeCount_.size()) - size()); }
    int size() const { return static_cast<int>(entries_.size()); }
    LockEntry &insert(const DownReqPtr &d, int lane = 0);
    LockEntry *find(std::uint64_t id);
    // Removes the entry and returns its parked waiters.
    std::vector<std::uint64_t> erase(std::uint64_t id);

  private:
    int cap_;
    std::uint32_t lineBytes_, sectorBytes_;
    int maxMembers_;
    std::vector<int> pipeCount_;
    std::unordered_map<std::uint64_t, LockEntry> entries_;
    std::unordered_map<std::uint64_t, std::uint64_t> owner_; // cache line -> entry id

    std::uint64_t lineBegin(std::uint64_t addr) const { return addr / lineBytes_; }
    std::uint64_t lineEnd(std::uint64_t addr, std::uint32_t size) const {
        return (addr + std::max<std::uint32_t>(size, 1) + lineBytes_ - 1) / lineBytes_;
    }
};

} // namespace memsim

#endif
