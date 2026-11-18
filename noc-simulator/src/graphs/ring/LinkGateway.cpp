#include "graphs/ring/LinkGateway.h"
#include "Utils.h"
#include "graphs/ring/Bridge.h"
#include <algorithm>
#include <limits>

namespace ring {

using fabric::Channel;
using fabric::TxnPtr;

LinkGateway::LinkGateway(const fabric::DieLink &link, fabric::LinkPort &port, std::uint32_t flitBytes)
    : link_(link), port_(port), flitBytes_(flitBytes) {
    ASSERT(flitBytes_ > 0, "link flit size must be positive");
    port_.bind(this);
}

std::uint32_t LinkGateway::flitsFor(const fabric::Transaction &t) const {
    if (t.channel != Channel::DAT) return 1;
    return std::max<std::uint32_t>(1, (t.sizeBytes + flitBytes_ - 1) / flitBytes_);
}

bool LinkGateway::canTake(const fabric::Transaction &t) const {
    return out_[fabric::idx(t.channel)][t.subChannel].size() < kOutTxns;
}

void LinkGateway::take(TxnPtr t) {
    ASSERT(canTake(*t), "link gateway queue overflow");
    out_[fabric::idx(t->channel)][t->subChannel].push_back(std::move(t));
}

int LinkGateway::credits(Channel ch, int sub) const { return std::max(0, kInFlits - readyFlits_[fabric::idx(ch)][sub]); }

void LinkGateway::accept(fabric::LinkFlit f, fabric::Tick) {
    fabric::Transaction &t = *f.txn;
    t.cbusy = std::max(t.cbusy, f.cbusy);
    if (f.total > 1) {
        auto it = arrived_.find(&t);
        if (it == arrived_.end()) it = arrived_.emplace(&t, 0).first;
        if (++it->second < f.total) return;
        arrived_.erase(it);
    }
    const int c = fabric::idx(t.channel);
    readyFlits_[c][t.subChannel] += static_cast<int>(f.total);
    ready_[c][t.subChannel].push_back({std::move(f.txn), f.total});
}

double LinkGateway::costTo(const fabric::GlobalPortId &dst, Channel ch) const {
    double best = -1;
    for (const Bridge *b : members_) {
        const double c = b->costTo(dst, ch);
        if (c >= 0 && (best < 0 || c < best)) best = c;
    }
    return best;
}

void LinkGateway::commit(fabric::Tick now) {
    for (int c = 0; c < fabric::kChannelCount; c++) {
        const Channel ch = static_cast<Channel>(c);
        for (int sub = 0; sub < kMaxSub; sub++) {
            auto &rq = ready_[c][sub];
            while (!rq.empty()) {
                const fabric::Transaction &t = *rq.front().txn;
                Bridge *best = members_.size() == 1 ? members_[0] : nullptr;
                double bestCost = std::numeric_limits<double>::infinity();
                if (!best)
                    for (Bridge *b : members_) {
                        const double cst = b->costTo(t.dst, ch);
                        if (cst >= 0 && cst < bestCost) {
                            bestCost = cst;
                            best = b;
                        }
                    }
                ASSERT(best, "gateway on link " << link_.name() << ": no bridge can reach " << t.dst.str());
                if (!best->canAcceptForward(ch, sub)) break;
                readyFlits_[c][sub] -= static_cast<int>(rq.front().flits);
                best->acceptForward(std::move(rq.front().txn));
                rq.pop_front();
                txnsReceived++;
            }

            Active &a = active_[c][sub];
            if (!a.txn) {
                auto &oq = out_[c][sub];
                if (oq.empty()) continue;
                a.txn = std::move(oq.front());
                oq.pop_front();
                a.next = 0;
                a.total = flitsFor(*a.txn);
            }
            if (port_.credits(ch, sub) <= 0) continue;
            fabric::LinkFlit f;
            f.txn = a.txn;
            f.seq = a.next;
            f.total = a.total;
            if (ch == Channel::DAT)
                f.bytes = std::min(flitBytes_, std::max<std::uint32_t>(a.txn->sizeBytes, 1) - a.next * flitBytes_);
            port_.send(std::move(f), now);
            if (++a.next == a.total) {
                a.txn.reset();
                txnsSent++;
            }
        }
    }
}

bool LinkGateway::idle() const {
    if (!arrived_.empty()) return false;
    for (int c = 0; c < fabric::kChannelCount; c++)
        for (int sub = 0; sub < kMaxSub; sub++)
            if (active_[c][sub].txn || !out_[c][sub].empty() || !ready_[c][sub].empty()) return false;
    return true;
}

} // namespace ring
