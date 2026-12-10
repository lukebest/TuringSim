#include "coresim/StimCore.h"

#include <algorithm>
#include <stdexcept>

namespace coresim {

StimCore::StimCore(std::string name, std::uint32_t coreId, CoreConfig cfg, const AddressMap &amap,
                   std::vector<Row> rows)
    : fabric::TlmEndpoint(std::move(name)),
      cfg_(std::move(cfg)),
      amap_(amap),
      biu_(cfg_, amap_, fabric::periodFromGHz(cfg_.ghz), ctr_),
      period_(fabric::periodFromGHz(cfg_.ghz)),
      rows_(std::move(rows)),
      id_(coreId) {
    std::stable_sort(rows_.begin(), rows_.end(), [](const Row &a, const Row &b) { return a.tick < b.tick; });
}

void StimCore::start() {
    if (ports_.size() != 2)
        throw std::runtime_error(name() + ": a stimulus core needs exactly 2 NoC ports, got " +
                                 std::to_string(ports_.size()));
    if (ports_[0]->info().id.die != ports_[1]->info().id.die)
        throw std::runtime_error(name() + ": both ports of a core must be on the same die");
    // Same bus-channel rule as AiCore::start(): channel 0 is the lower port id.
    const std::size_t lo = ports_[0]->info().id.port < ports_[1]->info().id.port ? 0 : 1;
    const std::size_t hi = 1 - lo;
    biu_.bind({{{lo, &ports_[lo]->info()}, {hi, &ports_[hi]->info()}}},
              [this](fabric::TxnPtr t, std::size_t p) { submit(std::move(t), kernel_->now(), p); },
              [](const MemOp &, fabric::Tick) {});
    if (next_ < rows_.size()) {
        kernel_->scheduleAt(std::max(rows_[next_].tick, kernel_->now()),
                            [this] { pump(kernel_->now()); });
        scheduled_ = true;
    }
}

void StimCore::pump(fabric::Tick now) {
    while (next_ < rows_.size() && rows_[next_].tick <= now) {
        const MemOp &op = rows_[next_].op;
        if (op.kind == MemOp::Kind::Read) {
            biu_.pushRead(op);
        } else {
            // pushWrite asserts when the store buffer is full; hold the row instead and
            // come back next cycle.
            if (!biu_.canAcceptWrite()) break;
            biu_.pushWrite(op, now);
        }
        ++next_;
        ++pushed_;
    }
    biu_.issueReads(now);

    const bool workLeft = next_ < rows_.size() || biu_.busy() || pendingSends() > 0;
    if (!workLeft) {
        scheduled_ = false;
        return;
    }
    // Re-check on the core clock; a row that is already due comes back at once.
    fabric::Tick when = now + period_;
    if (next_ < rows_.size()) when = std::min(when, std::max(rows_[next_].tick, now + 1));
    kernel_->scheduleAt(std::max(when, now + 1), [this] { pump(kernel_->now()); });
    scheduled_ = true;
}

bool StimCore::busy() const {
    return scheduled_ || next_ < rows_.size() || biu_.busy() || pendingSends() > 0;
}

void StimCore::onReceive(fabric::TxnPtr txn, fabric::Tick now) {
    if (!txn) return;
    responses_.push_back(Resp{now, static_cast<int>(txn->channel), txn->sizeBytes});
    biu_.onResponse(txn, now);
}

void StimCore::kickstart(const BlockDispatch &) {
    throw std::runtime_error(name() + ": a stimulus core cannot be dispatched a workload block");
}

} // namespace coresim
