#include "fabric/Kernel.h"
#include "Utils.h"
#include <limits>

namespace fabric {

ClockDomain SimKernel::addDomain(const std::string &name, double ghz) {
    ASSERT(ghz > 0, "clock frequency must be positive: " << name);
    return addDomainPeriod(name, periodFromGHz(ghz));
}

ClockDomain SimKernel::addDomainPeriod(const std::string &name, Tick period) {
    ASSERT(period > 0, "clock period must be positive: " << name);
    // Equal periods are the same clock (edges coincide), so components share
    // one domain; the first name is kept for reporting.
    for (const auto &d : domains_)
        if (d.info.period == period)
            return d.info;
    Domain d;
    d.info.id = static_cast<int>(domains_.size());
    d.info.name = name;
    d.info.period = period;
    // Domains created mid-run start at their first edge >= now.
    d.nextCycle = (now_ + period - 1) / period;
    domains_.push_back(d);
    return domains_.back().info;
}

void SimKernel::addClocked(const ClockDomain &d, Clocked *c) {
    ASSERT(d.id >= 0 && d.id < domainCount(), "unknown clock domain");
    domains_[d.id].members.push_back(c);
}

void SimKernel::scheduleAt(Tick t, Event e) {
    ASSERT(t >= now_, "event scheduled in the past: " << t << " < " << now_);
    events_.push({t, seq_++, std::move(e)});
}

Tick SimKernel::nextEdge(const ClockDomain &d) const {
    return domains_[d.id].edgeTime(domains_[d.id].nextCycle);
}

bool SimKernel::step() {
    Tick next = std::numeric_limits<Tick>::max();
    for (auto &d : domains_)
        if (!d.members.empty())
            next = std::min(next, d.edgeTime(d.nextCycle));
    if (!events_.empty())
        next = std::min(next, events_.top().time);
    if (next == std::numeric_limits<Tick>::max())
        return false;

    now_ = next;
    // 1. events (events scheduled at now_ by other events also run now)
    while (!events_.empty() && events_.top().time == now_) {
        Event ev = std::move(const_cast<Pending &>(events_.top()).ev);
        events_.pop();
        ev();
    }
    // 2./3. clock edges
    firing_.clear();
    for (auto &d : domains_)
        if (!d.members.empty() && d.edgeTime(d.nextCycle) == now_)
            firing_.push_back(&d);
    for (Domain *d : firing_)
        for (Clocked *c : d->members)
            c->evaluate(d->nextCycle);
    for (Domain *d : firing_)
        for (Clocked *c : d->members)
            c->commit(d->nextCycle);
    for (Domain *d : firing_)
        d->nextCycle++;
    // Domains without members still track time so cycles() stays meaningful.
    for (auto &d : domains_)
        if (d.members.empty())
            d.nextCycle = (now_ + d.info.period) / d.info.period;
    return true;
}

void SimKernel::runUntil(Tick t) {
    runUntil([] { return false; }, t);
}

void SimKernel::runUntil(const std::function<bool()> &pred, Tick limit) {
    while (true) {
        Tick next = std::numeric_limits<Tick>::max();
        for (auto &d : domains_)
            if (!d.members.empty())
                next = std::min(next, d.edgeTime(d.nextCycle));
        if (!events_.empty())
            next = std::min(next, events_.top().time);
        if (next > limit)
            break;
        if (!step())
            break;
        if (pred())
            break;
    }
}

} // namespace fabric
