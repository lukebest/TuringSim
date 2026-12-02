#include "graphs/ring/RingNet.h"
#include "Utils.h"
#include <algorithm>
#include <limits>

namespace ring {

RingNet::RingNet(const MultiRing &m, int r, Channel ch, int s, int d, bool top, const Mechanisms &me,
                 FlitPool &p)
    : mr(m), rp(m.rings[r][fabric::idx(ch)]), ring(r), channel(ch), sub(s), die(d), topDie(top), mech(me),
      pool(p) {
    const int n = rp.csNum;
    css_.resize(n);
    for (int i = 0; i < n; i++) css_[i].id = i;
    const int N = static_cast<int>(rp.nodeIds.size());
    for (int pos = 0; pos < N; pos++) {
        int id = rp.nodeIds[pos];
        CrossStation &c = css_[id];
        c.outLat = {{rp.linkLatency[id][CC], rp.linkLatency[id][CW]}};
        int left = pos > 0 ? rp.nodeIds[pos - 1] : (rp.topology == Topology::FullRing ? rp.nodeIds[N - 1] : id);
        int right = pos + 1 < N ? rp.nodeIds[pos + 1] : (rp.topology == Topology::FullRing ? rp.nodeIds[0] : id);
        c.neighbour = {{left, right}};
    }
}

NetworkInterface *RingNet::addNi(int csId, Slot slot, const PortParams &cfg, DeviceKind kind,
                                 std::uint32_t portId, bool isRbrg) {
    CrossStation &c = css_.at(csId);
    ASSERT(!c.ni[slot], "NI slot already used: ring " << ring << " cs " << csId);
    nis_.push_back(std::make_unique<NetworkInterface>(*this, csId, slot, cfg, kind, portId, isRbrg));
    NetworkInterface *ni = nis_.back().get();
    c.ni[slot] = ni;
    c.niCount++;
    return ni;
}

void RingNet::finalizeNis() {
    for (CrossStation &c : css_) {
        if (c.id < static_cast<int>(rp.uturnCs.size()) && rp.uturnCs[c.id] && c.niCount > 0)
            throw std::runtime_error("UturnConnect CS " + std::to_string(c.id) + " on ring " +
                                     std::to_string(ring) + " must not connect to any device/NI");
        bool iar = false, special = false;
        for (NetworkInterface *ni : c.ni) {
            if (!ni) continue;
            // reference: the last NI configured on the CS wins
            iar = ni->cfg.insertAfterRemoval;
            if (ni->cfg.doubleSplitEn && ni->cfg.maxSplitNum == 1) special = true;
        }
        c.insertAfterRemove = iar;
        if (special) { // reference setSpecialStructLatecny
            c.outLat[CC]++;
            c.outLat[CW]++;
        }
    }
    // Seed the static reserved slots (reference initRbrgSlot, top / IO dies).
    if (rp.reservedChangeRingSlot && mech.leafTag) {
        const DeviceKind owner = topDie ? DeviceKind::COC : DeviceKind::D2U;
        auto seed = [&](int csId, int dir) {
            ASSERT(csId >= 0 && csId < csCount(), "leaf tag CS out of range");
            Flit *f = pool.alloc();
            f->valid = false;
            f->changeRingReserved = true;
            f->staLeaf = true;
            f->slotKinds = kindBit(owner);
            f->slotThisDieOnly = true;
            f->outport = dir;
            f->readyTime = 0;
            css_[csId].in[dir].push_back(f);
            activeFlits_++;
            staticSlots++;
        };
        for (int csId : rp.staLeafTagCc) seed(csId, CC);
        for (int csId : rp.staLeafTagCw) seed(csId, CW);
    }
}

void RingNet::releaseFlit(Flit *f) {
    if (f) grantRelease(f);
    pool.release(f);
}

// ------------------------------------------------------------------ queries

bool RingNet::canSendFlitToLocal(Flit *f, NetworkInterface *ni, int dir, int csId, std::int64_t now) {
    if (!isLocalOut(f->outport)) return false;
    if (!ni->noReservedBuf(dir)) return true;
    if (!mech.etag) return false;
    if (f->destTagged) {
        if (f->taggerDestCs != csId) return false;
        if (ni->reserve.checkSlotReserved(dir, now)) {
            ni->reserve.clear(dir);
            ni->reserve.hits++;
            return true;
        }
        return false;
    }
    f->destTagged = ni->reserve.tryToTag(dir, now);
    f->taggerDestCs = csId;
    return false;
}

bool RingNet::isHighwayItag(int csId, int dir, int slot) const {
    const Flit *f = css_[csId].send[dir];
    return f && f->senderTagged && !f->canCancel && f->taggerCs == csId && f->taggerNi == slot;
}

bool RingNet::isTgtCs(Flit *f, CrossStation &c, bool &initTgt) {
    if (f->isGroupTgt) {
        for (int s = 0; s < kSlots; s++) {
            NetworkInterface *ni = c.ni[s];
            if (ni && ni->isGroupPort && ni->groupId == f->groupId) {
                f->outport = O_UP + s;
                return true;
            }
        }
    }
    if (!((f->tgtCs >> c.id) & 1ull)) return false;
    // Every path through this CS competes, including a V-ring detour path.
    std::uint32_t best = std::numeric_limits<std::uint32_t>::max();
    const auto &paths = f->route->paths;
    for (std::size_t i = 0; i < paths.size(); i++) {
        if (f->routerLevel >= static_cast<int>(paths[i].size())) continue;
        const RouteNode &n = paths[i][f->routerLevel];
        if (n.ring == ring && n.cs == c.id && f->route->priDist[i] < best) {
            f->routeSelect = static_cast<int>(i);
            best = f->route->priDist[i];
        }
    }
    f->outport = ((f->tgtPort >> c.id) & 1ull) ? O_DOWN : O_UP;
    initTgt = true;
    f->tgtCs = f->tgtAllCs; // once at the preferred target, any target will do
    return true;
}

// ------------------------------------------------------------------ CS steps

void RingNet::wayToLocal(CrossStation &c, int dir, std::int64_t now) {
    if (c.niCount == 0) return;
    Flit *f = c.send[dir];
    if (!f || !f->valid || !isLocalOut(f->outport)) return;
    NetworkInterface *ni = c.ni[f->outport - O_UP];
    ASSERT(ni, "flit targets an empty NI slot: ring " << ring << " cs " << c.id);
    const PortParams &p = ni->cfg;
    const int swapDir = (c.neighbour[dir] == c.id) ? (dir ^ 1) : dir;
    Flit *cand = ni->peekCandidate(swapDir);
    const bool l1 = ni->swap.l1;
    const bool allow = !l1 || (dir == ni->swap.l1CurrDir && p.maxSplitNum < 2) ||
                       (p.maxSplitNum >= 2 && cand &&
                        (isSameDirection(c.id, cand->outport, dir) || ni->kind == DeviceKind::D2D ||
                         ni->kind == DeviceKind::D2U));
    if (allow && canSendFlitToLocal(f, ni, dir, c.id, now)) {
        if (mech.cbusy && p.ejectCbusyEn) {
            if (channel == Channel::DAT) {
                raiseCbusy(f->cbusy, ni->cbusy.level);
            } else if (channel == Channel::RSP) {
                int lvl = ni->cbusy.level;
                for (NetworkInterface *d : ni->datPeers) lvl = std::max(lvl, d->cbusy.level);
                raiseCbusy(f->cbusy, lvl);
            }
            if (ni->cbusy.level) ni->cbusy.marks++;
        }
        Flit *out = f;
        if (f->isSlotReserved()) {
            // The slot keeps circulating as a placeholder; the payload ejects
            // in a fresh flit (reference: newFlit + CurFlit->valid = false).
            out = pool.alloc();
            *out = *f;
            out->senderTagged = out->changeRingReserved = out->staLeaf = out->dynLeaf = false;
            out->destTagged = false;
            f->valid = false;
            f->txn = nullptr;
            f->route = nullptr;
            f->tgtCs = f->tgtAllCs = f->tgtPort = 0;
            f->isGroupTgt = false;
            f->routerLevel = 0;
            f->secSwap = f->onceSecSwap = false;
        } else {
            c.send[dir] = nullptr;
            activeFlits_--;
        }
        out->readyTime = now + p.outLatency - 1;
        ni->pushFlitToOut(out, dir, now, mech);
        grantRelease(out);
        ejections++;
        return;
    }
    if (allow) {
        ni->swap.outputStall++;
        if (mech.cbusy) ni->cbusy.onEjectFail(p);
        f->canUturn = true;
    }
    f->ejectFailed++;
    ni->ejectFails++;
    ni->fc.onEjectFail(dir);
    ejectFailures++;
    if (f->txn && f->txn->dst.die == die) globalGrantArbiter().pressure(die, currentTick);
}

void RingNet::itagProcess(CrossStation &c, int dir, std::int64_t now) {
    if (c.niCount == 0) return;
    Flit *f = c.send[dir];
    if (!f || f->valid) return;
    if (!(f->senderTagged && f->taggerCs == c.id && f->taggerOutDir == dir)) return;
    NetworkInterface *ni = c.ni[f->taggerNi];
    if (!ni) return;
    // Doc 13 §15 #16: i-tag path checks token[0] and does not set fail_by_fc.
    if (ni->fc.blocks(CC, ni->swap.l1 || ni->swap.l2)) return;
    Flit *cand = ni->peekCandidate(dir);
    if (cand && isSameDirection(c.id, cand->outport, dir) && ni->isIntoWay() && grantAllowed(cand)) {
        copyTagStatus(*f, *cand);
        if (!f->canCancel) {
            cand->canCancel = true;
        } else {
            cand->senderTagged = false;
            c.haveItag = false;
        }
        releaseFlit(f);
        c.send[dir] = cand;
        ni->popCandidate(dir, now);
        c.localToken[dir] = ni->slot;
        c.itagReplaced++;
        injections++;
    } else if (f->canCancel) {
        f->senderTagged = false;
        if (!f->isSlotReserved()) {
            releaseFlit(f);
            c.send[dir] = nullptr;
            activeFlits_--;
        }
        c.haveItag = false;
        c.itagCancelled++;
    } else {
        f->canCancel = true;
    }
}

bool RingNet::wantItag(CrossStation &c, Flit *f, int inport, std::int64_t now) const {
    if (!mech.itag || f->sentTag || c.haveItag) return false;
    const int thr = c.ni[inport]->cfg.itagThreshold;
    return f->checkedTime + 2LL * thr <= now;
}

bool RingNet::sendFlitToWay(CrossStation &c, Flit *f, int inport, int dir, std::int64_t now) {
    NetworkInterface *ni = c.ni[inport];
    Flit *&cur = c.send[dir];
    auto take = [&]() {
        cur = f;
        ni->popCandidate(dir, now);
        c.localToken[dir] = inport;
    };
    if (!cur) {
        take();
        activeFlits_++;
        return true;
    }
    if (ni->swap.l1 && !cur->valid) { // L1 swap may claim any placeholder
        copyTagStatus(*cur, *f);
        releaseFlit(cur);
        take();
        return true;
    }
    if (mech.leafTag && !cur->valid && cur->changeRingReserved && (cur->slotKinds & kindBit(ni->kind)) &&
        (!cur->slotThisDieOnly || (f->txn && f->txn->dst.die == die))) {
        copyTagStatus(*cur, *f);
        f->changeRingReserved = true;
        releaseFlit(cur);
        take();
        return true;
    }
    if (mech.leafTag && rp.dynLeafTagEn && !cur->valid && cur->dynLeaf && ni->kind == DeviceKind::COC) {
        copyTagStatus(*cur, *f);
        releaseFlit(cur);
        take();
        return true;
    }
    if (wantItag(c, f, inport, now) && cur->valid && !cur->isSlotReserved()) {
        cur->senderTagged = true;
        cur->taggerCs = c.id;
        cur->taggerNi = inport;
        cur->taggerOutDir = dir;
        cur->canCancel = false;
        f->sentTag = true;
        c.haveItag = true;
        c.itagIssued++;
    }
    return false;
}

void RingNet::localToWay(CrossStation &c, int dir, std::int64_t now) {
    if (c.niCount == 0) return;
    int inPort = c.localToken[dir];
    for (int i = 0; i < kSlots; i++) {
        inPort = (inPort + 1) % kSlots;
        NetworkInterface *ni = c.ni[inPort];
        if (!ni || !ni->isIntoWay()) continue;
        Flit *cand = ni->peekCandidate(dir);
        if (!cand) continue;
        ni->fc.onAttempt(dir);
        if (ni->fc.blocks(dir, ni->swap.l1 || ni->swap.l2)) {
            ni->fc.onBlockedByFc(dir);
            continue;
        }
        if (!grantAllowed(cand)) {
            grantBlocked++;
            continue;
        }
        if (sendFlitToWay(c, cand, inPort, dir, now)) injections++;
    }
    // Step 1 fail attribution (doc 13 §4.2, §4.6, §15 #1 & #20).
    if (mech.niFlowCtrl && rp.fc.en) {
        NetworkInterface *lastNi = c.ni[inPort];
        for (int s = 0; s < kSlots; s++) {
            NetworkInterface *ni = c.ni[s];
            if (!ni || !ni->fc.enabled) continue;
            if (ni->isInjectFailed(dir)) {
                const bool byFc = ni->fc.legacyFailAttribution
                                      ? (lastNi ? lastNi->fc.failByFc : ni->fc.failByFc)
                                      : ni->fc.failByFcDir[dir];
                ni->fc.onInjectFailed(dir, byFc);
            }
        }
    }
}

void RingNet::markL2Swap(CrossStation &c) {
    for (NetworkInterface *ni : c.ni) {
        if (!ni || !ni->swap.l2) continue;
        for (int d = 0; d < kDirs; d++) {
            Flit *f = c.send[d];
            if (!f || !f->valid || f->secSwap) continue;
            f->secSwap = true;
            const int dist = mr.distOfRingToPort(ring, f->localPort);
            const bool mainRing = mr.isSwapMainRing(ring);
            if ((mainRing && dist > 2) || (!mainRing && dist > 1)) {
                std::uint64_t cs = 0, port = 0;
                int optDir = 0;
                mr.goSwapMainRingCs(channel, ring, c.id, cs, port, optDir);
                f->tgtCs |= cs;
                f->tgtAllCs |= cs;
                f->tgtPort |= port;
                l2Marked++;
            }
        }
    }
}

void RingNet::updateLeafTag(CrossStation &c, std::int64_t now) {
    if (!rp.dynLeafTagEn || !mech.leafTag) return;
    for (int d = 0; d < kDirs; d++) {
        bool failed = false;
        for (NetworkInterface *ni : c.ni)
            if (ni) failed = failed || ni->isInjectFailed(d);
        const int target = c.leaf.update(rp, d, failed, now);
        Flit *f = c.send[d];
        if (!f) continue;
        if (c.leafIssued[d] < target) {
            if (!f->dynLeaf && !f->staLeaf) {
                f->dynLeaf = true;
                c.leafIssued[d]++;
                leafSet++;
            }
        } else if (c.leafIssued[d] > target && f->dynLeaf) {
            f->dynLeaf = false;
            c.leafIssued[d]--;
            leafCleared++;
            if (!f->valid && !f->staLeaf && !f->senderTagged && !f->changeRingReserved) {
                releaseFlit(f);
                c.send[d] = nullptr;
                activeFlits_--;
            }
        }
    }
}

bool RingNet::canUTurn(const Flit *f) {
    if (!f) return true;
    if (f->isSlotReserved()) return false;
    if (!f->valid) return true;
    return f->canUturn && f->uturnTimes < 3;
}

void RingNet::tryUTurn(CrossStation &c) {
    if ((!c.send[CC] || !c.send[CC]->valid) && (!c.send[CW] || !c.send[CW]->valid)) return;
    if (!canUTurn(c.send[CC]) || !canUTurn(c.send[CW])) return;
    std::swap(c.send[CC], c.send[CW]);
    uturnSwaps++;
    for (int d = 0; d < kDirs; d++) {
        Flit *f = c.send[d];
        if (f && f->valid) {
            f->uturnTimes++;
            f->canUturn = false;
            uturnFlits++;
        }
    }
}

void RingNet::arbitrateFc(CrossStation &c, std::int64_t now) {
    if (!mech.niFlowCtrl || !rp.fc.en) return;
    for (int d = 0; d < kDirs; d++) {
        // Main FC bypass channel (doc 13 §7.3, §7.4)
        c.fcSend[d].reset();
        if (!c.fcIn[d].empty() && c.fcIn[d].front().readyTime <= now) {
            FlowCtrlMsg msg = c.fcIn[d].front();
            c.fcIn[d].pop_front();
            msg.spreadCnt--;
            for (NetworkInterface *ni : c.ni)
                if (ni) ni->fc.deliverMsg(d, msg);
            if (msg.spreadCnt > 0 && msg.csId != c.id) {
                msg.readyTime = now + c.outLat[d];
                c.fcSend[d] = msg;
            }
        }
        if (!c.fcSend[d].has_value()) {
            for (int i = 0; i < kSlots; i++) {
                const int s = (c.fcTxRr[d] + i) % kSlots;
                NetworkInterface *ni = c.ni[s];
                if (ni && ni->fc.enabled && ni->fc.sendMsg[d].has_value()) {
                    FlowCtrlMsg msg = *ni->fc.sendMsg[d];
                    ni->fc.sendMsg[d].reset();
                    msg.readyTime = now + c.outLat[d];
                    c.fcSend[d] = msg;
                    c.fcTxRr[d] = (s + 1) % kSlots;
                    break;
                }
            }
        }

        // Merge FC bypass channel (parallel to main FC, doc 13 §7.7)
        c.fcMergeSend[d].reset();
        if (!c.fcMergeIn[d].empty() && c.fcMergeIn[d].front().readyTime <= now) {
            FlowCtrlMsg msg = c.fcMergeIn[d].front();
            c.fcMergeIn[d].pop_front();
            msg.spreadCnt--;
            for (NetworkInterface *ni : c.ni)
                if (ni) ni->fc.deliverMergeMsg(msg);
            if (msg.spreadCnt > 0 && msg.csId != c.id) {
                msg.readyTime = now + c.outLat[d];
                c.fcMergeSend[d] = msg;
            }
        }
        if (!c.fcMergeSend[d].has_value()) {
            for (int i = 0; i < kSlots; i++) {
                const int s = (c.fcMergeTxRr[d] + i) % kSlots;
                NetworkInterface *ni = c.ni[s];
                if (ni && ni->fc.enabled && ni->fc.sendMergeMsg[d].has_value()) {
                    FlowCtrlMsg msg = *ni->fc.sendMergeMsg[d];
                    ni->fc.sendMergeMsg[d].reset();
                    msg.readyTime = now + c.outLat[d];
                    c.fcMergeSend[d] = msg;
                    c.fcMergeTxRr[d] = (s + 1) % kSlots;
                    break;
                }
            }
        }
    }
}

void RingNet::evaluateCs(CrossStation &c, std::int64_t now) {
    for (NetworkInterface *ni : c.ni)
        if (ni) ni->preWork(now);

    // arbitration: take arriving flits
    for (int d = 0; d < kDirs; d++) {
        auto &q = c.in[d];
        c.send[d] = nullptr;
        if (!q.empty() && q.front()->readyTime <= now) {
            Flit *f = q.front();
            q.pop_front();
            c.send[d] = f;
            bool init = false;
            if (f->valid && isTgtCs(f, c, init) && init) f->looped++;
        }
    }
    for (int d = 0; d < kDirs; d++) {
        Flit *f = c.send[d];
        c.hasOutputFlit[d] = f && f->valid && isLocalOut(f->outport);
    }
    const bool isUturn = mech.uturn && c.id < static_cast<int>(rp.uturnCs.size()) && rp.uturnCs[c.id];
    if (isUturn) {
        tryUTurn(c);
    } else {
        for (NetworkInterface *ni : c.ni)
            if (ni) {
                ni->updateMerge();
                ni->setCandidate(now);
            }
        if (c.insertAfterRemove) {
            wayToLocal(c, CC, now);
            wayToLocal(c, CW, now);
        }
        itagProcess(c, CC, now);
        itagProcess(c, CW, now);
        localToWay(c, CC, now);
        localToWay(c, CW, now);
        if (!c.insertAfterRemove) {
            wayToLocal(c, CC, now);
            wayToLocal(c, CW, now);
        }
        if (mech.l2Swap) markL2Swap(c);
        updateLeafTag(c, now);
    }

    for (int d = 0; d < kDirs; d++) {
        Flit *f = c.send[d];
        if (!f) continue;
        f->readyTime = now + c.outLat[d];
        f->outport = d;
        c.busy[d]++;
        if (f->valid) c.validBusy[d]++;
    }
    // Step 2: FC arbitration; Step 3: accumulate per-cycle stats before NI work clears successIntoway.
    arbitrateFc(c, now);
    for (NetworkInterface *ni : c.ni)
        if (ni) ni->fc.onCycleStats(ni->successIntoway);
    // Step 4: NI work (includes fc.work()).
    for (NetworkInterface *ni : c.ni) {
        if (!ni) continue;
        if (mech.cbusy) ni->cbusy.tick(topDie);
        ni->work(now, mech);
    }
}

void RingNet::evaluate(std::int64_t now) {
    if (!awake_) return;
    grantTick(now);
    for (CrossStation &c : css_) evaluateCs(c, now);
}

// ------------------------------------------------------------ ringGrant
//
// One aggregate request per source ring per window: the ring sums the queued
// first-hop flits of all its NIs per destination die, asks the central
// arbiter, and shares the returned credits among its NIs. A credit is
// consumed when the flit enters the ring and returned when it is ejected at
// its destination die.

bool RingNet::grantActive() const {
    const GrantArbiter &a = globalGrantArbiter();
    return a.enabled() && a.channelEnabled(static_cast<int>(channel));
}

bool RingNet::grantAllowed(const Flit *f) const {
    if (!grantActive() || !f || !f->txn || f->grantBypass) return true;
    if (f->txn->src.die != die) return true; // only the first hop at the source die pays
    if (globalGrantArbiter().config().reqWriteOnly && channel == Channel::REQ &&
        !grantIsWriteOpcode(f->txn->opcode))
        return true; // read requests bypass the gate
    const int d = f->txn->dst.die;
    if (d < 0 || d >= kGrantMaxDests) return true;
    if (globalGrantArbiter().config().localExempt && d == die) return true;
    return grantCredit[d] > 0;
}

void RingNet::grantConsume(Flit *f) {
    if (!f || !f->txn || f->grantBypass) return;
    if (f->txn->src.die != die) return;
    if (globalGrantArbiter().config().reqWriteOnly && channel == Channel::REQ &&
        !grantIsWriteOpcode(f->txn->opcode))
        return;
    const int d = f->txn->dst.die;
    if (d < 0 || d >= kGrantMaxDests) return;
    if (grantCredit[d] <= 0) return;
    grantCredit[d]--;
    f->grantCharged = true;
    grantInjected++;
}

void RingNet::grantRelease(Flit *f) {
    if (!f || !f->txn || !f->grantCharged) return;
    f->grantCharged = false;
    const int d = f->txn->dst.die;
    if (d >= 0 && d < kGrantMaxDests) globalGrantArbiter().release(d);
}

void RingNet::grantTick(std::int64_t) {
    if (!grantActive()) return;
    GrantArbiter &arb = globalGrantArbiter();
    if (grantAwait && currentTick >= grantReadyTick) {
        for (int i = 0; i < kGrantMaxDests; i++) {
            if (grantVec[i] > 0) {
                grantCredit[i] = std::min(grantCredit[i] + grantVec[i], arb.window(i));
                grantVec[i] = 0;
            }
        }
        grantAwait = false;
        wake();
    }
    if (grantAwait || currentTick < grantNextReq) return;
    grantNextReq = currentTick + arb.config().windowPs;
    const int cap = std::max(1, arb.config().cap);
    const bool localExempt = arb.config().localExempt;
    bool any = false;
    for (int i = 0; i < kGrantMaxDests; i++) {
        if (localExempt && i == die) {
            grantVec[i] = 0;
            continue;
        }
        int demand = 0;
        for (const auto &ni : nis_) demand += ni->grantDemand(i);
        const int room = std::max(0, cap - grantCredit[i]);
        const int want = std::min(demand, room);
        grantVec[i] = want > 0 ? arb.request(i, want, currentTick) : 0;
        if (grantVec[i] > 0) any = true;
    }
    if (!any) return;
    grantReadyTick = currentTick + arb.config().latencyPs;
    grantAwait = true;
}

void RingNet::commitHighway(std::int64_t now) {
    if (!awake_) return;
    for (CrossStation &c : css_) {
        for (int d = 0; d < kDirs; d++) {
            const int nb = c.neighbour[d];
            if (Flit *f = c.send[d]) {
                if (nb == c.id) // HalfRing end: turn around
                    c.in[d ^ 1].push_back(f);
                else
                    css_[nb].in[d].push_back(f);
                c.send[d] = nullptr;
            }
            if (c.fcSend[d].has_value()) {
                if (nb == c.id)
                    c.fcIn[d ^ 1].push_back(*c.fcSend[d]);
                else
                    css_[nb].fcIn[d].push_back(*c.fcSend[d]);
                c.fcSend[d].reset();
            }
            if (c.fcMergeSend[d].has_value()) {
                if (nb == c.id)
                    c.fcMergeIn[d ^ 1].push_back(*c.fcMergeSend[d]);
                else
                    css_[nb].fcMergeIn[d].push_back(*c.fcMergeSend[d]);
                c.fcMergeSend[d].reset();
            }
        }
    }
    for (auto &ni : nis_)
        if (ni->isRbrg) ni->xferRbrg(now, mech);
}

void RingNet::commitNis(std::int64_t) {
    if (!awake_) return;
    // Step 6: NI xferFc — write inbound FC replicas to tables and clear per-cycle flags.
    for (auto &ni : nis_) ni->fc.xfer();
    bool busy = activeFlits_ > 0 || grantAwait;
    if (!busy && mech.niFlowCtrl && rp.fc.en) {
        for (const CrossStation &c : css_) {
            for (int d = 0; d < kDirs; d++) {
                if (!c.fcIn[d].empty() || c.fcSend[d].has_value() ||
                    !c.fcMergeIn[d].empty() || c.fcMergeSend[d].has_value()) {
                    busy = true;
                    break;
                }
            }
            if (busy) break;
        }
    }
    for (auto &ni : nis_)
        if (!busy && !ni->idle()) busy = true;
    awake_ = busy;
}

} // namespace ring
