#include "graphs/ring/LinkGateway.h"
#include "Utils.h"
#include "graphs/ring/Bridge.h"
#include "graphs/ring/DieEngine.h"
#include "graphs/ring/MultiRingFabric.h"
#include <algorithm>
#include <limits>

namespace ring {

using fabric::Channel;
using fabric::TxnPtr;

// ------------------------------------------------------------- IO port

bool GatewayIoPort::canSend(Channel ch, int sub) const {
    if (sub < 0 || sub >= info_.subChannels[fabric::idx(ch)]) return false;
    return stage_.empty(ch, sub);
}

bool GatewayIoPort::send(TxnPtr txn) {
    ASSERT(txn, "send(nullptr)");
    if (!canSend(txn->channel, txn->subChannel)) return false;
    ASSERT(txn->src == info_.id, "transaction src " << txn->src.str() << " sent through port " << info_.id.str());
    ASSERT(txn->dst.die != info_.id.die &&
               die_.fabric.topology().nextHop(info_.id.die, txn->dst.die) == peerDie_,
           "IO port " << info_.name << " only reaches dies via die " << peerDie_ << ", not " << txn->dst.str());
    if (txn->id == 0) txn->id = die_.fabric.newTxnId();
    const fabric::Tick now = die_.now();
    if (txn->created < 0) txn->created = now;
    die_.fabric.onAccepted(*txn);
    stage_.put(std::move(txn), now);
    return true;
}

double GatewayIoPort::costTo(const fabric::GlobalPortId &dst, Channel) const {
    if (dst.die == info_.id.die) return -1;
    try {
        if (die_.fabric.topology().nextHop(info_.id.die, dst.die) != peerDie_) return -1;
    } catch (const std::exception &) {
        return -1;
    }
    return die_.fabric.linkCostHint();
}

bool GatewayIoPort::tryDeliver(TxnPtr &t, fabric::Tick now) {
    if (sink_ && !sink_->canAccept(*t)) return false;
    t->delivered = now;
    TxnPtr out = std::move(t);
    txnsDelivered++;
    die_.fabric.onDelivered(*out);
    if (sink_) sink_->deliver(std::move(out), now);
    return true;
}

bool GatewayIoPort::idle() const {
    for (int c = 0; c < fabric::kChannelCount; c++)
        for (int sub = 0; sub < fabric::TxStage::kMaxSub; sub++)
            if (!stage_.empty(static_cast<Channel>(c), sub)) return false;
    return true;
}

// ------------------------------------------------------------- gateway

LinkGateway::LinkGateway(const fabric::DieLink &link, fabric::LinkPort &port, std::uint32_t flitBytes)
    : link_(link), port_(port), flitBytes_(flitBytes) {
    ASSERT(flitBytes_ > 0, "link flit size must be positive");
    port_.bind(this);
}

void LinkGateway::setIoPort(std::unique_ptr<GatewayIoPort> io) { io_ = std::move(io); }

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
    t.dfwLevel = std::max(t.dfwLevel, f.dfwLevel);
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
    if (io_ && dst == io_->info().id) return 0;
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
                if (io_ && t.dst == io_->info().id) {
                    const int flits = static_cast<int>(rq.front().flits);
                    if (!io_->tryDeliver(rq.front().txn, now)) break;
                    readyFlits_[c][sub] -= flits;
                    rq.pop_front();
                    txnsReceived++;
                    continue;
                }
                Bridge *best = members_.size() == 1 ? members_[0] : nullptr;
                double bestCost = std::numeric_limits<double>::infinity();
                if (!best) {
                    Bridge *fallback = nullptr;
                    double fallbackCost = std::numeric_limits<double>::infinity();
                    for (Bridge *b : members_) {
                        const double cst = b->costTo(t.dst, ch);
                        if (cst < 0) continue;
                        if (cst < bestCost) {
                            bestCost = cst;
                            best = b;
                        }
                        if (b->canAcceptForward(ch, sub) && cst < fallbackCost) {
                            fallbackCost = cst;
                            fallback = b;
                        }
                    }
                    if (best && !best->canAcceptForward(ch, sub) && fallback) best = fallback;
                }
                ASSERT(best, "gateway on link " << link_.name() << ": no bridge can reach " << t.dst.str());
                if (!best->canAcceptForward(ch, sub)) break;
                readyFlits_[c][sub] -= static_cast<int>(rq.front().flits);
                best->acceptForward(std::move(rq.front().txn));
                rq.pop_front();
                txnsReceived++;
            }

            if (io_ && io_->stage_.peek(ch, sub, now) && out_[c][sub].size() < kOutTxns) {
                TxnPtr t = io_->stage_.take(ch, sub);
                if (t->injected < 0) t->injected = now;
                t->dieCrossings++;
                out_[c][sub].push_back(std::move(t));
                io_->txnsSent++;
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
    if (!arrived_.empty() || (io_ && !io_->idle())) return false;
    for (int c = 0; c < fabric::kChannelCount; c++)
        for (int sub = 0; sub < kMaxSub; sub++)
            if (active_[c][sub].txn || !out_[c][sub].empty() || !ready_[c][sub].empty()) return false;
    return true;
}

} // namespace ring
