#include "coresim/api/Dispatcher.h"
#include <stdexcept>

namespace coresim {

RoundRobinDispatcher::RoundRobinDispatcher(const TaskTable &table, std::vector<ICoreNode *> cores)
    : table_(table), cores_(std::move(cores)) {
    if (cores_.empty()) throw std::runtime_error("dispatcher: no cores");
    for (ICoreNode *c : cores_) {
        if (!byId_.emplace(c->coreId(), c).second)
            throw std::runtime_error("dispatcher: duplicate core id " + std::to_string(c->coreId()));
        c->setBlockEndHandler([this](const BlockEnd &e) { onEnd(e); });
    }
    for (const TaskDesc &d : table_.tasks)
        for (std::uint32_t b = 0; b < d.blockDim; b++) queue_.push_back({d.id, b, d.blockDim, &d});
    total_ = queue_.size();
}

void RoundRobinDispatcher::start() {
    // Breadth first: one block per core per round, so blocks spread evenly
    // even when task_ostd_num > 1.
    bool progress = true;
    while (progress && !queue_.empty()) {
        progress = false;
        for (ICoreNode *c : cores_) {
            if (queue_.empty() || !c->canKickstart()) continue;
            c->kickstart(queue_.front());
            queue_.pop_front();
            dispatched_++;
            progress = true;
        }
    }
}

void RoundRobinDispatcher::feed(ICoreNode *core) {
    while (!queue_.empty() && core->canKickstart()) {
        core->kickstart(queue_.front());
        queue_.pop_front();
        dispatched_++;
    }
}

void RoundRobinDispatcher::onEnd(const BlockEnd &e) {
    auto it = byId_.find(e.coreId);
    if (it == byId_.end()) throw std::runtime_error("dispatcher: block end from unknown core " + std::to_string(e.coreId));
    ends_.push_back(e);
    completed_++;
    feed(it->second);
}

} // namespace coresim
