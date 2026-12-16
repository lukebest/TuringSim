#include "fabric/Endpoint.h"
#include "Utils.h"
#include <iterator>

namespace fabric {

void TlmPortAdapter::submit(TxnPtr txn, Tick when) {
    ASSERT(txn->subChannel < TxStage::kMaxSub, "sub-channel out of range");
    // Keep each (channel, sub) queue ordered by release time (stable), so a
    // response due later never blocks one due earlier on the same channel.
    auto &q = perChannel_[idx(txn->channel)][txn->subChannel];
    auto pos = q.end();
    while (pos != q.begin() && std::prev(pos)->when > when) --pos;
    q.insert(pos, {when, std::move(txn)});
    pending_++;
}

void TlmPortAdapter::evaluate(Cycle) {
    const Tick now = kernel_.now();
    for (int ch = 0; ch < kChannelCount; ch++) {
        for (int sub = 0; sub < TxStage::kMaxSub; sub++) {
            auto &q = perChannel_[ch][sub];
            if (q.empty() || q.front().when > now)
                continue;
            if (!port_.canSend(static_cast<Channel>(ch), sub))
                continue;
            port_.send(std::move(q.front().txn));
            q.pop_front();
            pending_--;
            if (onSend_) onSend_(static_cast<Channel>(ch), sub, now);
        }
    }
}

void TlmEndpoint::bind(NocPort &port) {
    Endpoint::bind(port);
    ASSERT(kernel_, "attach() must be called before bind()");
    adapters_.push_back(std::make_unique<TlmPortAdapter>(*kernel_, port));
}

void TlmEndpoint::submit(TxnPtr txn, Tick when, std::size_t portIdx) {
    ASSERT(portIdx < adapters_.size(), "TlmEndpoint " << name() << " has no port " << portIdx);
    if (txn->created < 0)
        txn->created = when;
    adapters_[portIdx]->submit(std::move(txn), when);
}

std::size_t TlmEndpoint::pendingSends() const {
    std::size_t n = 0;
    for (const auto &a : adapters_)
        n += a->pending();
    return n;
}

} // namespace fabric
