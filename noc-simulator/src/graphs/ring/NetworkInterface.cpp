#include "graphs/ring/NetworkInterface.h"
#include "Utils.h"
#include "graphs/ring/RingNet.h"
#include <algorithm>

namespace ring {

NetworkInterface::NetworkInterface(RingNet &n, int csId, Slot s, const PortParams &c, DeviceKind k,
                                   std::uint32_t port, bool rbrg)
    : net(n), cs(csId), slot(s), cfg(c), kind(k), portId(port), isRbrg(rbrg) {
    if (cfg.directConnect)
        throw std::runtime_error("directConnect is not supported by this ring engine");
    if (cfg.broadcastSplitEn && cfg.doubleSplitEn && !cfg.shareBufferEn)
        throw std::runtime_error("broadcastSplitEn (multicast) is not supported by this ring engine");
    if (cfg.shareBufferEn) {
        shareBuf.assign(cfg.shareBufferDepth, nullptr);
        for (int i = 0; i < cfg.shareBufferDepth; i++) shareFree.push_back(i);
        shareCrd = cfg.shareBufferDepth;
        if (cfg.singleSplitEn)
            throw std::runtime_error("shareBufferEn together with singleSplitEn never feeds the input head "
                                     "(reference pushFlitToHead); fix the port configuration");
    }
    splitCrd = {{cfg.splitBufferDepth, cfg.splitBufferDepth}};
    reserve.maxSlots = net.rp.etagMaxReserveSlots;
    reserve.halfRing = net.rp.topology == Topology::HalfRing;
    swap.init(cfg);
    fc.configure(net.rp, cs, slot, net.mech.niFlowCtrl);
}

// ------------------------------------------------------------------ input

int NetworkInterface::credit(int dir) const {
    if (cfg.shareBufferEn) return shareCrd;
    if (cfg.singleSplitEn) return splitCrd[CC];
    if (cfg.doubleSplitEn) return splitCrd[dir];
    return head[dir].empty() ? 1 : 0;
}

int NetworkInterface::creditNum() const {
    if (cfg.shareBufferEn) return shareCrd;
    if (cfg.singleSplitEn) return splitCrd[CC];
    if (cfg.doubleSplitEn) {
        if (kind == DeviceKind::D2D || kind == DeviceKind::D2U) return std::max(splitCrd[0], splitCrd[1]);
        return std::min(splitCrd[0], splitCrd[1]);
    }
    return std::min(credit(CC), credit(CW));
}

void NetworkInterface::pushToInBuffer(Flit *f, int dir, std::int64_t now) {
    f->checkedTime = now;
    f->readyTime = now + cfg.inLatency;
    if (grantCounts(f)) grantPending[f->txn->dst.die]++;
    if (cfg.shareBufferEn) {
        ASSERT(!shareFree.empty() && shareCrd > 0, "NI share buffer overflow");
        int idx = shareFree.front();
        shareFree.pop_front();
        shareBuf[idx] = f;
        shareUsed[dir].push_back(idx);
        shareCrd--;
        inOccu[dir]++;
    } else if (cfg.singleSplitEn) {
        ASSERT(splitCrd[CC] > 0, "NI split buffer overflow");
        split[CC].push_back(f);
        splitCrd[CC]--;
        inOccu[CC]++;
    } else if (cfg.doubleSplitEn) {
        ASSERT(splitCrd[dir] > 0, "NI split buffer overflow");
        split[dir].push_back(f);
        splitCrd[dir]--;
        inOccu[dir]++;
    } else {
        ASSERT(head[dir].empty(), "NI input head overflow");
        head[dir].push_back(f);
        inOccu[dir]++;
    }
    net.wake();
}

void NetworkInterface::inputBufferFlow(std::int64_t now) {
    auto popShare = [&](int dir) {
        int idx = shareUsed[dir].front();
        shareUsed[dir].pop_front();
        Flit *f = shareBuf[idx];
        shareBuf[idx] = nullptr;
        shareFree.push_back(idx);
        shareCrdRdy.push_back(now + cfg.crdReadyTime);
        return f;
    };
    auto popSplit = [&](int dir) {
        Flit *f = split[dir].front();
        split[dir].pop_front();
        if (!cfg.shareBufferEn) splitCrdRdy[dir].push_back(now + cfg.crdReadyTime);
        return f;
    };
    if (cfg.shareBufferEn && cfg.doubleSplitEn) {
        for (int d = 0; d < kDirs; d++)
            if (static_cast<int>(split[d].size()) < cfg.splitBufferDepth && !shareUsed[d].empty())
                split[d].push_back(popShare(d));
    }
    if (cfg.singleSplitEn) {
        if (head[CC].empty() && !split[CC].empty() && split[CC].front()->readyTime <= now) {
            Flit *f = popSplit(CC);
            f->checkedTime = now;
            head[CC].push_back(f);
        }
    } else if (cfg.doubleSplitEn) {
        for (int d = 0; d < kDirs; d++)
            if (head[d].empty() && !split[d].empty() && split[d].front()->readyTime <= now) {
                Flit *f = popSplit(d);
                f->checkedTime = now;
                head[d].push_back(f);
            }
    } else if (cfg.shareBufferEn) {
        for (int d = 0; d < kDirs; d++)
            if (head[d].empty() && !shareUsed[d].empty() && shareBuf[shareUsed[d].front()]->readyTime <= now) {
                Flit *f = popShare(d);
                f->checkedTime = now;
                head[d].push_back(f);
            }
    }
}

void NetworkInterface::updateInputCredit(std::int64_t now) {
    auto drain = [&](std::deque<std::int64_t> &q, int &crd) {
        while (!q.empty() && q.front() <= now) {
            q.pop_front();
            crd++;
        }
    };
    if (cfg.shareBufferEn) drain(shareCrdRdy, shareCrd);
    else if (cfg.singleSplitEn) drain(splitCrdRdy[CC], splitCrd[CC]);
    else if (cfg.doubleSplitEn) {
        drain(splitCrdRdy[CC], splitCrd[CC]);
        drain(splitCrdRdy[CW], splitCrd[CW]);
    }
}

void NetworkInterface::candidateArb(int &hwDir, int &bufDir, std::int64_t now) {
    hwDir = bufDir = -1;
    CrossStation &c = net.cs(cs);
    const bool l1 = swap.l1;
    if (cfg.singleSplitEn) {
        if (head[CC].empty()) return;
        if (l1) {
            if (swap.l1CurrDir < kDirs && !c.hasOutputFlit[swap.l1CurrDir] && c.send[swap.l1CurrDir] != nullptr)
                return;
            hwDir = swap.l1CurrDir;
        } else {
            hwDir = head[CC].front()->outport;
        }
        bufDir = CC;
        return;
    }
    bool hwEmpty[2];
    for (int d = 0; d < kDirs; d++) {
        Flit *hf = c.send[d];
        hwEmpty[d] = hf == nullptr ||
                     (c.insertAfterRemove && isLocalOut(hf->outport) && hf->outport - O_UP == slot &&
                      net.canSendFlitToLocal(hf, this, d, cs, now));
    }
    const bool hasCC = !head[CC].empty(), hasCW = !head[CW].empty();
    if (hasCC && !hasCW) {
        hwDir = (cfg.inputHighwayRedirectEn && !hwEmpty[CC] && hwEmpty[CW]) ? CW : CC;
        bufDir = CC;
        return;
    }
    if (!hasCC && hasCW) {
        hwDir = (cfg.inputHighwayRedirectEn && hwEmpty[CC] && !hwEmpty[CW]) ? CC : CW;
        bufDir = CW;
        return;
    }
    if (!hasCC && !hasCW) return;

    bool itag[2] = {net.isHighwayItag(cs, CC, slot), net.isHighwayItag(cs, CW, slot)};
    if (itag[CC] != itag[CW]) {
        hwDir = bufDir = itag[CC] ? CC : CW;
        return;
    }
    if (l1) {
        if (swap.l1CurrDir < kDirs && !c.hasOutputFlit[swap.l1CurrDir] && !hwEmpty[swap.l1CurrDir]) return;
        hwDir = swap.l1CurrDir;
        bufDir = swap.l1DirRR;
        return;
    }
    if (hwEmpty[CC] != hwEmpty[CW]) {
        hwDir = bufDir = hwEmpty[CC] ? CC : CW;
        return;
    }
    bool ccPrio = inOccu[CC] > inOccu[CW] ||
                  (cfg.busyDirectionEn && cfg.busyDirection == 0 &&
                   cfg.busyDirectionTh + inOccu[CC] >= inOccu[CW]);
    if (ccPrio) {
        hwDir = bufDir = CC;
        return;
    }
    bool cwPrio = inOccu[CW] > inOccu[CC] ||
                  (cfg.busyDirectionEn && cfg.busyDirection == 1 &&
                   cfg.busyDirectionTh + inOccu[CW] >= inOccu[CC]);
    if (cwPrio) {
        hwDir = bufDir = CW;
        return;
    }
    hwDir = bufDir = lastInputDir == CW ? CC : CW;
}

void NetworkInterface::setCandidate(std::int64_t now) {
    candVld = {{false, false}};
    if (cfg.maxSplitNum == 2) {
        for (int d = 0; d < kDirs; d++)
            if (!head[d].empty()) {
                candVld[d] = true;
                candBufDir[d] = d;
            }
        return;
    }
    int hw, buf;
    candidateArb(hw, buf, now);
    if (hw >= 0 && hw < kDirs) {
        candVld[hw] = true;
        candBufDir[hw] = buf;
    }
}

Flit *NetworkInterface::peekCandidate(int hwDir) const {
    if (!candVld[hwDir]) return nullptr;
    return head[candBufDir[hwDir]].front();
}

bool NetworkInterface::grantCounts(const Flit *f) const {
    if (!f || !f->txn || f->grantBypass) return false;
    if (f->txn->src.die != net.die) return false;
    if (!net.grantActive()) return false;
    if (globalGrantArbiter().config().reqWriteOnly && net.channel == Channel::REQ &&
        !grantIsWriteOpcode(f->txn->opcode))
        return false;
    const int d = f->txn->dst.die;
    return d >= 0 && d < kGrantMaxDests;
}

void NetworkInterface::popCandidate(int hwDir, std::int64_t) {
    ASSERT(candVld[hwDir], "popCandidate without candidate");
    int bd = candBufDir[hwDir];
    Flit *f = head[bd].front();
    if (grantCounts(f) && grantPending[f->txn->dst.die] > 0) grantPending[f->txn->dst.die]--;
    if (net.flitTrace && f && f->valid && f->txn)
        net.flitTrace->recordRingEvent(net.currentTick, net.die, net.ring, "flit_in", *f->txn, f->flitId);
    head[bd].pop_front();
    candVld[hwDir] = false;
    swap.onInject();
    inOccu[bd]--;
    successIntoway[bd]++;
    lastInputDir = bd;
    fc.consume(bd, swap.l1 || swap.l2);
    net.grantConsume(f);
    injected++;
}

// Target bits of the next route level on this ring (reference pushFlitToIn).
void NetworkInterface::applyRouteTargets(Flit *f) {
    f->tgtCs = f->tgtAllCs = f->tgtPort = 0;
    const auto &paths = f->route->paths;
    for (const auto &p : paths) {
        if (static_cast<int>(p.size()) <= f->routerLevel) continue;
        const RouteNode &n = p[f->routerLevel];
        if (n.ring != net.ring) continue;
        f->tgtAllCs |= 1ull << n.cs;
        if (n.slot == DOWN) f->tgtPort |= 1ull << n.cs;
    }
    const RouteNode &sel = paths[f->routeSelect][f->routerLevel];
    ASSERT(sel.ring == net.ring, "selected route node is not on this ring");
    f->tgtCs |= 1ull << sel.cs;
    if (sel.slot == DOWN) f->tgtPort |= 1ull << sel.cs;
}

// ESL sllc_special_routing: traffic whose real target is one of eight bottom
// HAs, while the local transit port is attached to this ring.
bool sllcFarHa(const RingNet &net, const Flit *f) {
    if (!f->txn || !net.dieIsTop) return false;
    static constexpr std::uint32_t kFarHa[] = {0x205, 0x211, 0x21d, 0x229, 0x23b, 0x247, 0x253, 0x25f};
    const std::uint32_t port = f->txn->dst.port & 0xffffu;
    if (std::find(std::begin(kFarHa), std::end(kFarHa), port) == std::end(kFarHa)) return false;
    if (net.dieIsTop(f->txn->dst.die)) return false;
    return net.mr.portOnRing(f->localPort, net.ring);
}

void NetworkInterface::pushFlitToIn(Flit *f, std::int64_t now) {
    const MultiRing &mr = net.mr;
    if (cfg.adaptRouteFlag || f->onceSecSwap) {
        f->secSwap = false;
        // Pass the current outport so an unassigned thisRingTgt direction keeps it.
        int dir = f->outport;
        mr.thisRingTgt(net.channel, net.ring, cs, f->localPort, f->tgtCs, f->tgtPort, dir);
        f->outport = dir;
        f->tgtAllCs = f->tgtCs;
        const auto &paths = f->route->paths;
        // ESL checks paths[0][0] for "injected at the source", then takes the
        // direction from the selected path.
        if (cfg.adaptRouteFlag && f->routerLevel == 0 && !paths.empty() && !paths[0].empty() &&
            paths[0][0].ring == net.ring && paths[0][0].cs == cs)
            f->outport = paths[f->routeSelect][0].dir;
        f->routerLevel++;
    } else {
        const RouteNode &n = f->route->paths[f->routeSelect][f->routerLevel];
        ASSERT(n.ring == net.ring && n.cs == cs, "flit injected at an NI that is not on its route");
        int shortest = n.dir;
        int out = shortest;
        if (cfg.haSpecialRouting &&
            (mr.kindOf(f->localPort) == DeviceKind::D2D || mr.kindOf(f->localPort) == DeviceKind::D2U)) {
            out = haSpecialRR == 0 ? shortest : (shortest ^ 1);
            haSpecialRR = (haSpecialRR + 1) % 3;
        } else if (cfg.sllcSpecialRouting && sllcFarHa(net, f)) {
            out = sllcSpecialRR == 0 ? shortest : (shortest ^ 1);
            sllcSpecialRR = (sllcSpecialRR + 1) % 3;
        }
        if (out >= kDirs) { // target on this CS: alternate directions
            out = directionRR;
            directionRR ^= 1;
        }
        f->outport = out;
        f->routerLevel++;
        applyRouteTargets(f);
    }
    if (net.expandTargets) net.expandTargets(*f, net.ring, true);
    auto g = mr.groupOfPort.find(f->localPort);
    if (g != mr.groupOfPort.end()) {
        f->isGroupTgt = true;
        f->groupId = g->second;
    }

    int dir = CC, opp = CW;
    if (cfg.shareBufferEn) {
        dir = f->outport % kDirs;
    } else if (cfg.singleSplitEn) {
        dir = CC;
    } else {
        dir = net.isSameDirection(cs, f->outport, CW) ? CW : CC;
        opp = dir ^ 1;
        bool adapt = cfg.adaptRouteFlag &&
                     (static_cast<double>(split[dir].size()) >
                          split[opp].size() + cfg.adaptThreshold * cfg.splitBufferDepth ||
                      splitCrd[dir] == 0);
        bool swapChange = splitCrd[dir] == 0 && swap.l1;
        bool sllcChange = splitCrd[dir] == 0 && (kind == DeviceKind::D2D || kind == DeviceKind::D2U);
        if (adapt || swapChange || sllcChange) std::swap(dir, opp);
    }
    pushToInBuffer(f, dir, now);
}

// ------------------------------------------------------------------ output

int NetworkInterface::outBufDepthRaw() const {
    if (isRbrg) return cfg.outBufDepth - rbrgUsed;
    return cfg.outBufDepth - static_cast<int>(outBuf.size());
}

int NetworkInterface::outBufFree() const { return outBufDepthRaw() - reserve.reserved(); }

int NetworkInterface::outOccupancy() const {
    return isRbrg ? rbrgUsed : static_cast<int>(outBuf.size());
}

int NetworkInterface::outSlotsWithCrd() const {
    if (isRbrg) return outBufDepthRaw() + peer->creditNum();
    return deviceCredits + outBufDepthRaw();
}

void NetworkInterface::updateMerge() {
    int free = outBufFree();
    int depth = free + lastMergeIn - lastMergeOut;
    bool merged = lastMergeIn > 0;
    mergeRR = (merged && depth == 3) || (depth == 1 && !merged);
    isOutFull = (merged && depth == 2) || (depth == 1 && merged) || free <= 0 || depth <= 0;
    if (depth == 3 || depth == 1) rrMergeDir ^= 1;
}

void NetworkInterface::reinitForNextRing(Flit *f) {
    // Reference TNetworkInterfaceRbrg::pushFlitToOut: compute the direction
    // and the targets on the next ring when the flit enters the bridge.
    const MultiRing &mr = net.mr;
    const int nextRing = peer->net.ring, nextCs = peer->cs;
    f->routerLevel++;
    // ESL's `dir` is uninitialized until getThisRingTgt or the path writes it.
    // Keep the flit's current outport in that role so a sentinel miss is stable.
    int dir = f->outport;
    if (f->secSwap || f->onceSecSwap) {
        f->onceSecSwap = true;
        f->secSwap = false;
        std::uint64_t a, b;
        mr.thisRingTgt(net.channel, nextRing, nextCs, f->localPort, a, b, dir);
    } else {
        dir = f->route->paths[f->routeSelect][f->routerLevel].dir;
    }
    // A same-CS departure is UP/DOWN (2/3). ESL does not round-robin it; the
    // output queue is `dir % 2`, and the peer injects along that buffer.
    f->outport = dir;
    f->tgtCs = f->tgtAllCs = f->tgtPort = 0;
    if (f->onceSecSwap) {
        int d2 = dir;
        mr.thisRingTgt(net.channel, nextRing, nextCs, f->localPort, f->tgtAllCs, f->tgtPort, d2);
        f->routerLevel++;
    } else {
        const RouteNode &n = f->route->paths[f->routeSelect][f->routerLevel];
        ASSERT(n.ring == nextRing && n.cs == nextCs, "ring bridge is not on the flit route");
        f->routerLevel++;
        for (const auto &p : f->route->paths) {
            if (static_cast<int>(p.size()) <= f->routerLevel) continue;
            const RouteNode &t = p[f->routerLevel];
            if (t.ring != nextRing) continue;
            f->tgtAllCs |= 1ull << t.cs;
            if (t.slot == DOWN) f->tgtPort |= 1ull << t.cs;
        }
    }
    f->tgtCs = f->tgtAllCs;
    if (peer->net.expandTargets) peer->net.expandTargets(*f, nextRing, false);
    f->tgtCs = f->tgtAllCs;
    ASSERT(f->tgtCs != 0, "flit has no target on ring " << nextRing);
}

void NetworkInterface::pushFlitToOut(Flit *f, int dir, std::int64_t now, const Mechanisms &m) {
    (void)dir;
    if (net.flitTrace && f && f->valid && f->txn)
        net.flitTrace->recordRingEvent(net.currentTick, net.die, net.ring, "flit_ejt", *f->txn, f->flitId);
    if (f->txn) f->txn->ejectFails += f->ejectFailed;
    f->ejectFailed = 0;
    if (isRbrg) {
        ASSERT(rbrgUsed < cfg.outBufDepth, "RBRG output buffer overflow");
        f->readyTime = now + cfg.outLatency;
        reinitForNextRing(f);
        rbrgOut[static_cast<int>(static_cast<unsigned>(f->outport) % static_cast<unsigned>(kDirs))].push_back(f);
        rbrgUsed++;
        if (m.cbusy && cfg.bufCbusyEn &&
            (net.channel == Channel::DAT || net.channel == Channel::RSP)) {
            int lvl = CbusyState::bufLevel(cfg, static_cast<double>(rbrgUsed) / cfg.outBufDepth);
            raiseCbusy(f->cbusy, lvl);
        }
    } else {
        ASSERT(static_cast<int>(outBuf.size()) < cfg.outBufDepth, "NI output buffer overflow");
        if (f->secSwap) {
            f->onceSecSwap = true;
            f->secSwap = false;
        }
        f->routerLevel++;
        outBuf.push_back(f);
    }
    mergeIn++;
    swap.outputStall = 0;
    ejected++;
}

void NetworkInterface::popFromOut(std::int64_t now, const Mechanisms &m) {
    if (!swap.l1 && m.etag)
        reserve.grant(now, net.rp.oneCycleLatency, net.rp.etagReserveCycle);
    mergeOut++;
}

const Flit *NetworkInterface::peekOut(std::int64_t now) const {
    if (outBuf.empty() || outBuf.front()->readyTime > now) return nullptr;
    return outBuf.front();
}

Flit *NetworkInterface::getFlitFromOut(std::int64_t now, const Mechanisms &m) {
    if (outBuf.empty() || outBuf.front()->readyTime > now) return nullptr;
    if (cfg.l1SwapEn && m.l1Swap && !swap.l1 && outSlotsWithCrd() < cfg.l1SwapOutBufferThLow)
        return nullptr;
    Flit *f = outBuf.front();
    if (m.cbusy && cfg.bufCbusyEn && (net.channel == Channel::DAT || net.channel == Channel::RSP)) {
        double pct = static_cast<double>(outBuf.size()) / cfg.outBufDepth;
        if (net.channel == Channel::RSP)
            for (NetworkInterface *d : datPeers)
                pct = std::max(pct, static_cast<double>(d->outOccupancy()) / d->cfg.outBufDepth);
        raiseCbusy(f->cbusy, CbusyState::bufLevel(cfg, pct));
    }
    outBuf.pop_front();
    popFromOut(now, m);
    return f;
}

// ------------------------------------------------------------------ phases

void NetworkInterface::preWork(std::int64_t now) {
    inputBufferFlow(now);
    lastMergeIn = mergeIn;
    lastMergeOut = mergeOut;
    mergeIn = mergeOut = 0;
}

void NetworkInterface::work(std::int64_t now, const Mechanisms &m) {
    successIntoway = {{0, 0}};
    if (!isRbrg) swap.update(cfg, outSlotsWithCrd(), m.l1Swap, m.l2Swap);
    updateInputCredit(now);
    if (m.etag) reserve.clearTimeouts(now, net.rp.oneCycleLatency);
    if (isInjectFailed(CC) || isInjectFailed(CW)) {
        swap.inputStall++;
        injectStallCycles++;
    } else {
        swap.inputStall = 0;
    }
    fc.work();
}

void NetworkInterface::xferRbrg(std::int64_t now, const Mechanisms &m) {
    for (int d = 0; d < kDirs; d++) {
        auto &q = rbrgOut[d];
        if (q.empty() || q.front()->readyTime > now) continue;
        if (peer->credit(d) <= 0) continue;
        Flit *f = q.front();
        q.pop_front();
        rbrgUsed--;
        popFromOut(now, m);
        if (f->txn) f->txn->ringChanges++;
        if (net.flitTrace && f && f->valid && f->txn) {
            net.flitTrace->recordRingEvent(net.currentTick, net.die, net.ring, "rbrg", *f->txn, f->flitId);
            net.flitTrace->recordRingEvent(net.currentTick, peer->net.die, peer->net.ring, "rbrg_idx", *f->txn, f->flitId);
            const std::uint32_t eb =
                (f->txn->channel == Channel::REQ || f->txn->channel == Channel::SNP)
                    ? (f->txn->traceZeroSize ? 0u : f->txn->reqSizeBytes)
                    : 0u;
            net.flitTrace->recordExc(net.currentTick, fabric::exc_dev::RBRG, net.die,
                                     static_cast<std::uint32_t>(net.ring), *f->txn, eb);
        }
        peer->pushToInBuffer(f, d, now);
        f->grantBypass = true;
    }
    swap.update(cfg, outSlotsWithCrd(), m.l1Swap, m.l2Swap);
}

bool NetworkInterface::idle() const {
    if (inOccu[0] || inOccu[1] || outOccupancy()) return false;
    if (mergeIn || mergeOut || lastMergeIn || lastMergeOut) return false;
    if (!shareCrdRdy.empty() || !splitCrdRdy[0].empty() || !splitCrdRdy[1].empty()) return false;
    if (swap.l1 || swap.l2 || swap.inputStall) return false;
    if (cbusy.windowLeft || cbusy.level) return false;
    if (reserve.tagNum() || reserve.reserved()) return false;
    if (!fc.idle()) return false;
    if (cfg.l1SwapEn && net.mech.l1Swap && outSlotsWithCrd() < cfg.l1SwapOutBufferThLow) return false;
    return true;
}

} // namespace ring
