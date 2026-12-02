#include "graphs/ring/DieEngine.h"
#include "Utils.h"
#include "graphs/ring/LinkGateway.h"
#include "graphs/ring/MultiRingFabric.h"
#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>

namespace ring {

using fabric::Channel;

DieEngine::DieEngine(MultiRingFabric &fab, const DieDef &d, const Mechanisms &m, FlitPool &p)
    : fabric(fab), def(d), mr(*d.mr), mech(m), pool(p) {
    buildNets();
    buildRbrgs();
    buildBridges();
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch) n->finalizeNis();
}

void DieEngine::buildNets() {
    nets_.resize(mr.ringCnt);
    for (int r = 0; r < mr.ringCnt; r++)
        for (int ch = 0; ch < fabric::kChannelCount; ch++)
            for (int sub = 0; sub < mr.subCnt[ch]; sub++) {
                nets_[r][ch].push_back(std::make_unique<RingNet>(mr, r, static_cast<Channel>(ch), sub, def.id,
                                                                 def.topDie, mech, pool));
                nets_[r][ch].back()->expandTargets = [this](Flit &f, int ringId, bool atInject) {
                    expandTargets(f, ringId, atInject);
                };
                nets_[r][ch].back()->dieIsTop = [this](int id) { return fabric.topology().die(id).topDie; };
            }
}

void DieEngine::buildRbrgs() {
    for (const ConnectPointDef &cp : mr.connectPoints) {
        auto cfgA = mr.portConfigs.at(cp.cfgA);
        auto cfgB = mr.portConfigs.at(cp.cfgB);
        for (int ch = 0; ch < fabric::kChannelCount; ch++) {
            std::vector<NetworkInterface *> datA, datB, rspA, rspB;
            for (int sub = 0; sub < mr.subCnt[ch]; sub++) {
                const Channel c = static_cast<Channel>(ch);
                NetworkInterface *a = net(cp.a.ring, ch, sub).addNi(cp.a.cs, cp.a.slot, (*cfgA)[c], DeviceKind::RBRG, 0, true);
                NetworkInterface *b = net(cp.b.ring, ch, sub).addNi(cp.b.cs, cp.b.slot, (*cfgB)[c], DeviceKind::RBRG, 0, true);
                a->peer = b;
                b->peer = a;
            }
        }
        // RSP NIs read the eject-cbusy of the DAT NIs at the same location.
        for (int sub = 0; sub < mr.subCnt[fabric::idx(Channel::RSP)]; sub++)
            for (const NiAddr &ad : {cp.a, cp.b}) {
                NetworkInterface *rsp = net(ad.ring, fabric::idx(Channel::RSP), sub).cs(ad.cs).ni[ad.slot];
                for (int ds = 0; ds < mr.subCnt[fabric::idx(Channel::DAT)]; ds++)
                    rsp->datPeers.push_back(net(ad.ring, fabric::idx(Channel::DAT), ds).cs(ad.cs).ni[ad.slot]);
            }
    }
}

void DieEngine::buildBridges() {
    const MultiDieTopology &topo = fabric.topology();
    for (const DeviceAttach &d : mr.devices) {
        fabric::PortInfo info;
        info.id = {def.id, d.portId};
        std::ostringstream nm;
        nm << "die" << def.id << '.' << d.kind << ".0x" << std::hex << d.portId;
        info.name = nm.str();
        info.deviceType = d.kind;
        auto rit = topo.roles.find(d.kind);
        info.role = rit == topo.roles.end() ? fabric::Role::Other : rit->second;
        info.flitBytes = static_cast<std::uint32_t>(def.flitBytes);
        for (int ch = 0; ch < fabric::kChannelCount; ch++) info.subChannels[ch] = mr.subCnt[ch];
        auto b = std::make_unique<Bridge>(*this, d, info);
        auto dp = topo.devicePorts.find(d.kind);
        if (dp != topo.devicePorts.end()) b->setDevicePort(dp->second, def.nocGHz);
        auto cfg = mr.portConfigs.at(d.cfgPath);
        b->nis.resize(d.legs.size());
        for (std::size_t leg = 0; leg < d.legs.size(); leg++) {
            for (int ch = 0; ch < fabric::kChannelCount; ch++) {
                const NiAddr &ad = d.legs[leg][ch];
                for (int sub = 0; sub < mr.subCnt[ch]; sub++) {
                    NetworkInterface *ni = net(ad.ring, ch, sub).addNi(ad.cs, ad.slot, (*cfg)[static_cast<Channel>(ch)],
                                                                       d.deviceKind, d.portId, false);
                    auto g = mr.groupOfPort.find(d.portId);
                    if (g != mr.groupOfPort.end()) {
                        ni->isGroupPort = true;
                        ni->groupId = g->second;
                    }
                    b->nis[leg][ch].push_back(ni);
                }
            }
            for (NetworkInterface *rsp : b->nis[leg][fabric::idx(Channel::RSP)])
                rsp->datPeers = b->nis[leg][fabric::idx(Channel::DAT)];
        }
        bridgeByPort_[d.portId] = b.get();
        bridges_.push_back(std::move(b));
    }
}

Bridge *DieEngine::bridge(std::uint32_t port) const {
    auto it = bridgeByPort_.find(port);
    return it == bridgeByPort_.end() ? nullptr : it->second;
}

fabric::Tick DieEngine::now() const { return fabric.kernel().now(); }

InFlight &DieEngine::inflight(const fabric::Transaction *t) { return fabric.inflight(t); }
void DieEngine::retire(const fabric::Transaction *t) { fabric.retire(t); }

std::uint32_t DieEngine::localTarget(std::uint32_t srcPort, const fabric::GlobalPortId &dst, int ch, int &,
                                  std::uint64_t addr) const {
    if (dst.die == def.id) {
        if (!mr.device(dst.port))
            throw std::runtime_error("die " + std::to_string(def.id) + " has no port " + dst.str());
        return dst.port;
    }
    const int next = fabric.topology().nextHop(def.id, dst.die);
    const auto &gws = fabric.gateways(def.id, next);
    if (gws.empty())
        throw std::runtime_error("die " + std::to_string(def.id) + " has no gateway towards die " + std::to_string(next));
    const Channel c = static_cast<Channel>(ch);
    auto cost = [&](const Bridge *g) {
        const Route &r = mr.route(c, srcPort, g->dev.portId);
        return r.reachable ? static_cast<int>(r.priDist[r.selectId]) : std::numeric_limits<int>::max();
    };
    // An IO port is only reachable through its own link: take the nearest
    // local gateway of that link if this die has one (preferring fewer ring
    // bridges first, then shorter ring distance).
    if (const LinkGateway *io = fabric.ioGateway(dst)) {
        const Bridge *best = nullptr;
        int bestHops = std::numeric_limits<int>::max();
        int bestCost = std::numeric_limits<int>::max();
        for (const Bridge *g : gws) {
            if (&g->gateway()->link() != &io->link()) continue;
            const Route &r = mr.route(c, srcPort, g->dev.portId);
            if (!r.reachable) continue;
            const int hops = static_cast<int>(r.paths[r.selectId].size());
            const int cst = static_cast<int>(r.priDist[r.selectId]);
            if (!best || hops < bestHops || (hops == bestHops && cst < bestCost)) {
                bestHops = hops;
                bestCost = cst;
                best = g;
            }
        }
        if (best) return best->dev.portId;
    }
    // Gateways are grouped by link; Interleave spreads destinations over the
    // links (the reference uses DAW address interleaving), Nearest takes the
    // closest gateway. Inside a link the nearest reachable port wins.
    auto linkOf = [](const Bridge *g) { return &g->gateway()->link(); };
    std::vector<const fabric::DieLink *> linkOrder;
    for (const Bridge *g : gws)
        if (std::find(linkOrder.begin(), linkOrder.end(), linkOf(g)) == linkOrder.end())
            linkOrder.push_back(linkOf(g));
    const Bridge *best = nullptr;
    int bestCost = std::numeric_limits<int>::max();
    // Top-die requests with a PA use the DAW partition butterfly (local 3DIO
    // and port bit). Responses (addr 0) and IO-port destinations stay on the
    // hash / pin path below.
    if (def.topDie && addr != 0 && !fabric.ioGateway(dst)) {
        const auto &sel = fabric.topLinkSelect();
        if (sel) {
            int link = -1, member = 0;
            if (sel(def.id, addr, link, member) && link >= 0 && link < static_cast<int>(linkOrder.size())) {
                const fabric::DieLink *l = linkOrder[static_cast<std::size_t>(link)];
                const Bridge *preferred = nullptr;
                const Bridge *nearest = nullptr;
                int nearestCost = std::numeric_limits<int>::max();
                int seen = 0;
                for (const Bridge *g : gws) {
                    if (linkOf(g) != l) continue;
                    const int cst = cost(g);
                    if (cst < nearestCost) {
                        nearestCost = cst;
                        nearest = g;
                    }
                    if (seen == member) preferred = g;
                    seen++;
                }
                if (preferred) {
                    const Route &r = mr.route(c, srcPort, preferred->dev.portId);
                    if (r.reachable) return preferred->dev.portId;
                }
                if (nearest) return nearest->dev.portId;
            }
        }
    }
    const bool isD2dSllc = !def.topDie && !fabric.topology().die(next).topDie;
    if (isD2dSllc) {
        // Bottom-to-bottom D2D SLLC:
        // 1. When targeting a port directly on `next` (e.g. proxy->remote HA or
        //    remote NCBWrData), prefer SLLC links whose peer on `next` sits on
        //    the destination's VRing (0 RBRGs on `next`, eliminating 2-RBRG
        //    VRing->HRing->VRing routes and their ring-bridge deadlock cycle).
        // 2. Otherwise (e.g. remote CompData heading for a top-die COC), pick
        //    among all minimum-hop SLLC ports on this die (4 same-VRing ports
        //    across both even & odd legs).
        std::vector<const Bridge *> cands;
        if (dst.die == next && c != Channel::RSP) {
            const auto &peerGws = fabric.gateways(next, def.id);
            int bestTotalTier = std::numeric_limits<int>::max();
            for (const Bridge *g : gws) {
                const Route &r = mr.route(c, srcPort, g->dev.portId);
                if (!r.reachable) continue;
                const int srcTier = static_cast<int>(r.paths[r.selectId].size()) / 2 - 1;
                const fabric::DieLink *l = linkOf(g);
                int peerTier = std::numeric_limits<int>::max();
                for (const Bridge *pg : peerGws) {
                    if (&pg->gateway()->link() != l) continue;
                    const double pc = pg->costTo(dst, c);
                    if (pc >= 0) peerTier = std::min(peerTier, static_cast<int>(pc / 500.0));
                }
                if (peerTier == std::numeric_limits<int>::max()) continue;
                const int totalTier = srcTier + peerTier;
                if (totalTier < bestTotalTier) {
                    bestTotalTier = totalTier;
                    cands.clear();
                    cands.push_back(g);
                } else if (totalTier == bestTotalTier) {
                    cands.push_back(g);
                }
            }
        }
        if (cands.empty()) {
            int bestHops = std::numeric_limits<int>::max();
            for (const Bridge *g : gws) {
                const Route &r = mr.route(c, srcPort, g->dev.portId);
                if (!r.reachable) continue;
                const int hops = static_cast<int>(r.paths[r.selectId].size());
                if (hops < bestHops) {
                    bestHops = hops;
                    cands.clear();
                    cands.push_back(g);
                } else if (hops == bestHops) {
                    cands.push_back(g);
                }
            }
        }
        if (!cands.empty()) {
            const std::uint32_t h = dst.port * 3u + static_cast<std::uint32_t>(dst.die) * 5u +
                                    srcPort * 7u + static_cast<std::uint32_t>(ch);
            best = cands[h % cands.size()];
            bestCost = cost(best);
        }
    } else if (fabric.gatewaySelect() == GatewaySelect::Interleave) {
        const std::size_t n = linkOrder.size();
        const std::size_t first = (dst.port + static_cast<std::uint32_t>(dst.die) * 7u) % n;
        // On a top die heading to its local bottom die, prefer a 3DIO link whose
        // bottom-die port sits on the destination's VRing (0 ring bridges), falling
        // back to uniform Interleave when no 0-hop link exists for this half.
        if (def.topDie && dst.die == next) {
            const auto &peerGws = fabric.gateways(next, def.id);
            for (std::size_t k = 0; k < n && !best; k++) {
                const fabric::DieLink *l = linkOrder[(first + k) % n];
                bool zeroHop = false;
                for (const Bridge *pg : peerGws) {
                    if (&pg->gateway()->link() != l) continue;
                    const double pc = pg->costTo(dst, c);
                    if (pc >= 0 && pc < 500.0) {
                        zeroHop = true;
                        break;
                    }
                }
                if (!zeroHop) continue;
                for (const Bridge *g : gws) {
                    if (linkOf(g) != l) continue;
                    int cst = cost(g);
                    if (cst < bestCost) {
                        bestCost = cst;
                        best = g;
                    }
                }
                if (bestCost == std::numeric_limits<int>::max()) best = nullptr;
            }
        }
        for (std::size_t k = 0; k < n && !best; k++) {
            const fabric::DieLink *l = linkOrder[(first + k) % n];
            for (const Bridge *g : gws) {
                if (linkOf(g) != l) continue;
                int cst = cost(g);
                if (cst < bestCost) {
                    bestCost = cst;
                    best = g;
                }
            }
            if (bestCost == std::numeric_limits<int>::max()) best = nullptr;
        }
    } else {
        for (const Bridge *g : gws) {
            int cst = cost(g);
            if (cst < bestCost) {
                bestCost = cst;
                best = g;
            }
        }
    }
    if (!best || bestCost == std::numeric_limits<int>::max())
        throw std::runtime_error("die " + std::to_string(def.id) + ": no reachable gateway from port " +
                                 std::to_string(srcPort) + " towards die " + std::to_string(next));
    return best->dev.portId;
}

bool DieEngine::hasPgPartner(std::uint32_t port) const {
    if (disabledD2dPorts_.empty()) return false;
    auto git = mr.groupOfPort.find(port);
    if (git == mr.groupOfPort.end()) return false;
    for (std::uint32_t member : mr.groups.at(git->second))
        if (member != port && disabledD2dPorts_.count(member)) return true;
    return false;
}

std::uint32_t DieEngine::detourD2dPort(std::uint32_t srcPort, std::uint32_t origD2dPort, int nextDie, int ch) const {
    const DeviceAttach *origDev = mr.device(origD2dPort);
    if (!origDev || origDev->legs.empty()) return origD2dPort;
    const int origRing = origDev->legs[0][ch].ring;
    if (origRing < 12 || origRing >= 28) return origD2dPort;
    const int adjRing = origRing ^ 2; // adjacent V-ring in same vring_group_map group
    const Channel c = static_cast<Channel>(ch);
    const Bridge *best = nullptr;
    std::uint32_t bestPri = std::numeric_limits<std::uint32_t>::max();
    for (const Bridge *g : fabric.gateways(def.id, nextDie)) {
        if (g->dev.deviceKind != DeviceKind::D2D || g->dev.legs.empty()) continue;
        if (g->dev.legs[0][ch].ring != adjRing) continue;
        const Route &r = mr.route(c, srcPort, g->dev.portId);
        if (!r.reachable || r.vringDetourIdx < 0) continue;
        const std::uint32_t pri = r.priDist[static_cast<std::size_t>(r.vringDetourIdx)];
        if (pri < bestPri) {
            bestPri = pri;
            best = g;
        }
    }
    return best ? best->dev.portId : origD2dPort;
}

std::uint32_t DieEngine::detour3dioPort(std::uint32_t srcPort, std::uint32_t orig3dioPort,
                                        const fabric::GlobalPortId &dst, int nextDie, int ch) const {
    const auto &mp = fabric.topology().detour.vringDetour3dioMap;
    auto it = mp.find(orig3dioPort);
    if (it == mp.end()) return orig3dioPort;
    const std::uint32_t cand = it->second;
    const Bridge *candGw = nullptr;
    for (const Bridge *g : fabric.gateways(def.id, nextDie))
        if (g->dev.portId == cand) {
            candGw = g;
            break;
        }
    if (!candGw || !candGw->gateway()) return orig3dioPort;
    // Never divert onto a 3DIO link whose peer cannot reach `dst` (e.g. a COC IO port pinned to one link).
    const Channel c = static_cast<Channel>(ch);
    const fabric::DieLink *candLink = &candGw->gateway()->link();
    bool peerReaches = false;
    for (const Bridge *pg : fabric.gateways(nextDie, def.id)) {
        if (&pg->gateway()->link() == candLink && pg->costTo(dst, c) >= 0) {
            peerReaches = true;
            break;
        }
    }
    if (!peerReaches) return orig3dioPort;
    const Route &r = mr.route(c, srcPort, cand);
    return (r.reachable && r.vringDetourIdx >= 0) ? cand : orig3dioPort;
}

void DieEngine::expandTargets(Flit &f, int ringId, bool atInject) const {
    if (!f.txn || f.txn->dst.die == def.id) return;
    // ESL does not strip power-gated D2Ds. MoonSim keeps the strip: a 12top
    // bottom die leaves some D2D_SLLC group members without an SLLC link, and
    // ejecting there fails Bridge::drain's gateway assert.
    if (ringId >= 0 && ringId < static_cast<int>(disabledD2dMask_.size()) && disabledD2dMask_[ringId] != 0 &&
        mr.distOfRingToPort(ringId, f.localPort) == 1) {
        const std::uint64_t dis = disabledD2dMask_[ringId];
        f.tgtCs &= ~dis;
        f.tgtAllCs &= ~dis;
        if (f.tgtCs == 0) {
            if (const Bridge *b = bridge(f.localPort)) {
                const int chIdx = fabric::idx(f.txn->channel);
                for (const auto &leg : b->dev.legs) {
                    const NiAddr &ad = leg[chIdx];
                    if (ad.ring == ringId) {
                        f.tgtCs |= 1ull << ad.cs;
                        f.tgtAllCs |= 1ull << ad.cs;
                        if (ad.slot == DOWN) f.tgtPort |= 1ull << ad.cs;
                        else f.tgtPort &= ~(1ull << ad.cs);
                    }
                }
            }
        }
    }
    // ESL aic3dioAllTgtEn: non-DAT, real target is an AIC, local transit is a
    // 3DIO, and this ring is that 3DIO's ring. Injection ORs into tgtCs then
    // replaces tgtAllCs; an RBRG ORs into tgtAllCs then copies it back.
    if (!mr.aic3dioAllTgtEn || f.txn->channel == Channel::DAT) return;
    if (mr.kindOf(f.localPort) != DeviceKind::IO3D) return;
    if (!fabric.topology().die(f.txn->dst.die).topDie) return;
    if ((f.txn->dst.port & 0xffffu) >= 0x40u) return;
    if (mr.distOfRingToPort(ringId, f.localPort) != 1) return;
    auto gp = gatewayPeerDie_.find(f.localPort);
    if (gp == gatewayPeerDie_.end()) return;
    auto it = gatewayMask_[ringId].find(gp->second);
    if (it == gatewayMask_[ringId].end()) return;
    f.tgtPort |= it->second.second;
    if (atInject) {
        f.tgtCs |= it->second.first;
        f.tgtAllCs = f.tgtCs;
    } else {
        f.tgtAllCs |= it->second.first;
        f.tgtCs = f.tgtAllCs;
    }
}

void DieEngine::setFlitTrace(fabric::FlitTrace *t) {
    flitTrace_ = t;
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch) n->flitTrace = t;
}

void DieEngine::evaluate(fabric::Cycle cycle) {
    cycles = cycle + 1;
    const fabric::Tick t = now();
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch) {
                n->currentTick = t;
                n->evaluate(cycle);
            }
}

void DieEngine::commit(fabric::Cycle cycle) {
    const fabric::Tick t = now();
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch) {
                n->currentTick = t;
                n->commitHighway(cycle);
            }
    for (auto &b : bridges_) b->drain(cycle);
    for (LinkGateway *g : gateways_) g->commit(t);
    for (auto &b : bridges_) b->inject(cycle);
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch) n->commitNis(cycle);
}

bool DieEngine::idle() const {
    for (auto &b : bridges_)
        if (!b->idle()) return false;
    for (const LinkGateway *g : gateways_)
        if (!g->idle()) return false;
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch)
                if (n->awake()) return false;
    return true;
}

std::int64_t DieEngine::staticSlots() const {
    std::int64_t n = 0;
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &net : ch) n += net->staticSlots;
    return n;
}

void DieEngine::collect(fabric::Stats &s, const std::string &pre) const {
    std::uint64_t inj = 0, ej = 0, ejFail = 0, itagI = 0, itagR = 0, itagC = 0, etagT = 0, etagG = 0, etagH = 0,
                  etagTo = 0, l1E = 0, l1C = 0, l2E = 0, l2C = 0, cb = 0, fcB = 0, fcEn = 0, leafS = 0, leafC = 0,
                  l2M = 0, uturnS = 0, uturnF = 0, grantBlk = 0, grantInj = 0;
    std::uint64_t busy = 0, vbusy = 0, slots = 0;
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch) {
                inj += n->injections;
                ej += n->ejections;
                ejFail += n->ejectFailures;
                leafS += n->leafSet;
                leafC += n->leafCleared;
                l2M += n->l2Marked;
                uturnS += n->uturnSwaps;
                uturnF += n->uturnFlits;
                grantBlk += n->grantBlocked;
                grantInj += n->grantInjected;
                for (int c = 0; c < n->csCount(); c++) {
                    const CrossStation &x = n->cs(c);
                    itagI += x.itagIssued;
                    itagR += x.itagReplaced;
                    itagC += x.itagCancelled;
                    busy += x.busy[0] + x.busy[1];
                    vbusy += x.validBusy[0] + x.validBusy[1];
                    slots += 2;
                }
                for (auto &ni : n->nis()) {
                    etagT += ni->reserve.tagsIssued;
                    etagG += ni->reserve.grants;
                    etagH += ni->reserve.hits;
                    etagTo += ni->reserve.timeouts;
                    l1E += ni->swap.l1Entries;
                    l1C += ni->swap.l1Cycles;
                    l2E += ni->swap.l2Entries;
                    l2C += ni->swap.l2Cycles;
                    cb += ni->cbusy.marks;
                    fcB += ni->fc.blocked;
                    if (ni->fc.enabled) fcEn++;
                }
            }
    s.set(pre + "Cycles", static_cast<double>(cycles));
    s.set(pre + "FlitInjections", static_cast<double>(inj));
    s.set(pre + "FlitEjections", static_cast<double>(ej));
    s.set(pre + "EjectFailures", static_cast<double>(ejFail));
    s.set(pre + "HighwayUtilization", cycles && slots ? static_cast<double>(busy) / (slots * cycles) : 0.0);
    s.set(pre + "HighwayValidUtilization", cycles && slots ? static_cast<double>(vbusy) / (slots * cycles) : 0.0);
    s.set(pre + "ItagIssued", static_cast<double>(itagI));
    s.set(pre + "ItagReplaced", static_cast<double>(itagR));
    s.set(pre + "ItagCancelled", static_cast<double>(itagC));
    s.set(pre + "EtagTags", static_cast<double>(etagT));
    s.set(pre + "EtagGrants", static_cast<double>(etagG));
    s.set(pre + "EtagHits", static_cast<double>(etagH));
    s.set(pre + "EtagTimeouts", static_cast<double>(etagTo));
    s.set(pre + "L1SwapEntries", static_cast<double>(l1E));
    s.set(pre + "L1SwapCycles", static_cast<double>(l1C));
    s.set(pre + "L2SwapEntries", static_cast<double>(l2E));
    s.set(pre + "L2SwapCycles", static_cast<double>(l2C));
    s.set(pre + "L2SwapMarkedFlits", static_cast<double>(l2M));
    s.set(pre + "CbusyMarks", static_cast<double>(cb));
    s.set(pre + "FlowCtrlBlocks", static_cast<double>(fcB));
    s.set(pre + "FlowCtrlEnabledNis", static_cast<double>(fcEn));
    std::uint64_t detourF = 0;
    for (const auto &b : bridges_) detourF += b->detourFlits;
    s.set(pre + "LeafTagsSet", static_cast<double>(leafS));
    s.set(pre + "LeafTagsCleared", static_cast<double>(leafC));
    s.set(pre + "UturnSwaps", static_cast<double>(uturnS));
    s.set(pre + "UturnFlits", static_cast<double>(uturnF));
    s.set(pre + "DetourFlits", static_cast<double>(detourF));
    s.set(pre + "GrantBlocked", static_cast<double>(grantBlk));
    s.set(pre + "GrantInjected", static_cast<double>(grantInj));
}

void DieEngine::resetStats() {
    cycles = 0;
    for (auto &b : bridges_) b->detourFlits = 0;
    for (auto &ring : nets_)
        for (auto &ch : ring)
            for (auto &n : ch) {
                n->injections = 0;
                n->ejections = 0;
                n->ejectFailures = 0;
                n->leafSet = 0;
                n->leafCleared = 0;
                n->l2Marked = 0;
                n->uturnSwaps = 0;
                n->uturnFlits = 0;
                for (int c = 0; c < n->csCount(); c++) {
                    CrossStation &x = n->cs(c);
                    x.itagIssued = 0;
                    x.itagReplaced = 0;
                    x.itagCancelled = 0;
                    x.busy[0] = x.busy[1] = 0;
                    x.validBusy[0] = x.validBusy[1] = 0;
                }
                for (auto &ni : n->nis()) {
                    ni->reserve.tagsIssued = 0;
                    ni->reserve.grants = 0;
                    ni->reserve.hits = 0;
                    ni->reserve.timeouts = 0;
                    ni->swap.l1Entries = 0;
                    ni->swap.l1Cycles = 0;
                    ni->swap.l2Entries = 0;
                    ni->swap.l2Cycles = 0;
                    ni->cbusy.marks = 0;
                    ni->fc.blocked = 0;
                }
            }
}

void DieEngine::writeLinkLoad(std::ostream &out, std::int64_t cyc) const {
    for (int r = 0; r < static_cast<int>(nets_.size()); r++)
        for (int ch = 0; ch < fabric::kChannelCount; ch++)
            for (auto &n : nets_[r][ch])
                for (int c = 0; c < n->csCount(); c++) {
                    const CrossStation &x = n->cs(c);
                    for (int d = 0; d < kDirs; d++)
                        out << def.id << ',' << r << ',' << fabric::channelName(static_cast<Channel>(ch)) << ','
                            << n->sub << ',' << c << ',' << dirName(d) << ',' << x.busy[d] << ',' << x.validBusy[d]
                            << ',' << (cyc ? static_cast<double>(x.validBusy[d]) / cyc : 0.0) << '\n';
                }
}

} // namespace ring
