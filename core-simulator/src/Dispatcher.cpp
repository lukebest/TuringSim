#include "coresim/api/Dispatcher.h"
#include <stdexcept>

namespace coresim {

RoundRobinDispatcher::RoundRobinDispatcher(const TaskTable &table, std::vector<ICoreNode *> cores,
                                           bool pauseAfterWarmup)
    : table_(table), cores_(std::move(cores)), pauseAfterWarmup_(pauseAfterWarmup) {
    if (cores_.empty()) throw std::runtime_error("dispatcher: no cores");
    for (ICoreNode *c : cores_) {
        if (!byId_.emplace(c->coreId(), c).second)
            throw std::runtime_error("dispatcher: duplicate core id " + std::to_string(c->coreId()));
        c->setBlockEndHandler([this](const BlockEnd &e) { onEnd(e); });
    }
    bool startNew = true;
    for (const TaskDesc &d : table_.tasks) {
        if (startNew || waves_.empty() || waves_.back().warmup != d.warmup) {
            waves_.push_back(Wave{{}, d.warmup, 0, 0});
        }
        Wave &w = waves_.back();
        for (std::uint32_t b = 0; b < d.blockDim; b++) w.blocks.push_back({d.id, b, d.blockDim, &d});
        w.total += d.blockDim;
        total_ += d.blockDim;
        if (d.warmup) warmupTotal_ += d.blockDim;
        startNew = d.barrier || d.warmup;
    }
}

void RoundRobinDispatcher::fillAll() {
    if (curWave_ >= waves_.size() || pausedAfterWarmup_) return;
    auto &q = waves_[curWave_].blocks;
    // Breadth first: one block per core per round, so blocks spread evenly
    // even when task_ostd_num > 1.
    bool progress = true;
    while (progress && !q.empty()) {
        progress = false;
        for (ICoreNode *c : cores_) {
            if (q.empty() || !c->canKickstart()) continue;
            c->kickstart(q.front());
            q.pop_front();
            dispatched_++;
            progress = true;
        }
    }
}

void RoundRobinDispatcher::start() { fillAll(); }

void RoundRobinDispatcher::startMeasured() {
    if (!pausedAfterWarmup_) return;
    pausedAfterWarmup_ = false;
    fillAll();
}

void RoundRobinDispatcher::feed(ICoreNode *core) {
    if (curWave_ >= waves_.size() || pausedAfterWarmup_) return;
    auto &q = waves_[curWave_].blocks;
    while (!q.empty() && core->canKickstart()) {
        core->kickstart(q.front());
        q.pop_front();
        dispatched_++;
    }
}

void RoundRobinDispatcher::onEnd(const BlockEnd &e) {
    auto it = byId_.find(e.coreId);
    if (it == byId_.end()) throw std::runtime_error("dispatcher: block end from unknown core " + std::to_string(e.coreId));
    ends_.push_back(e);
    completed_++;
    Wave &w = waves_[curWave_];
    w.completed++;
    if (w.warmup) warmupCompleted_++;
    if (w.completed == w.total) {
        const bool wasWarmup = w.warmup;
        curWave_++;
        if (curWave_ < waves_.size()) {
            if (pauseAfterWarmup_ && wasWarmup && !waves_[curWave_].warmup) {
                pausedAfterWarmup_ = true;
                return;
            }
            fillAll();
        }
        return;
    }
    feed(it->second);
}

} // namespace coresim
