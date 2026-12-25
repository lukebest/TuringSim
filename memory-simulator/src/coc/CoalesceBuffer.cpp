// Default coalesce buffer: event-driven, time in COC cycles.
//
//   push ──rx lat──▶ ScheduleBuffer ──▶ PipeLanes (4 stages) ──▶ LockTable lookup
//                         │                                     ├─ merge    ─▶ joins the entry
//                         │                                     ├─ conflict ─▶ parked until it retires
//                         │                                     └─ miss     ─▶ new entry ─▶ TxReqBuffer
//                         └─ full (policy 0) ──▶ BypassFifo ◀── lock table full (doze bypass)
//   TxReqBuffer / BypassFifo ──(1 REQ per cycle, read limiter, IO window)──▶ Host::onIssue
//
// Nothing ticks while idle: every state change schedules the cycle in which
// something can happen next.
#include "Utils.h"
#include "memsim/coc/CoalesceBuffer.h"
#include "memsim/coc/coalesce/LockTable.h"
#include "memsim/coc/coalesce/PipeLanes.h"
#include "memsim/coc/coalesce/RateLimiter.h"
#include "memsim/coc/coalesce/ScheduleBuffer.h"
#include "memsim/coc/coalesce/TxReqBuffer.h"
#include <algorithm>
#include <deque>
#include <limits>
#include <set>

namespace memsim {

namespace {

using fabric::Cycle;
using fabric::Tick;

class CoalesceBuffer final : public ICoalesceBuffer {
  public:
    CoalesceBuffer(const CocConfig &cfg, fabric::SimKernel &k, Host &host, CocCounters &ctr,
                   std::shared_ptr<const Interleaver> intlv, int topDie)
        : cfg_(cfg), k_(k), host_(host), ctr_(ctr), period_(fabric::periodFromGHz(cfg.ghz)),
          intlv_(std::move(intlv)), topDie_(topDie),
          schd_(cfg.scheduleBuffer), lanes_(cfg.pipeLanes, cfg.interleaveBytes, intlv_, topDie_),
          lock_(cfg.lockTable, cfg.cachelineBytes, cfg.sectorBytes(), cfg.maxCoalesce, cfg.pipeLanes),
          txReq_(cfg.txReqBuffer), bypass_(cfg.bypassFifo),
          limiters_{RateLimiter(cfg.rdReqLimit, cfg.rdReqLimitBytesPerCycle, cfg.rdReqLimitThreshold),
                    RateLimiter(cfg.rdReqLimit, cfg.rdReqLimitBytesPerCycle, cfg.rdReqLimitThreshold)} {}

    bool canAccept() const override {
        return !schd_.full() || (cfg_.schdBufFullPolicy == 0 && !bypass_.full());
    }
    void push(CocReqPtr req, Tick now) override;
    void retire(std::uint64_t downId, Tick now) override;
    bool busy() const override {
        return !schd_.empty() || lock_.size() > 0 || !txReq_.empty() || !bypass_.empty() || !bypassOut_.empty();
    }
    int lockUsed() const override { return lock_.size(); }
    int lockCapacity() const override { return cfg_.lockTable * cfg_.pipeLanes; }

  private:
    const CocConfig cfg_;
    fabric::SimKernel &k_;
    Host &host_;
    CocCounters &ctr_;
    const Tick period_;
    std::shared_ptr<const Interleaver> intlv_;
    const int topDie_;
    ScheduleBuffer schd_;
    PipeLanes lanes_;
    LockTable lock_;
    TxReqBuffer txReq_;
    BypassFifo bypass_;
    RateLimiter limiters_[2];
    std::deque<std::uint64_t> waitTx_;      // locked entries waiting for a tx request buffer slot
    std::deque<std::uint64_t> lockWaiters_; // requests cancelled because the lock table was full
    std::set<std::uint64_t> bypassOut_;     // bypassed requests sent, not yet retired
    std::set<Cycle> wakeups_;
    std::uint64_t nextDown_ = 0;
    Cycle lastIssue_[2] = {-1, -1};
    Cycle stallCountedTo_[2] = {0, 0};
    bool preferBypass_[2] = {false, false};

    Cycle cycleOf(Tick t) const { return (t + period_ - 1) / period_; }
    Tick tickOf(Cycle c) const { return c * period_; }
    void peak(std::int64_t &p, int v) { p = std::max<std::int64_t>(p, v); }
    bool splitChannels() const { return cfg_.topUseSnpForReq && intlv_ != nullptr; }
    int channelOf(std::uint64_t addr) const {
        if (!splitChannels()) return 0;
        try {
            const int ioPort = topDie_ >= 0 ? intlv_->daw(addr, topDie_).ioPortId : intlv_->daw(addr).ioPortId;
            return (ioPort & 1) ? 0 : 1;
        } catch (const std::exception &) {
            return 0;
        }
    }

    void wake(Cycle c);
    void tick(Cycle c);
    void schedule(Cycle c);
    void issue(Cycle c);
    void pipeDone(std::uint64_t id, Cycle c);
    DownReqPtr newDown(const CocReqPtr &leader, bool bypass);
    void grant(const CocReqPtr &r, const DownReqPtr &d, Cycle c);
    void toBypass(const CocReqPtr &r, Cycle c);
    void enqueueTx(LockEntry &e, Cycle c);
    void wakeLockWaiters(Cycle c);
};

void CoalesceBuffer::wake(Cycle c) {
    c = std::max(c, cycleOf(k_.now()));
    if (!wakeups_.insert(c).second) return;
    k_.scheduleAt(tickOf(c), [this, c] {
        wakeups_.erase(c);
        tick(c);
    });
}

void CoalesceBuffer::tick(Cycle c) {
    issue(c);
    schedule(c);
    // Occupancy at the most recent state change: a request left over here
    // after the last event is the one the buffer never served.
    ctr_.endSchd = schd_.size();
    ctr_.endLock = lock_.size();
    ctr_.endTxReq = txReq_.size();
    ctr_.endBypass = bypass_.size();
    ctr_.endWaitTx = static_cast<std::int64_t>(waitTx_.size());
    ctr_.endLockWaiters = static_cast<std::int64_t>(lockWaiters_.size());
    ctr_.lastActiveCycle = c;
    ctr_.endTxReadyIn = txReq_.empty() ? 0 : std::max<std::int64_t>(0, txReq_.front().readyAt - c);
    ctr_.endLimiterLevel = static_cast<std::int64_t>(std::max(limiters_[0].level(c), limiters_[1].level(c)));
    ctr_.endCanIssue = (host_.canIssue(false) || (splitChannels() && host_.canIssue(true))) ? 0 : 1;
    std::int64_t schdReadyIn = -1;
    for (auto &kv : schd_.entries()) {
        const SchdEntry &e = kv.second;
        if (e.state != SchdEntry::State::Waiting) continue;
        const std::int64_t d = std::max<std::int64_t>(0, e.readyAt - c);
        if (schdReadyIn < 0 || d < schdReadyIn) schdReadyIn = d;
    }
    ctr_.endSchdReadyIn = schdReadyIn < 0 ? -1 : schdReadyIn;
}

void CoalesceBuffer::push(CocReqPtr req, Tick) {
    const Cycle ready = cycleOf(req->arrived) + cfg_.rxReqLat;
    if (cfg_.strictOrderEn && cfg_.writeBypass && req->kind == CocKind::Write && !bypass_.full() &&
        lock_.lookup(*req).hit == LockTable::Hit::Miss) {
        toBypass(req, ready);
        return;
    }
    if (cfg_.dozeDirectBypass && cfg_.dozeBypass && schd_.full() && !bypass_.full() && !lockWaiters_.empty()) {
        wakeLockWaiters(cycleOf(req->arrived));
    }
    if (!schd_.full()) {
        schd_.add(req, ready);
        peak(ctr_.schdBufPeak, schd_.size());
        wake(ready);
        return;
    }
    ASSERT(cfg_.schdBufFullPolicy == 0 && !bypass_.full(), "coalesce buffer: push() while canAccept() is false");
    ctr_.schdBufFull++;
    ctr_.bypassSchdFull++;
    toBypass(req, ready);
}

// Every waiting request whose lane is free enters the pipe (one per lane per
// cycle, oldest first).
void CoalesceBuffer::schedule(Cycle c) {
    Cycle next = std::numeric_limits<Cycle>::max();
    bool retry = false;
    for (auto &kv : schd_.entries()) {
        SchdEntry &e = kv.second;
        if (e.state != SchdEntry::State::Waiting) continue;
        if (e.readyAt > c) {
            next = std::min(next, e.readyAt);
            continue;
        }
        if (!lanes_.tryEnter(lanes_.laneOf(e.req->addr), c)) {
            retry = true;
            continue;
        }
        e.state = SchdEntry::State::InPipe;
        const std::uint64_t id = kv.first;
        const Cycle done = c + PipeLanes::kStages;
        k_.scheduleAt(tickOf(done), [this, id, done] { pipeDone(id, done); });
    }
    if (retry) wake(c + 1);
    if (next != std::numeric_limits<Cycle>::max()) wake(next);
}

void CoalesceBuffer::pipeDone(std::uint64_t id, Cycle c) {
    SchdEntry &e = schd_.at(id);
    const CocReqPtr r = e.req;
    const int lane = lanes_.laneOf(r->addr);
    const LockTable::Lookup lk = lock_.lookup(*r);
    switch (lk.hit) {
    case LockTable::Hit::Merge: {
        LockEntry *le = lock_.find(lk.id);
        le->down->members.push_back(r);
        le->down->noAlloc = le->down->noAlloc && r->noAlloc;
        schd_.erase(id);
        ctr_.coalesceSucc++;
        grant(r, le->down, c);
        if (!lockWaiters_.empty() && (!lock_.full(lane) || (cfg_.dozeBypass && !bypass_.full()))) wakeLockWaiters(c);
        break;
    }
    case LockTable::Hit::Conflict:
        ctr_.coalesceFail++;
        e.state = SchdEntry::State::Parked;
        lock_.find(lk.id)->waiters.push_back(id);
        if (!lockWaiters_.empty() && (!lock_.full(lane) || (cfg_.dozeBypass && !bypass_.full()))) wakeLockWaiters(c);
        break;
    case LockTable::Hit::Miss:
        if (!lock_.full(lane)) {
            DownReqPtr d = newDown(r, false);
            LockEntry &le = lock_.insert(d, lane);
            peak(ctr_.lockTablePeak, lock_.size());
            schd_.erase(id);
            ctr_.nonCoalesce++;
            grant(r, d, c);
            enqueueTx(le, c);
            break;
        }
        ctr_.lockTableFull++;
        if (cfg_.dozeBypass && !bypass_.full()) {
            schd_.erase(id);
            ctr_.bypassLockFull++;
            toBypass(r, c);
        } else {
            e.state = SchdEntry::State::Parked;
            lockWaiters_.push_back(id);
            ctr_.lockFullCancels++;
        }
        break;
    }
}

DownReqPtr CoalesceBuffer::newDown(const CocReqPtr &leader, bool bypass) {
    auto d = std::make_shared<DownReq>();
    d->id = ++nextDown_;
    d->kind = leader->kind;
    d->addr = leader->addr;
    d->size = leader->size;
    d->home = leader->home;
    d->bypass = bypass;
    d->noAlloc = leader->noAlloc;
    d->members.push_back(leader);
    return d;
}

void CoalesceBuffer::grant(const CocReqPtr &r, const DownReqPtr &d, Cycle c) {
    r->downId = d->id;
    host_.onGrant(*r, d, tickOf(c));
}

void CoalesceBuffer::toBypass(const CocReqPtr &r, Cycle c) {
    DownReqPtr d = newDown(r, true);
    bypass_.push({d, c});
    peak(ctr_.bypassFifoPeak, bypass_.size());
    grant(r, d, c);
    wake(c);
}

void CoalesceBuffer::enqueueTx(LockEntry &e, Cycle c) {
    if (txReq_.full()) {
        ctr_.txReqBufFull++;
        waitTx_.push_back(e.down->id);
        return;
    }
    txReq_.push({e.down, c});
    e.stage = LockEntry::Stage::InTx;
    peak(ctr_.txReqBufPeak, txReq_.size());
    wake(c);
}

// At most one downstream request per IO sub-channel (REQ / SNP) per cycle,
// round robin between the tx request buffer and the bypass FIFO; reads pass
// their per-channel limiter, everything waits for that channel's IO window.
void CoalesceBuffer::issue(Cycle c) {
    const int nCh = splitChannels() ? 2 : 1;
    for (int ch = 0; ch < nCh; ++ch) {
        auto isCh = [&](const TxSlot &s) { return !splitChannels() || channelOf(s.down->addr) == ch; };
        if (!txReq_.findFirstReady(c, isCh) && !bypass_.findFirstReady(c, isCh)) continue;
        if (lastIssue_[ch] == c) {
            wake(c + 1);
            continue;
        }
        if (!host_.canIssue(ch == 1)) {
            ctr_.ioStallCycles++;
            wake(c + 1);
            continue;
        }
        TxQueue *order[2] = {&txReq_, &bypass_};
        if (preferBypass_[ch]) std::swap(order[0], order[1]);
        Cycle limiterFree = std::numeric_limits<Cycle>::max();
        bool issued = false;
        for (TxQueue *q : order) {
            const TxSlot *head = q->findFirstReady(c, isCh);
            if (!head) continue;
            const DownReq &d = *head->down;
            if (isRead(d.kind) && !limiters_[ch].canSend(c)) {
                limiterFree = std::min(limiterFree, limiters_[ch].nextFree(c));
                continue;
            }
            TxSlot s;
            q->popFirstReady(c, isCh, s);
            if (isRead(d.kind)) limiters_[ch].onSend(d.size, c);
            lastIssue_[ch] = c;
            preferBypass_[ch] = (q == &txReq_);
            if (q == &txReq_) {
                lock_.find(s.down->id)->stage = LockEntry::Stage::Issued;
                while (!txReq_.full() && !waitTx_.empty()) {
                    LockEntry *le = lock_.find(waitTx_.front());
                    waitTx_.pop_front();
                    txReq_.push({le->down, c + 1});
                    le->stage = LockEntry::Stage::InTx;
                }
            } else {
                bypassOut_.insert(s.down->id);
                wakeLockWaiters(c);
            }
            host_.onIssue(s.down, tickOf(c));
            issued = true;
            break;
        }
        if (!issued) {
            if (limiterFree < std::numeric_limits<Cycle>::max()) {
                ctr_.rateLimitStallCycles += std::max<Cycle>(0, limiterFree - std::max(c, stallCountedTo_[ch]));
                stallCountedTo_[ch] = std::max(stallCountedTo_[ch], limiterFree);
                wake(limiterFree);
            }
        } else if (txReq_.findFirstReady(c, isCh) || bypass_.findFirstReady(c, isCh)) {
            wake(c + 1);
        }
    }
    const Cycle nextReady = std::min(txReq_.earliestReadyAt(), bypass_.earliestReadyAt());
    if (nextReady < std::numeric_limits<Cycle>::max() && nextReady > c) wake(nextReady);
}

void CoalesceBuffer::wakeLockWaiters(Cycle c) {
    if (lockWaiters_.empty()) return;
    if (!cfg_.dozeDirectBypass) {
        const int freeSlots =
            lock_.totalFreeSlots() + (cfg_.dozeBypass ? std::max(0, cfg_.bypassFifo - bypass_.size()) : 0);
        const std::size_t toWake =
            std::min<std::size_t>(lockWaiters_.size(), static_cast<std::size_t>(std::max(1, freeSlots)));
        for (std::size_t i = 0; i < toWake; ++i) {
            const std::uint64_t id = lockWaiters_.front();
            lockWaiters_.pop_front();
            schd_.wake(id, c + 1);
            ctr_.reschedules++;
        }
        wake(c + 1);
        return;
    }
    std::vector<int> laneFree(static_cast<std::size_t>(cfg_.pipeLanes), 0);
    for (int l = 0; l < cfg_.pipeLanes; ++l) laneFree[static_cast<std::size_t>(l)] = lock_.freeSlots(l);
    int bypassFree = cfg_.dozeBypass ? std::max(0, cfg_.bypassFifo - bypass_.size()) : 0;
    bool wokeAny = false;
    for (auto it = lockWaiters_.begin(); it != lockWaiters_.end();) {
        const std::uint64_t id = *it;
        const CocReqPtr r = schd_.at(id).req;
        const int lane = lanes_.laneOf(r->addr);
        if (laneFree[static_cast<std::size_t>(lane)] > 0) {
            laneFree[static_cast<std::size_t>(lane)]--;
            it = lockWaiters_.erase(it);
            schd_.wake(id, c + 1);
            ctr_.reschedules++;
            wokeAny = true;
        } else if (bypassFree > 0) {
            const LockTable::Lookup lk = lock_.lookup(*r);
            if (lk.hit == LockTable::Hit::Miss) {
                bypassFree--;
                it = lockWaiters_.erase(it);
                schd_.erase(id);
                ctr_.bypassLockFull++;
                toBypass(r, c + 1);
            } else {
                it = lockWaiters_.erase(it);
                schd_.wake(id, c + 1);
                ctr_.reschedules++;
                wokeAny = true;
            }
        } else {
            ++it;
        }
    }
    if (wokeAny) wake(c + 1);
}

void CoalesceBuffer::retire(std::uint64_t downId, Tick now) {
    if (bypassOut_.erase(downId)) return;
    const Cycle c = cycleOf(now);
    const std::vector<std::uint64_t> waiters = lock_.erase(downId);
    for (std::uint64_t id : waiters) {
        schd_.wake(id, c + 1);
        ctr_.reschedules++;
    }
    if (!waiters.empty()) wake(c + 1);
    wakeLockWaiters(c);
}

} // namespace

std::unique_ptr<ICoalesceBuffer> makeCoalesceBuffer(const CocConfig &cfg, fabric::SimKernel &k,
                                                    ICoalesceBuffer::Host &host, CocCounters &ctr,
                                                    std::shared_ptr<const Interleaver> intlv, int topDie) {
    return std::make_unique<CoalesceBuffer>(cfg, k, host, ctr, std::move(intlv), topDie);
}

} // namespace memsim
