#ifndef MEMSIM_COC_COALESCE_SCHEDULE_BUFFER_H
#define MEMSIM_COC_COALESCE_SCHEDULE_BUFFER_H

#include "Utils.h"
#include "memsim/coc/CoalesceBuffer.h"
#include <map>

namespace memsim {

struct SchdEntry {
    enum class State { Waiting, InPipe, Parked };
    CocReqPtr req;
    State state = State::Waiting;
    fabric::Cycle readyAt = 0; // first cycle it may enter a pipe lane
};

// p_schedule_buffer_size requests between the rx buffer and the pipeline. An
// entry stays here while it is in a pipe lane and while it is parked (address
// conflict, or lock table full); it leaves once it is merged, locked or
// bypassed.
class ScheduleBuffer {
  public:
    explicit ScheduleBuffer(int capacity) : cap_(capacity) {}

    bool full() const { return size() >= cap_; }
    bool empty() const { return entries_.empty(); }
    int size() const { return static_cast<int>(entries_.size()); }

    void add(const CocReqPtr &r, fabric::Cycle readyAt) {
        ASSERT(!full(), "schedule buffer overflow");
        entries_[r->id] = {r, SchdEntry::State::Waiting, readyAt};
    }
    SchdEntry &at(std::uint64_t id) {
        auto it = entries_.find(id);
        ASSERT(it != entries_.end(), "schedule buffer has no request " << id);
        return it->second;
    }
    void erase(std::uint64_t id) { entries_.erase(id); }
    // Parked -> Waiting, eligible from `cycle`.
    void wake(std::uint64_t id, fabric::Cycle cycle) {
        SchdEntry &e = at(id);
        ASSERT(e.state == SchdEntry::State::Parked, "waking request " << id << " that is not parked");
        e.state = SchdEntry::State::Waiting;
        e.readyAt = cycle;
    }
    // Age order (request ids increase with arrival).
    std::map<std::uint64_t, SchdEntry> &entries() { return entries_; }

  private:
    int cap_;
    std::map<std::uint64_t, SchdEntry> entries_;
};

} // namespace memsim

#endif
