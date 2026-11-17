#include "graphs/ring/InterDieLink.h"
#include "Utils.h"
#include "graphs/ring/Bridge.h"
#include <algorithm>
#include <limits>

namespace ring {

InterDieLink::InterDieLink(std::string n, const LinkParams &p) : name(std::move(n)), params(p) {
    ASSERT(p.bytesPerCycle > 0 && p.beatBytes > 0 && p.depth > 0 && p.latency >= 0, "bad link parameters");
}

void InterDieLink::attach(fabric::SimKernel &k) {
    kernel_ = &k;
    domain_ = k.addDomain("link_clk", params.ghz);
    k.addClocked(domain_, this);
}

int InterDieLink::beatsFor(const fabric::Transaction &t) const {
    std::uint32_t bytes = t.channel == fabric::Channel::DAT ? std::max<std::uint32_t>(t.sizeBytes, 1)
                                                            : static_cast<std::uint32_t>(params.beatBytes);
    return std::max(1, static_cast<int>((bytes + params.beatBytes - 1) / params.beatBytes));
}

bool InterDieLink::canPush(int side, fabric::Channel ch) const {
    return occ_[side][fabric::idx(ch)] < params.depth;
}

void InterDieLink::push(int side, fabric::TxnPtr txn, fabric::Tick now) {
    const int slots = beatsFor(*txn);
    const std::uint32_t bytes = txn->channel == fabric::Channel::DAT ? std::max<std::uint32_t>(txn->sizeBytes, 1)
                                                                     : static_cast<std::uint32_t>(params.beatBytes);
    const int cycles = std::max(1, static_cast<int>((bytes + params.bytesPerCycle - 1) / params.bytesPerCycle));
    const fabric::Tick period = domain_.period;
    // Serialisation starts on the first link edge strictly after `now`.
    fabric::Tick edge = (now / period + 1) * period;
    fabric::Tick start = std::max(edge, wireFreeAt_[side]);
    wireFreeAt_[side] = start + cycles * period;
    Item it{start + (cycles + params.latency) * period, slots, std::move(txn)};
    const int ch = fabric::idx(it.txn->channel);
    occ_[side][ch] += slots;
    txns[side]++;
    beats[side] += slots;
    busyCycles[side] += cycles;
    q_[side][ch].push_back(std::move(it));
}

void InterDieLink::evaluate(fabric::Cycle) {
    const fabric::Tick now = kernel_->now();
    for (int side = 0; side < 2; side++) {
        const int far = side ^ 1;
        for (int ch = 0; ch < fabric::kChannelCount; ch++) {
            auto &q = q_[side][ch];
            while (!q.empty() && q.front().readyAt <= now) {
                fabric::Transaction &t = *q.front().txn;
                Bridge *best = nullptr;
                double bestCost = std::numeric_limits<double>::infinity();
                for (Bridge *b : ends_[far]) {
                    double c = b->costTo(t.dst, t.channel);
                    if (c >= 0 && c < bestCost) {
                        bestCost = c;
                        best = b;
                    }
                }
                ASSERT(best, "link " << name << ": no gateway can reach " << t.dst.str());
                if (!best->canAcceptForward(t.channel, t.subChannel)) break;
                occ_[side][ch] -= q.front().beats;
                best->acceptForward(std::move(q.front().txn));
                q.pop_front();
            }
        }
    }
}

bool InterDieLink::idle() const {
    for (auto &dir : q_)
        for (auto &q : dir)
            if (!q.empty()) return false;
    return true;
}

} // namespace ring
