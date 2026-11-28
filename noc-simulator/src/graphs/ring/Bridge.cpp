#include "graphs/ring/Bridge.h"
#include "Utils.h"
#include "endpoints/Protocol.h"
#include "graphs/ring/DieEngine.h"
#include "graphs/ring/LinkGateway.h"
#include "graphs/ring/MultiRingFabric.h"
#include "graphs/ring/NetworkInterface.h"
#include <cmath>
#include <limits>
#include <stdexcept>

namespace ring {

using fabric::Channel;
using fabric::TxnPtr;

namespace {
int excDevTypeFor(DeviceKind k) {
    switch (k) {
    case DeviceKind::D2D:   return fabric::exc_dev::SLLC_D2D;
    case DeviceKind::RBRG:  return fabric::exc_dev::RBRG;
    case DeviceKind::IO3D:  return fabric::exc_dev::T_3DIO;
    case DeviceKind::AIC:   return fabric::exc_dev::AIC;
    case DeviceKind::COC:   return fabric::exc_dev::COC;
    case DeviceKind::HA:    return fabric::exc_dev::HA;
    case DeviceKind::STARS: return fabric::exc_dev::STARS;
    default:                return -1;
    }
}
} // namespace

Bridge::Bridge(DieEngine &die, const DeviceAttach &d, fabric::PortInfo info)
    : dev(d), die_(die), info_(std::move(info)) {}

void Bridge::setDevicePort(const DevicePortDef &port, double nocGHz) {
    portMhz_ = std::llround(port.ghz * 1000.0);
    nocMhz_ = std::llround(nocGHz * 1000.0);
    if (portMhz_ > nocMhz_)
        throw std::runtime_error(info_.name + ": devport " + std::to_string(port.ghz) +
                                 " GHz is faster than the die NoC clock");
    txDatFlits_ = port.txDatFlitsPerCycle;
    rxDatFlits_ = port.rxDatFlitsPerCycle;
    compDataCost_ = port.compDataFlitCost;
}

// True on the die cycles that carry a device-port clock edge (portMhz_ of
// every nocMhz_ die cycles, evenly spread).
bool Bridge::portCycle(std::int64_t cycle) const {
    return portMhz_ == 0 || ((cycle + 1) * portMhz_) / nocMhz_ > (cycle * portMhz_) / nocMhz_;
}

bool Bridge::canSend(Channel ch, int sub) const {
    if (sub < 0 || sub >= die_.mr.subCnt[fabric::idx(ch)]) return false;
    return stage_.empty(ch, sub);
}

bool Bridge::send(TxnPtr txn) {
    ASSERT(txn, "send(nullptr)");
    if (!canSend(txn->channel, txn->subChannel)) return false;
    ASSERT(txn->src == info_.id, "transaction src " << txn->src.str() << " sent through port " << info_.id.str());
    if (txn->id == 0) txn->id = die_.fabric.newTxnId();
    const fabric::Tick now = die_.now();
    if (txn->created < 0) txn->created = now;
    die_.fabric.onAccepted(*txn);
    stage_.put(std::move(txn), now);
    return true;
}

double Bridge::costTo(const fabric::GlobalPortId &dst, Channel ch) const {
    int rr = 0;
    std::uint32_t tgt;
    try {
        tgt = die_.localTarget(dev.portId, dst, fabric::idx(ch), rr);
    } catch (const std::exception &) {
        return -1;
    }
    const Route &r = die_.mr.route(ch, dev.portId, tgt);
    if (!r.reachable) return -1;
    const int ringHops = static_cast<int>(r.paths[r.selectId].size()) / 2 - 1;
    double c = static_cast<double>(ringHops) * 1000.0 + r.priDist[r.selectId];
    if (dst.die != die_.def.id) c += die_.fabric.linkCostHint();
    return c;
}

bool Bridge::canAcceptForward(Channel ch, int sub) const {
    return fwdIn_[fabric::idx(ch)][sub].size() < kFwdDepth;
}

void Bridge::acceptForward(TxnPtr txn) {
    ASSERT(canAcceptForward(txn->channel, txn->subChannel), "forward queue overflow");
    fwdIn_[fabric::idx(txn->channel)][txn->subChannel].push_back(std::move(txn));
}

bool Bridge::startNext(int ch, int sub, std::int64_t) {
    const fabric::Tick now = die_.now();
    const TxnPtr *staged = stage_.peek(static_cast<Channel>(ch), sub, now);
    auto &fq = fwdIn_[ch][sub];
    bool useFwd;
    if (staged && !fq.empty()) useFwd = !lastWasFwd_[ch][sub];
    else if (staged) useFwd = false;
    else if (!fq.empty()) useFwd = true;
    else return false;
    lastWasFwd_[ch][sub] = useFwd;

    TxnPtr t;
    if (useFwd) {
        t = std::move(fq.front());
        fq.pop_front();
    } else {
        t = stage_.take(static_cast<Channel>(ch), sub);
    }
    Active &a = active_[ch][sub];
    a.useDetour = false;
    int rr = 0;
    a.localPort = die_.localTarget(dev.portId, t->dst, ch, rr, t->addr);
    const DetourConfig &dcfg = die_.fabric.topology().detour;
    if (die_.mech.detour && !die_.def.topDie && dcfg.enabled[ch]) {
        const bool crossing = t->dst.die != die_.def.id;
        if (crossing && die_.mr.kindOf(a.localPort) == DeviceKind::D2D && die_.hasPgPartner(a.localPort)) {
            int cat = -1;
            int pct = 0;
            if (dev.deviceKind == DeviceKind::HA) {
                const bool dstTop = die_.fabric.topology().die(t->dst.die).topDie;
                cat = dstTop ? 1 : 0;
                pct = dstTop ? dcfg.ha2topPct[ch] : dcfg.ha2haPct[ch];
            } else if (dev.deviceKind == DeviceKind::IO3D) {
                cat = 2;
                pct = dcfg.io3dPct[ch];
            }
            if (cat >= 0 && pct > 0) {
                const int nextDie = die_.fabric.topology().nextHop(die_.def.id, t->dst.die);
                const std::uint32_t dp = die_.detourD2dPort(dev.portId, a.localPort, nextDie, ch);
                if (dp != a.localPort) {
                    int &acc = detourAcc_[ch][sub][cat];
                    acc += pct;
                    if (acc >= 100) {
                        acc -= 100;
                        a.localPort = dp;
                        a.useDetour = true;
                        t->vringDetour = true;
                    }
                }
            }
        } else if (dev.deviceKind == DeviceKind::D2D && t->vringDetour) {
            if (crossing && die_.mr.kindOf(a.localPort) == DeviceKind::IO3D) {
                const int nextDie = die_.fabric.topology().nextHop(die_.def.id, t->dst.die);
                const std::uint32_t dp = die_.detour3dioPort(dev.portId, a.localPort, t->dst, nextDie, ch);
                if (dp != a.localPort) a.localPort = dp;
            }
            a.useDetour = true;
        }
    }
    a.route = &die_.mr.route(static_cast<Channel>(ch), dev.portId, a.localPort);
    if (a.useDetour && a.route->vringDetourIdx < 0) a.useDetour = false;
    if (!a.route->reachable)
        throw std::runtime_error("no ring route on die " + std::to_string(die_.def.id) + " from port " +
                                 std::to_string(dev.portId) + " to port " + std::to_string(a.localPort) +
                                 " for " + fabric::channelName(static_cast<Channel>(ch)));
    const int ncbwrFb = die_.fabric.topology().bottomNcbwrFlitBytes;
    const std::uint32_t fb =
        (!die_.def.topDie && t->opcode == endpoints::NCBWrData && ncbwrFb > 0)
            ? std::max<std::uint32_t>(static_cast<std::uint32_t>(die_.def.flitBytes),
                                       static_cast<std::uint32_t>(ncbwrFb))
            : static_cast<std::uint32_t>(die_.def.flitBytes);
    a.total = ch == fabric::idx(Channel::DAT) ? std::max<std::uint32_t>(1, (t->sizeBytes + fb - 1) / fb) : 1;
    a.next = 0;
    if (t->injected < 0) t->injected = now;
    InFlight &st = die_.inflight(t.get());
    st.txn = t;
    st.arrived = 0;
    st.total = a.total;
    a.txn = std::move(t);
    return true;
}

int Bridge::pickNi(Flit *f, int ch, int sub) {
    const int legs = static_cast<int>(nis.size());
    if (legs == 1) return 0;
    const Route &r = *f->route;
    if (die_.mech.detour && f->txn && f->txn->vringDetour && r.vringDetourIdx >= 0 &&
        f->routeSelect == r.vringDetourIdx) {
        const RouteNode &n = r.paths[static_cast<std::size_t>(r.vringDetourIdx)][0];
        for (int j = 0; j < legs; j++) {
            NetworkInterface *ni = nis[j][ch][sub];
            if (n.ring == ni->net.ring && n.cs == ni->cs && n.slot == ni->slot) return j;
        }
    }
    std::array<int, 2> shortLen{{std::numeric_limits<int>::max(), std::numeric_limits<int>::max()}};
    int pathCnt = 0, preferred = -1;
    const bool transit = f->txn && f->txn->dst.die != die_.def.id;
    for (int j = 0; j < legs; j++) {
        NetworkInterface *ni = nis[j][ch][sub];
        bool match = false;
        for (std::size_t i = 0; i < r.paths.size(); i++) {
            if (static_cast<int>(i) == r.vringDetourIdx) continue;
            const RouteNode &n = r.paths[i][0];
            const RouteNode &endNode = r.paths[i].back();
            if (transit && die_.isDisabledD2d(endNode.ring, endNode.cs)) continue;
            if (n.ring == ni->net.ring && n.cs == ni->cs && n.slot == ni->slot) {
                match = true;
                shortLen[j] = std::min(shortLen[j], r.priDist[i]);
                if (static_cast<int>(i) == f->routeSelect) preferred = j;
            }
        }
        if (match) pathCnt++;
    }
    ASSERT(pathCnt > 0 && preferred >= 0, "no bridge leg on the route");
    const PortParams &p0 = nis[0][ch][sub]->cfg;
    int pick = preferred;
    if (pathCnt == 1 || (!p0.dualRingRouteFlag && !p0.dualRingRRFlag)) {
        NetworkInterface *ni = nis[pick][ch][sub];
        NetworkInterface *other = nis[pick ^ 1][ch][sub];
        if (ni->cfg.adaptRouteFlag &&
            ni->creditNum() + ni->cfg.adaptBridgeThreshold * ni->cfg.splitBufferDepth < other->creditNum())
            pick ^= 1;
        return pick;
    }
    if (p0.dualRingRouteFlag) {
        NetworkInterface *pref = nis[preferred][ch][sub];
        NetworkInterface *oth = nis[preferred ^ 1][ch][sub];
        if (pref->creditNum() <= p0.dualRingLowCrd && oth->creditNum() >= nis[1][ch][sub]->cfg.dualRingHighCrd)
            pick = preferred ^ 1;
    }
    if (p0.dualRingRRFlag) {
        if (shortLen[0] == shortLen[1]) pick = niRR_[ch][sub];
        niRR_[ch][sub] = (pick + 1) % legs;
    }
    NetworkInterface *cur = nis[pick][ch][sub];
    int best = std::numeric_limits<int>::max();
    for (std::size_t i = 0; i < r.paths.size(); i++) {
        if (static_cast<int>(i) == r.vringDetourIdx) continue;
        const RouteNode &n = r.paths[i][0];
        const RouteNode &endNode = r.paths[i].back();
        if (transit && die_.isDisabledD2d(endNode.ring, endNode.cs)) continue;
        if (n.ring == cur->net.ring && n.cs == cur->cs && n.slot == cur->slot && r.priDist[i] < best) {
            f->routeSelect = static_cast<int>(i);
            best = r.priDist[i];
        }
    }
    return pick;
}

void Bridge::inject(std::int64_t cycle) {
    const bool paced = portMhz_ > 0;
    if (paced) {
        if (!portCycle(cycle)) return;
        txDatCredit_ = std::min(txDatCredit_ + txDatFlits_, txDatFlits_);
    }
    const int datCh = fabric::idx(Channel::DAT);
    for (int ch = 0; ch < fabric::kChannelCount; ch++) {
        const int subs = die_.mr.subCnt[ch];
        const int first = paced && ch == datCh ? txDatRr_ : 0;
        for (int k = 0; k < subs; k++) {
            const int sub = (first + k) % subs;
            if (paced && ch == datCh && txDatCredit_ <= 0) break;
            Active &a = active_[ch][sub];
            if (!a.txn && !startNext(ch, sub, cycle)) continue;
            Flit *f = die_.pool.alloc();
            f->txn = a.txn.get();
            f->seq = a.next;
            f->total = a.total;
            f->route = a.route;
            f->routeSelect = (a.useDetour && a.route->vringDetourIdx >= 0) ? a.route->vringDetourIdx : a.route->selectId;
            f->routerLevel = 0;
            f->localPort = a.localPort;
            f->dfwLevel = a.txn->dfwLevel;
            f->dfwSrc = a.txn->dfwSrc;
            const int leg = pickNi(f, ch, sub);
            NetworkInterface *ni = nis[leg][ch][sub];
            if (ni->creditNum() <= 0) {
                die_.pool.release(f);
                continue;
            }
            if (a.useDetour && a.route->vringDetourIdx >= 0) detourFlits++;
            if (fabric::FlitTrace *tr = die_.flitTrace()) {
                f->flitId = tr->nextFlitId();
                const fabric::Tick now = die_.now();
                tr->recordDevIn(now, die_.def.id, static_cast<int>(nis.size()), dev.portId, *a.txn, f->flitId);
            }
            ni->pushFlitToIn(f, cycle);
            if (paced && ch == datCh) {
                txDatCredit_--;
                txDatRr_ = (sub + 1) % subs;
            }
            if (flitInjectHook_) flitInjectHook_(*a.txn);
            if (++a.next == a.total) {
                a.txn.reset();
                txnsInjected++;
            }
        }
    }
}

void Bridge::drain(std::int64_t cycle) {
    const fabric::Tick now = die_.now();
    const bool paced = portMhz_ > 0;
    const bool tick = portCycle(cycle);
    if (paced && tick) {
        // Read returns refill the 2 read subchannels; other inbound DAT uses the
        // 1 write subchannel. Credits do not carry across a port cycle.
        rxReadCredit_ = std::min(rxReadCredit_ + rxDatFlits_, rxDatFlits_);
        rxWriteCredit_ = std::min(rxWriteCredit_ + txDatFlits_, txDatFlits_);
    }
    const int datCh = fabric::idx(Channel::DAT);
    // Keep ready_ / toLink_ queues and deviceCredits isolated per CHI channel
    // (REQ/RSP/SNP/DAT) so backpressure on REQ (e.g. full HA/COC lock table)
    // cannot head-of-line block DAT (NCBWrData) or RSP delivery.
    for (int ch = 0; ch < fabric::kChannelCount; ch++) {
        auto &rq = ready_[ch];
        auto &tq = toLink_[ch];
        const int credits = static_cast<int>(kOutCap) - static_cast<int>(std::max(rq.size(), tq.size()));
        const int subs = die_.mr.subCnt[ch];
        const int count = static_cast<int>(nis.size()) * subs;
        const int first = paced && ch == datCh ? rxDatRr_ : 0;
        for (int k = 0; k < count; k++) {
            const int i = (first + k) % count;
            NetworkInterface *ni = nis[static_cast<std::size_t>(i / subs)][ch][static_cast<std::size_t>(i % subs)];
            ni->deviceCredits = std::max(0, credits);
            if (rq.size() >= kOutCap || tq.size() >= kOutCap) continue;
            if (paced && !tick) continue;
            const bool readReturn =
                paced && ch == datCh && [&] {
                    const Flit *peek = ni->peekOut(cycle);
                    return peek && peek->txn && peek->txn->opcode == endpoints::CompData;
                }();
            if (paced && ch == datCh) {
                if (readReturn ? rxReadCredit_ < compDataCost_ : rxWriteCredit_ <= 0) continue;
            }
            Flit *f = ni->getFlitFromOut(cycle, die_.mech);
            if (!f) continue;
            fabric::Transaction *t = f->txn;
            ASSERT(t, "placeholder flit reached a device bridge");
            if (paced && ch == datCh) {
                if (t->opcode == endpoints::CompData) rxReadCredit_ -= compDataCost_;
                else rxWriteCredit_--;
                rxDatRr_ = (i + 1) % count;
            }
            if (fabric::FlitTrace *tr = die_.flitTrace()) {
                const int dt = excDevTypeFor(dev.deviceKind);
                if (dt >= 0) {
                    // SLLC D2D links carry 128 B DAT flits (2 link flits per 256 B CompData).
                    const bool emit =
                        !(dt == fabric::exc_dev::SLLC_D2D && t->channel == Channel::DAT && f->total >= 4 &&
                          (f->seq & 1u) != 0);
                    if (emit) {
                        std::uint32_t eb = 0;
                        if (dt == fabric::exc_dev::COC && t->channel == Channel::REQ)
                            eb = t->traceZeroSize ? 0u : t->reqSizeBytes;
                        else if (dt == fabric::exc_dev::HA && (t->channel == Channel::REQ || t->channel == Channel::SNP))
                            eb = t->traceZeroSize ? 0u : t->reqSizeBytes;
                        else if (dt == fabric::exc_dev::SLLC_D2D && t->channel == Channel::REQ)
                            eb = t->traceZeroSize ? 0u : t->reqSizeBytes;
                        tr->recordExc(now, dt, die_.def.id, dev.portId, *t, eb);
                        // HA REQ/SNP excites both the HHA front-end and L2/HBM back-end.
                        if (dt == fabric::exc_dev::HA && (t->channel == Channel::REQ || t->channel == Channel::SNP))
                            tr->recordExc(now, dt, die_.def.id, dev.portId, *t, 0u);
                    }
                }
            }
            t->cbusy = std::max(t->cbusy, f->cbusy);
            t->dfwLevel = std::max(t->dfwLevel, f->dfwLevel);
            if (f->dfwSrc != fabric::Transaction::kDfwSrcCocL15) t->dfwSrc = 0;
            die_.pool.release(f);
            InFlight &st = die_.inflight(t);
            if (++st.arrived < st.total) continue;
            TxnPtr done = st.txn;
            die_.retire(t);
            if (done->dst.die == die_.def.id || (sink_ && sink_->takesTransit())) rq.push_back(std::move(done));
            else tq.push_back(std::move(done));
        }
        while (!rq.empty()) {
            TxnPtr &t = rq.front();
            if (sink_ && !sink_->canAccept(*t)) break;
            t->delivered = now;
            TxnPtr out = std::move(t);
            rq.pop_front();
            txnsDelivered++;
            die_.fabric.onDelivered(*out);
            if (sink_) sink_->deliver(std::move(out), now);
        }
        bool subBlocked[kMaxSub] = {};
        for (auto it = tq.begin(); it != tq.end();) {
            TxnPtr &t = *it;
            ASSERT(gateway_, "transaction for die " << t->dst.die << " reached port " << info_.name
                                                   << " which is not a die gateway");
            const int sub = std::clamp(static_cast<int>(t->subChannel), 0, kMaxSub - 1);
            if (subBlocked[sub]) {
                ++it;
                continue;
            }
            if (!gateway_->canTake(*t)) {
                subBlocked[sub] = true;
                ++it;
                continue;
            }
            t->dieCrossings++;
            gateway_->take(std::move(t));
            it = tq.erase(it);
            txnsForwarded++;
        }
    }
}

bool Bridge::idle() const {
    for (int ch = 0; ch < fabric::kChannelCount; ch++) {
        if (!ready_[ch].empty() || !toLink_[ch].empty()) return false;
        for (int sub = 0; sub < kMaxSub; sub++)
            if (active_[ch][sub].txn || !fwdIn_[ch][sub].empty() ||
                !stage_.empty(static_cast<Channel>(ch), sub))
                return false;
    }
    return true;
}

} // namespace ring
