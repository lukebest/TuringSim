#include "graphs/ring/Bridge.h"
#include "Utils.h"
#include "endpoints/Protocol.h"
#include "graphs/ring/DieEngine.h"
#include "graphs/ring/LinkGateway.h"
#include "graphs/ring/MultiRingFabric.h"
#include "graphs/ring/esl_compat/prelude.h"
#include "graphs/ring/esl/TBridge.h"
#include "graphs/ring/esl/TMultiRing.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <variant>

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

chi_interface::EChannelType toEslCh(Channel ch) {
    return static_cast<chi_interface::EChannelType>(fabric::idx(ch));
}

std::uint32_t encodeGlobalPort(const fabric::GlobalPortId &p, std::uint32_t portIdBits, std::uint32_t portIdMask) {
    return (static_cast<std::uint32_t>(p.die) << portIdBits) | (p.port & portIdMask);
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

void Bridge::setEslBinding(chi_interface::CHIPort *devPort, totem_v2_chi_ring::TBridge *eslBridge) {
    devPort_ = devPort;
    eslBridge_ = eslBridge;
}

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
    double c = static_cast<double>(ringHops) * 1000.0 + static_cast<double>(r.priDist[r.selectId]);
    if (dst.die != die_.def.id) c += die_.fabric.linkCostHint();
    return c;
}

bool Bridge::hasToLink(int ch, int sub) const { return peekToLink(ch, sub) != nullptr; }

const fabric::Transaction *Bridge::peekToLink(int ch, int sub) const {
    for (const TxnPtr &t : toLink_[ch]) {
        if (std::clamp(static_cast<int>(t->subChannel), 0, kMaxSub - 1) == sub) return t.get();
    }
    return nullptr;
}

fabric::TxnPtr Bridge::popToLink(int ch, int sub) {
    auto &tq = toLink_[ch];
    for (auto it = tq.begin(); it != tq.end(); ++it) {
        if (std::clamp(static_cast<int>((*it)->subChannel), 0, kMaxSub - 1) != sub) continue;
        TxnPtr out = std::move(*it);
        tq.erase(it);
        out->dieCrossings++;
        txnsForwarded++;
        return out;
    }
    return nullptr;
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
    a.localPort = die_.localTarget(dev.portId, t->dst, ch, d2dRr_[ch][sub], t->addr);
    const DetourConfig &dcfg = die_.fabric.topology().detour;
    if (die_.mech.detour && !die_.def.topDie && dcfg.enabled[ch]) {
        const bool crossing = t->dst.die != die_.def.id;
        if (crossing && die_.mr.kindOf(a.localPort) == DeviceKind::D2D && die_.hasPgPartner(a.localPort)) {
            const int nextDie = die_.fabric.topology().nextHop(die_.def.id, t->dst.die);
            int cat = -1;
            int pct = 0;
            bool vgroupOk = true;
            if (dev.deviceKind == DeviceKind::HA) {
                const bool dstTop = die_.fabric.topology().die(t->dst.die).topDie;
                cat = dstTop ? 1 : 0;
                pct = dstTop ? dcfg.ha2topPct[ch] : dcfg.ha2haPct[ch];
                if (dstTop) vgroupOk = die_.sameVgroupForDetour(a.localPort, t->dst, nextDie, ch);
            } else if (dev.deviceKind == DeviceKind::IO3D) {
                cat = 2;
                pct = dcfg.io3dPct[ch];
                vgroupOk = die_.sameVgroupForDetour(a.localPort, t->dst, nextDie, ch);
            }
            if (cat >= 0 && pct > 0 && vgroupOk) {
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

void Bridge::commitBridgeOut() {
    if (eslBridge_) eslBridge_->get_chi_port(0)->commit();
}

void Bridge::commitDevOut() {
    if (devPort_) devPort_->commit();
}

void Bridge::inject(std::int64_t cycle) {
    const bool paced = portMhz_ > 0;
    if (paced) {
        if (!portCycle(cycle)) return;
        txDatCredit_ = std::min(txDatCredit_ + txDatFlits_, txDatFlits_);
    }
    const int datCh = fabric::idx(Channel::DAT);
    const auto &soc = die_.eslSocCfg();
    const auto &routerMap = die_.eslRing().m_routerMap;
    const std::uint32_t eslSrcKey = soc.catDiePortId(dev.portId);
    const std::uint32_t portBits = soc.m_portIdBits;
    const std::uint32_t portMask = soc.m_pDaw->m_portIdMask;

    for (int ch = 0; ch < fabric::kChannelCount; ch++) {
        const int subs = die_.mr.subCnt[ch];
        const int first = paced && ch == datCh ? txDatRr_ : 0;
        const auto eslCh = static_cast<chi_interface::EChannelType>(ch);
        for (int k = 0; k < subs; k++) {
            const int sub = (first + k) % subs;
            if (paced && ch == datCh && txDatCredit_ <= 0) break;
            Active &a = active_[ch][sub];
            if (!a.txn && !startNext(ch, sub, cycle)) continue;
            if (!devPort_->exist_credit(eslCh, static_cast<uint32_t>(sub))) continue;

            const std::uint32_t eslLocalDst = soc.catDiePortId(a.localPort);
            const auto &srcDict = routerMap.at(ch).at(eslSrcKey);
            auto itRoute = srcDict.find(eslLocalDst);
            if (itRoute == srcDict.end() || !itRoute->second.m_isCanArrived) {
                throw std::runtime_error("ESL router has no path on die " + std::to_string(die_.def.id) +
                                         " from port " + std::to_string(dev.portId) + " to port " +
                                         std::to_string(a.localPort));
            }
            const totem_v2_chi_ring::TRouter *eslRouter = &itRoute->second;

            if (a.useDetour && eslRouter->m_vringDetourIdx != UINT32_MAX) detourFlits++;
            std::uint64_t flitId = 0;
            if (fabric::FlitTrace *tr = die_.flitTrace()) {
                flitId = tr->nextFlitId();
                tr->recordDevIn(die_.now(), die_.def.id, static_cast<int>(dev.legs.size()), dev.portId, *a.txn, flitId);
            }

            auto fillFields = [&](chi_interface::CHIFlitFields &f) {
                f.flit_srcid = encodeGlobalPort(a.txn->src, portBits, portMask);
                f.flit_tgtid = encodeGlobalPort(a.txn->dst, portBits, portMask);
                f.flit_txnid = static_cast<uint32_t>(a.txn->id);
                f.flit_addr = a.txn->addr;
                f.flit_cbusy = a.txn->cbusy;
                f.m_isVringDetour = a.txn->vringDetour;
                f.flit_router.m_pRoute = eslRouter;
                f.flit_router.m_localDiePortId = eslLocalDst;
                f.flit_router.m_tgtPortId = f.flit_tgtid;
                f.flit_router.m_routerLevel = 0;
                f.flit_router.m_routeSelect =
                    (a.useDetour && eslRouter->m_vringDetourIdx != UINT32_MAX)
                        ? eslRouter->m_vringDetourIdx
                        : eslRouter->m_selectId;
                f.moonsim_txn = a.txn.get();
                f.moonsim_seq = a.next;
                f.moonsim_total = a.total;
                f.moonsim_flit_id = flitId;
                f.moonsim_dfw_level = a.txn->dfwLevel;
                f.moonsim_dfw_src = a.txn->dfwSrc;
                f.moonsim_lock_level = a.txn->lockLevel;
            };

            const uint32_t subU = static_cast<uint32_t>(sub);
            switch (eslCh) {
            case chi_interface::Req_CHANNEL: {
                chi_interface::CHIReqInfo msg;
                fillFields(msg);
                devPort_->send_flit(eslCh, msg, subU);
                break;
            }
            case chi_interface::Rsp_CHANNEL: {
                chi_interface::CHIRspInfo msg;
                fillFields(msg);
                devPort_->send_flit(eslCh, msg, subU);
                break;
            }
            case chi_interface::Snp_CHANNEL: {
                chi_interface::CHISnpInfo msg;
                fillFields(msg);
                devPort_->send_flit(eslCh, msg, subU);
                break;
            }
            case chi_interface::Dat_CHANNEL: {
                chi_interface::CHIDatInfo msg;
                fillFields(msg);
                devPort_->send_flit(eslCh, msg, subU);
                break;
            }
            default:
                ASSERT(false, "invalid channel");
            }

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
        rxReadCredit_ = std::min(rxReadCredit_ + rxDatFlits_, rxDatFlits_);
        rxWriteCredit_ = std::min(rxWriteCredit_ + txDatFlits_, txDatFlits_);
    }
    const int datCh = fabric::idx(Channel::DAT);
    for (int ch = 0; ch < fabric::kChannelCount; ch++) {
        auto &rq = ready_[ch];
        auto &tq = toLink_[ch];
        const int subs = die_.mr.subCnt[ch];
        const auto eslCh = static_cast<chi_interface::EChannelType>(ch);
        const int first = paced && ch == datCh ? rxDatRr_ : 0;

        for (int k = 0; k < subs; k++) {
            const int sub = (first + k) % subs;
            const uint32_t subU = static_cast<uint32_t>(sub);
            if (rq.size() >= kOutCap || tq.size() >= kOutCap) continue;
            if (paced && !tick) continue;
            if (!devPort_->check_flit(eslCh, subU)) continue;

            if (paced && ch == datCh) {
                const auto *peek = devPort_->peek_flit(eslCh, subU);
                const auto &dat = std::get<chi_interface::CHIDatInfo>(*peek);
                const auto *pt = static_cast<const fabric::Transaction *>(dat.moonsim_txn);
                const bool readReturn = pt && pt->opcode == endpoints::CompData;
                if (readReturn ? rxReadCredit_ < compDataCost_ : rxWriteCredit_ <= 0) continue;
            }

            chi_interface::CHIFlitFields fields;
            switch (eslCh) {
            case chi_interface::Req_CHANNEL: {
                chi_interface::CHIReqInfo msg;
                if (!devPort_->get_flit(eslCh, &msg, subU)) continue;
                fields = msg;
                break;
            }
            case chi_interface::Rsp_CHANNEL: {
                chi_interface::CHIRspInfo msg;
                if (!devPort_->get_flit(eslCh, &msg, subU)) continue;
                fields = msg;
                break;
            }
            case chi_interface::Snp_CHANNEL: {
                chi_interface::CHISnpInfo msg;
                if (!devPort_->get_flit(eslCh, &msg, subU)) continue;
                fields = msg;
                break;
            }
            case chi_interface::Dat_CHANNEL: {
                chi_interface::CHIDatInfo msg;
                if (!devPort_->get_flit(eslCh, &msg, subU)) continue;
                fields = msg;
                break;
            }
            default:
                continue;
            }
            pendingRxCredits_[ch][sub]++;

            auto *t = static_cast<fabric::Transaction *>(fields.moonsim_txn);
            ASSERT(t, "placeholder flit reached a device bridge");
            if (paced && ch == datCh) {
                if (t->opcode == endpoints::CompData) rxReadCredit_ -= compDataCost_;
                else rxWriteCredit_--;
                rxDatRr_ = (sub + 1) % subs;
            }
            if (fabric::FlitTrace *tr = die_.flitTrace()) {
                const int dt = excDevTypeFor(dev.deviceKind);
                if (dt >= 0) {
                    const bool emit =
                        !(dt == fabric::exc_dev::SLLC_D2D && t->channel == Channel::DAT && fields.moonsim_total >= 4 &&
                          (fields.moonsim_seq & 1u) != 0);
                    if (emit) {
                        std::uint32_t eb = 0;
                        if (dt == fabric::exc_dev::COC && t->channel == Channel::REQ)
                            eb = t->traceZeroSize ? 0u : t->reqSizeBytes;
                        else if (dt == fabric::exc_dev::HA &&
                                 (t->channel == Channel::REQ || t->channel == Channel::SNP))
                            eb = t->traceZeroSize ? 0u : t->reqSizeBytes;
                        else if (dt == fabric::exc_dev::SLLC_D2D && t->channel == Channel::REQ)
                            eb = t->traceZeroSize ? 0u : t->reqSizeBytes;
                        tr->recordExc(now, dt, die_.def.id, dev.portId, *t, eb);
                        if (dt == fabric::exc_dev::HA && (t->channel == Channel::REQ || t->channel == Channel::SNP))
                            tr->recordExc(now, dt, die_.def.id, dev.portId, *t, 0u);
                    }
                }
            }
            t->cbusy = std::max<std::uint8_t>(t->cbusy, static_cast<std::uint8_t>(fields.flit_cbusy));
            t->dfwLevel = std::max(t->dfwLevel, fields.moonsim_dfw_level);
            if (fields.moonsim_dfw_src != fabric::Transaction::kDfwSrcCocL15) t->dfwSrc = 0;
            t->lockLevel = std::max(t->lockLevel, fields.moonsim_lock_level);

            InFlight &st = die_.inflight(t);
            if (++st.arrived < st.total) continue;
            TxnPtr done = st.txn;
            die_.retire(t);
            if (done->dst.die == die_.def.id || (sink_ && sink_->takesTransit())) rq.push_back(std::move(done));
            else tq.push_back(std::move(done));
        }

        for (int sub = 0; sub < subs; sub++) {
            if (pendingRxCredits_[ch][sub] > 0 && rq.size() < kOutCap && tq.size() < kOutCap) {
                devPort_->send_credit(eslCh, static_cast<uint32_t>(sub));
                pendingRxCredits_[ch][sub]--;
            }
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

        if (xbarGateways_.empty()) {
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
