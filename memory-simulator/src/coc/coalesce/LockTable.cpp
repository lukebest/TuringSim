#include "memsim/coc/coalesce/LockTable.h"
#include "Utils.h"
#include <algorithm>

namespace memsim {

LockTable::LockTable(int capacityPerPipe, std::uint32_t lineBytes, std::uint32_t sectorBytes, int maxMembers, int pipes)
    : cap_(capacityPerPipe), lineBytes_(lineBytes), sectorBytes_(sectorBytes), maxMembers_(maxMembers),
      pipeCount_(static_cast<std::size_t>(std::max(1, pipes)), 0) {}

LockTable::Lookup LockTable::lookup(const CocReq &r) const {
    const LockEntry *hit = nullptr;
    for (std::uint64_t l = lineBegin(r.addr); l < lineEnd(r.addr, r.size); l++) {
        auto it = owner_.find(l);
        if (it == owner_.end()) continue;
        const LockEntry &e = entries_.at(it->second);
        if (hit && hit != &e) return {Hit::Conflict, hit->down->id};
        hit = &e;
    }
    if (!hit) return {Hit::Miss, 0};
    const DownReq &d = *hit->down;
    const std::uint64_t sb = r.addr / sectorBytes_;
    const std::uint64_t se = (r.addr + std::max<std::uint32_t>(r.size, 1) + sectorBytes_ - 1) / sectorBytes_;
    const bool sameKind = r.kind == d.kind && (r.kind == CocKind::Read || r.kind == CocKind::Write);
    const bool contained = sb >= hit->sectorBegin && se <= hit->sectorEnd;
    const bool room = static_cast<int>(d.members.size()) < maxMembers_;
    const bool open = r.kind == CocKind::Read || hit->stage != LockEntry::Stage::Issued;
    if (!d.bypass && sameKind && contained && room && open) return {Hit::Merge, d.id};
    return {Hit::Conflict, d.id};
}

LockEntry &LockTable::insert(const DownReqPtr &d, int lane) {
    ASSERT(lane >= 0 && lane < static_cast<int>(pipeCount_.size()), "lock table lane out of range");
    ASSERT(!full(lane), "lock table overflow on lane " << lane);
    ASSERT(!entries_.count(d->id), "lock table entry " << d->id << " exists");
    LockEntry &e = entries_[d->id];
    e.down = d;
    e.sectorBegin = d->addr / sectorBytes_;
    e.sectorEnd = (d->addr + std::max<std::uint32_t>(d->size, 1) + sectorBytes_ - 1) / sectorBytes_;
    e.lane = lane;
    pipeCount_[static_cast<std::size_t>(lane)]++;
    for (std::uint64_t l = lineBegin(d->addr); l < lineEnd(d->addr, d->size); l++) {
        ASSERT(!owner_.count(l), "cache line " << l << " locked twice");
        owner_[l] = d->id;
    }
    return e;
}

LockEntry *LockTable::find(std::uint64_t id) {
    auto it = entries_.find(id);
    return it == entries_.end() ? nullptr : &it->second;
}

std::vector<std::uint64_t> LockTable::erase(std::uint64_t id) {
    auto it = entries_.find(id);
    ASSERT(it != entries_.end(), "lock table has no entry " << id);
    const DownReq &d = *it->second.down;
    pipeCount_[static_cast<std::size_t>(it->second.lane)]--;
    for (std::uint64_t l = lineBegin(d.addr); l < lineEnd(d.addr, d.size); l++) owner_.erase(l);
    std::vector<std::uint64_t> waiters = std::move(it->second.waiters);
    entries_.erase(it);
    return waiters;
}

} // namespace memsim
