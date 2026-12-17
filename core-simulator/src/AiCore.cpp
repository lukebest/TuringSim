#include "coresim/AiCore.h"
#include "Utils.h"
#include "endpoints/Protocol.h"
#include <stdexcept>

namespace coresim {

using fabric::Tick;
using fabric::TxnPtr;

AiCore::AiCore(std::string name, std::uint32_t coreId, CoreConfig cfg, const AddressMap &amap)
    : TlmEndpoint(std::move(name)), id_(coreId), cfg_(std::move(cfg)), period_(fabric::periodFromGHz(cfg_.ghz)),
      amap_(amap), biu_(cfg_, amap_, period_, ctr_), l1Free_(cfg_.l1Buffers), l0abFree_(cfg_.l0abBuffers),
      l0cFree_(cfg_.l0cBuffers) {}

void AiCore::start() {
    // A core owns exactly two CA ports; with only one bound the other would
    // get a sink and its responses would vanish.
    if (ports_.size() != 2)
        throw std::runtime_error(name() + ": an AI core needs exactly 2 NoC ports, got " + std::to_string(ports_.size()));
    if (ports_[0]->info().id.die != ports_[1]->info().id.die)
        throw std::runtime_error(name() + ": both ports of a core must be on the same die");
    // Bus channel 0 = lower port id (ring0), channel 1 = the other one.
    const std::size_t lo = ports_[0]->info().id.port < ports_[1]->info().id.port ? 0 : 1;
    const std::size_t hi = 1 - lo;
    biu_.bind({{{lo, &ports_[lo]->info()}, {hi, &ports_[hi]->info()}}},
              [this](TxnPtr t, std::size_t p) { submit(std::move(t), kernel_->now(), p); },
              [this](const MemOp &op, Tick now) { onMemDone(op, now); });
    if (biu_.dfwEnabled()) {
        auto hook = [this](const fabric::Transaction &t) {
            if (t.channel == fabric::Channel::DAT && t.opcode == endpoints::NCBWrData) {
                auto *info = static_cast<const endpoints::ReqInfo *>(t.payload.get());
                if (!info || info->kind == endpoints::ReqKind::Write) biu_.onWriteBeatAcceptedByPort();
            }
        };
        ports_[0]->setFlitInjectHook(hook);
        ports_[1]->setFlitInjectHook(hook);
        // Flow control decides per request, when the pipeline produces it, not on the
        // core clock: holding a request to the next edge stretched every transfer.
    }
}

bool AiCore::busy() const {
    return run_.has_value() || !mailbox_.empty() || biu_.busy() || pendingSends() > 0 || eventsPending_ > 0;
}

bool AiCore::canKickstart() const { return queuedOrRunning_ < cfg_.taskOstd; }

void AiCore::kickstart(const BlockDispatch &b) {
    ASSERT(kernel_, name() << ": kickstart before attach");
    ASSERT(b.task, name() << ": kickstart without a task");
    if (!canKickstart()) throw std::runtime_error(name() + ": kickstart beyond task_ostd_num");
    mailbox_.push_back(b);
    queuedOrRunning_++;
    eventsPending_++;
    if (cfg_.bootProbeCycles > 0 && cfg_.bootProbeAddr != 0) {
        eventsPending_++;
        kernel_->scheduleIn(cfg_.bootProbeCycles * period_, [this] {
            eventsPending_--;
            MemOp op;
            op.kind = MemOp::Kind::Read;
            op.addr = cfg_.bootProbeAddr;
            op.size = 64;
            op.partial = false;
            op.owner = UINT32_MAX;
            biu_.pushRead(op, kernel_->now());
            biu_.issueReads(kernel_->now());
        });
    }
    kernel_->scheduleIn(cfg_.kickLatency * period_ + staggerTicks_, [this] {
        eventsPending_--;
        readyBlocks_++;
        beginBlock();
    });
}

void AiCore::runFor(std::int64_t cycles, std::function<void()> done) {
    eventsPending_++;
    kernel_->scheduleAt(alignUp(kernel_->now()) + cycles * period_, [this, done = std::move(done)] {
        eventsPending_--;
        done();
        pump();
    });
}

void AiCore::beginBlock() {
    if (run_ || readyBlocks_ == 0) return;
    readyBlocks_--;
    BlockDispatch b = mailbox_.front();
    mailbox_.pop_front();
    run_.emplace();
    Running &r = *run_;
    r.dispatch = b;
    r.plan = planBlock(*b.task, b.blockId, cfg_);
    r.loadsLeft.assign(r.plan.ksteps.size(), -1);
    r.mte1Done.assign(r.plan.ksteps.size(), false);
    r.storesLeft.assign(r.plan.tiles.size(), 0);
    r.unadmitted.assign(r.plan.tiles.size(), 0);
    r.ended = r.plan.tiles.empty();
    BlockTrace t;
    t.dispatch = b;
    t.start = kernel_->now();
    t.ksteps.resize(r.plan.ksteps.size());
    t.tiles.resize(r.plan.tiles.size());
    trace_.push_back(std::move(t));
    ctr_.blocksStarted++;
    pump();
}

void AiCore::pump() {
    if (pumping_ || !run_) return;
    pumping_ = true;
    const bool deferIssue = biu_.mergeDeferEnabled();
    if (deferIssue) biu_.beginPumpDefer();
    while (run_ && step(*run_)) {
    }
    if (deferIssue) biu_.endPumpDefer(kernel_->now());
    pumping_ = false;
    if (run_ && !biu_.dfwEnabled() && cfg_.issueIntervalCycles > 0 && !issueWakeScheduled_) {
        const Tick now = kernel_->now();
        const bool wantRead = biu_.hasReadyRead(now);
        const bool wantWrite = !run_->storeQ.empty() && biu_.canAcceptWrite();
        if ((wantRead || wantWrite) && !biu_.canIssueReq(now)) {
            issueWakeScheduled_ = true;
            eventsPending_++;
            kernel_->scheduleAt(biu_.nextIssueTick(), [this] {
                issueWakeScheduled_ = false;
                eventsPending_--;
                pump();
            });
        }
    }
    if (run_ && biu_.dfwEnabled() && !dfwWakeScheduled_ && biu_.dfwWriteWake()) {
        dfwWakeScheduled_ = true;
        eventsPending_++;
        kernel_->scheduleIn(32 * period_, [this] {
            dfwWakeScheduled_ = false;
            eventsPending_--;
            pump();
        });
    }
    if (run_ && run_->ended) {
        if (cfg_.overheadCycles > 0 && !run_->overheadDone) {
            if (!run_->overheadStarted) {
                run_->overheadStarted = true;
                runFor(cfg_.overheadCycles, [this] {
                    if (run_) run_->overheadDone = true;
                });
            }
            return;
        }
        finishBlock();
    }
}

bool AiCore::step(Running &r) {
    const Tick now = kernel_->now();
    const BlockPlan &plan = r.plan;
    BlockTrace &tr = trace_.back();
    bool progress = false;

    // MTE2: GM -> L1, one k-step per free L1 slot.
    while (r.nextLoad < plan.ksteps.size() && l1Free_ > 0) {
        auto ops = plan.loads(r.nextLoad, cfg_);
        r.loadsLeft[r.nextLoad] = static_cast<int>(ops.size());
        for (const MemOp &op : ops) biu_.pushRead(op, now);
        l1Free_--;
        r.nextLoad++;
        progress = true;
    }
    // With flow control off a write leaves inside pushWrite, in the same step as the reads.
    // Serving the queues only here, before the stores are admitted, held those writes to the next
    // scheduling point while the reads went out, so the two are served again once the stores are in.
    if (biu_.dfwEnabled()) biu_.dfwService(now);
    else biu_.issueReads(now);

    // Write-only blocks (no loads/compute): seed output tiles directly into
    // MTE3 using the L0C double-buffer slots.
    while (plan.ksteps.empty() && r.nextDirectTile < plan.tiles.size() && l0cFree_ > 0) {
        l0cFree_--;
        r.mte3Q.push_back(r.nextDirectTile++);
        progress = true;
    }

    // MTE3 output into the store buffer; the L0C slot of a tile is free once
    // all of its stores are in.
    while (!r.storeQ.empty() && biu_.canAcceptWrite() && (biu_.dfwEnabled() || biu_.canIssueReq(now))) {
        MemOp op = r.storeQ.front();
        r.storeQ.pop_front();
        if (tr.tiles[op.owner].firstStore < 0) tr.tiles[op.owner].firstStore = now;
        biu_.pushWrite(op, now);
        if (--r.unadmitted[op.owner] == 0) {
            l0cFree_++;
            if (++r.tilesAdmitted == r.plan.tiles.size() && biu_.dfwEnabled())
                biu_.flushQueuedWrites(now);
        }
        progress = true;
    }
    // Writes admitted above leave now, ahead of nothing: the reads of this step already left
    // before these stores were queued. Only the issue runs here; the cycle state was caught up above.
    if (biu_.dfwEnabled()) biu_.dfwIssue(now);

    // Read-only k-step retirement: free L1 immediately when no compute/write follows.
    if (r.nextMte1 < r.nextLoad && r.loadsLeft[r.nextMte1] == 0) {
        const KStep &ks = plan.ksteps[r.nextMte1];
        if (plan.tiles[ks.tile].storeBytes == 0 && ks.mte1Cycles == 0 && ks.cubeCycles == 0) {
            r.nextMte1++;
            r.nextCube++;
            l1Free_++;
            ctr_.kSteps++;
            if (ks.lastK) {
                ctr_.tilesCompleted++;
                if (++r.tilesDone == plan.tiles.size()) r.ended = true;
            }
            return true;
        }
    }

    // MTE1: L1 -> L0A/L0B, in k-step order, once all loads returned.
    if (!mte1Busy_ && r.nextMte1 < r.nextLoad && r.loadsLeft[r.nextMte1] == 0 && l0abFree_ > 0) {
        const std::size_t k = r.nextMte1++;
        const std::int64_t c = plan.ksteps[k].mte1Cycles;
        mte1Busy_ = true;
        l0abFree_--;
        ctr_.mte1BusyCycles += c;
        runFor(c, [this, k] {
            mte1Busy_ = false;
            l1Free_++;
            run_->mte1Done[k] = true;
        });
        progress = true;
    }

    // Cube: in k-step order; the first k of a tile claims an L0C slot.
    if (!cubeBusy_ && r.nextCube < r.nextMte1 && r.mte1Done[r.nextCube]) {
        const KStep &s = plan.ksteps[r.nextCube];
        if (!s.firstK || l0cFree_ > 0) {
            if (s.firstK) l0cFree_--;
            const std::size_t k = r.nextCube++;
            cubeBusy_ = true;
            ctr_.cubeBusyCycles += s.cubeCycles;
            tr.ksteps[k].cubeStart = alignUp(now);
            runFor(s.cubeCycles, [this, k] {
                cubeBusy_ = false;
                l0abFree_++;
                ctr_.kSteps++;
                Running &rr = *run_;
                const KStep &ks = rr.plan.ksteps[k];
                const Tick t = kernel_->now();
                trace_.back().ksteps[k].cubeEnd = t;
                if (ks.lastK) {
                    trace_.back().tiles[ks.tile].lastCubeEnd = t;
                    (rr.plan.task->vecEpilogue ? rr.vecQ : rr.mte3Q).push_back(ks.tile);
                }
            });
            progress = true;
        }
    }

    // Vector epilogue on the finished tile.
    if (!vecBusy_ && !r.vecQ.empty()) {
        const std::size_t tile = r.vecQ.front();
        r.vecQ.pop_front();
        const std::int64_t c = plan.tiles[tile].vecCycles;
        vecBusy_ = true;
        ctr_.vecBusyCycles += c;
        runFor(c, [this, tile] {
            vecBusy_ = false;
            run_->mte3Q.push_back(tile);
        });
        progress = true;
    }

    // MTE3: L0C -> store buffer.
    if (!mte3Busy_ && !r.mte3Q.empty()) {
        const std::size_t tile = r.mte3Q.front();
        r.mte3Q.pop_front();
        const std::int64_t c = plan.tiles[tile].mte3Cycles;
        mte3Busy_ = true;
        ctr_.mte3BusyCycles += c;
        runFor(c, [this, tile] {
            mte3Busy_ = false;
            Running &rr = *run_;
            auto ops = rr.plan.stores(tile, cfg_);
            rr.storesLeft[tile] = static_cast<int>(ops.size());
            rr.unadmitted[tile] = static_cast<int>(ops.size());
            for (const MemOp &op : ops) rr.storeQ.push_back(op);
        });
        progress = true;
    }
    return progress;
}

void AiCore::onReceive(TxnPtr txn, Tick now) {
    biu_.onResponse(txn, now);
    pump();
}

void AiCore::onMemDone(const MemOp &op, Tick now) {
    if (op.owner == UINT32_MAX) return;
    ASSERT(run_, name() << ": memory completion without a running block");
    Running &r = *run_;
    BlockTrace &tr = trace_.back();
    if (op.kind == MemOp::Kind::Read) {
        if (--r.loadsLeft[op.owner] == 0) tr.ksteps[op.owner].loadsDone = now;
        return;
    }
    if (--r.storesLeft[op.owner] == 0) {
        tr.tiles[op.owner].lastWriteDone = now;
        ctr_.tilesCompleted++;
        if (++r.tilesDone == r.plan.tiles.size()) r.ended = true;
    }
}

void AiCore::finishBlock() {
    const Tick now = kernel_->now();
    BlockEnd e;
    e.taskId = run_->dispatch.taskId;
    e.blockId = run_->dispatch.blockId;
    e.coreId = id_;
    e.endTick = now;
    BlockTrace &tr = trace_.back();
    tr.end = now;
    ctr_.blocksCompleted++;
    ctr_.blockCycles.add(static_cast<double>(now - tr.start) / static_cast<double>(period_));
    run_.reset();
    queuedOrRunning_--;
    if (onEnd_) onEnd_(e);
    beginBlock();
}

std::unique_ptr<fabric::Endpoint> createCoreNode(const CoreParams &params, std::uint32_t coreId,
                                                 const AddressMap &addrMap, ICoreNode **out) {
    auto core = std::make_unique<AiCore>("core" + std::to_string(coreId), coreId, CoreConfig::from(params), addrMap);
    if (out) *out = core.get();
    return core;
}

} // namespace coresim
