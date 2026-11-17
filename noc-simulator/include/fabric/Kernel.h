#ifndef FABRIC_KERNEL_H
#define FABRIC_KERNEL_H

#include "fabric/Time.h"
#include <functional>
#include <queue>
#include <string>
#include <vector>

namespace fabric {

// A component that advances on the edges of one clock domain.
//
// Two-phase contract (same for the NoC and for cycle-accurate nodes):
//   evaluate(c): read state committed before this tick, compute, stage writes
//   commit(c):   make staged writes visible
// All evaluate() calls of a tick run before any commit() of that tick, so the
// order in which components were registered never changes results.
class Clocked {
  public:
    virtual ~Clocked() = default;
    virtual void evaluate(Cycle cycle) = 0;
    virtual void commit(Cycle) {}
};

// Mixed multi-clock + discrete-event scheduler.
//
// Per time point T the order is fixed:
//   1. all events scheduled at T (FIFO among equal times)
//   2. evaluate() of every Clocked whose domain has an edge at T
//   3. commit()   of the same components
// Transaction-level nodes only use scheduleAt(); cycle-accurate nodes register
// as Clocked in their own domain. Both can coexist in one simulation.
class SimKernel {
  public:
    using Event = std::function<void()>;

    ClockDomain addDomain(const std::string &name, double ghz);
    ClockDomain addDomainPeriod(const std::string &name, Tick period);
    const ClockDomain &domain(int id) const { return domains_[id].info; }
    int domainCount() const { return static_cast<int>(domains_.size()); }

    void addClocked(const ClockDomain &d, Clocked *c);

    // Schedule an event at absolute time t (t >= now()).
    void scheduleAt(Tick t, Event e);
    void scheduleIn(Tick delay, Event e) { scheduleAt(now_ + delay, std::move(e)); }

    Tick now() const { return now_; }
    // Number of edges of domain d that have already fired.
    Cycle cycles(const ClockDomain &d) const { return domains_[d.id].nextCycle; }
    // Time of the next edge of d at or after now().
    Tick nextEdge(const ClockDomain &d) const;

    // Advance to the next time point and process it. Returns false when there
    // is nothing left to do (no events and no clocked components).
    bool step();
    void runUntil(Tick t);
    // Run until pred() is true (checked after each time point) or t is hit.
    void runUntil(const std::function<bool()> &pred, Tick limit);

  private:
    struct Domain {
        ClockDomain info;
        std::vector<Clocked *> members;
        Cycle nextCycle = 0; // index of the next edge to fire
        Tick edgeTime(Cycle c) const { return c * info.period; }
    };
    struct Pending {
        Tick time;
        std::uint64_t seq;
        Event ev;
    };
    struct Later {
        bool operator()(const Pending &a, const Pending &b) const {
            return a.time != b.time ? a.time > b.time : a.seq > b.seq;
        }
    };

    std::vector<Domain> domains_;
    std::priority_queue<Pending, std::vector<Pending>, Later> events_;
    std::uint64_t seq_ = 0;
    Tick now_ = 0;
    std::vector<Domain *> firing_;
};

} // namespace fabric

#endif
