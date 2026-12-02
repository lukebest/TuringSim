#include "graphs/ring/policies/FlowCtrl.h"
#include "Utils.h"
#include <algorithm>
#include <cmath>

namespace ring {

namespace {

std::uint64_t allCsMask(int n) {
    if (n <= 0) return 0;
    if (n >= 64) return ~std::uint64_t{0};
    return (std::uint64_t{1} << n) - 1;
}

void pushSample(std::deque<std::uint32_t> &q, std::uint32_t val, int cap) {
    if (static_cast<int>(q.size()) >= cap) q.pop_front();
    q.push_back(val);
}

std::uint32_t meanFloor(const std::deque<std::uint32_t> &q) {
    if (q.empty()) return 0;
    std::uint64_t sum = 0;
    for (std::uint32_t v : q) sum += v;
    return static_cast<std::uint32_t>(sum / q.size());
}

} // namespace

int NiFcState::mapLevelGe(std::uint32_t avg, const std::vector<int> &levels) {
    for (int i = static_cast<int>(levels.size()); i >= 1; i--) {
        if (static_cast<std::int64_t>(avg) >= static_cast<std::int64_t>(levels[static_cast<std::size_t>(i - 1)]))
            return i;
    }
    return 0;
}

int NiFcState::mapLevelGt(std::uint32_t avg, const std::vector<int> &levels) {
    for (int i = static_cast<int>(levels.size()); i >= 1; i--) {
        if (static_cast<std::int64_t>(avg) > static_cast<std::int64_t>(levels[static_cast<std::size_t>(i - 1)]))
            return i;
    }
    return 0;
}

int NiFcState::lookupLevelTable(int mergeLv, int calc) const {
    if (mergeLv < 0 || calc < 0) return 0;
    const auto r = static_cast<std::size_t>(mergeLv);
    const auto c = static_cast<std::size_t>(calc);
    if (r < cfg.levelTable.size() && c < cfg.levelTable[r].size())
        return cfg.levelTable[r][c];
    return 0;
}

void NiFcState::configure(const RingParams &rp, int cs, Slot slot, bool mechEnabled) {
    enabled = false;
    mergeEnabled = false;
    csId = cs;
    localPort = static_cast<int>(slot);
    nodeNum = rp.csNum;
    halfRing = rp.topology == Topology::HalfRing;
    cfg = rp.fc;

    if (!mechEnabled) return;

    // Legacy static bucket (flowCtrl_Static_Rate / flowCtrl_Credit /
    // flowCtrl_Static_CS): fixed refill rate, no adaptive loop.
    if (rp.fc.staticEn) {
        const std::uint64_t mask = (localPort == UP) ? rp.fc.staticUpMask : rp.fc.staticDownMask;
        if (csId >= 0 && csId < 64 && ((mask >> csId) & 1ull)) {
            enabled = true;
            staticMode = true;
            timeoutLine = std::max(1, rp.fc.timeoutLine);
            cntWindow = timeoutLine;
            tokenCap = std::max(1, rp.fc.staticCredit);
            const double r = static_cast<double>(rp.fc.staticRate) / static_cast<double>(timeoutLine);
            creditRate = {{r, r}};
            token = {{tokenCap, tokenCap}};
            return;
        }
    }

    if (!rp.fc.en) return;

    const std::uint64_t fullMask = allCsMask(nodeNum);
    if (rp.fc.forAllCs) {
        enabled = true;
        cntWindow = rp.fc.window;
        timeoutLine = rp.fc.timeoutLine;
        tableUpMask = fullMask;
        tableDownMask = fullMask;
    }
    // Fine-grained per-(cs, port) override (correct csId+localPort addressing per doc 13 §10.2, §15 #17).
    for (const auto &e : rp.fc.perCs) {
        if (e.csId == csId && e.localPort == localPort) {
            enabled = true;
            cntWindow = e.window;
            timeoutLine = e.timeoutLine;
            tableUpMask = e.upMask;
            tableDownMask = e.downMask;
        }
    }
    if (!enabled) return;

    if (rp.fc.mergeForAllCs) {
        mergeEnabled = true;
        mergeTableUpMask = fullMask;
        mergeTableDownMask = fullMask;
    }
    for (const auto &e : rp.fc.perCsMerge) {
        if (e.csId == csId && e.localPort == localPort) {
            mergeEnabled = true;
            mergeTableUpMask = e.upMask;
            mergeTableDownMask = e.downMask;
        }
    }

    sampleCap = std::max(1, timeoutLine / cntWindow);
    spreadCnt = rp.fc.spreadCnt;
    sharedBucket = rp.fc.sharedBucket;
    useNoFcFailRate = rp.fc.useNoFlowctlFailRate;
    ownUseTotalFailRate = rp.fc.ownUseTotalFailRate;
    steadyEn = rp.fc.steadyEn;
    tokenCap = rp.fc.tokenBucketCap;

    // Initial state (doc 13 §3.1, §9.1, §9.2)
    creditRate = {{1.0, 1.0}};
    token = {{tokenCap, tokenCap}};
    steady = false; // updated only in timeout branch when steadyEn==true (doc 13 §9.2, §15 #12)
    slide = 0;
    timeoutCnt = {{0, 0}};
    timeout = {{false, false}};
    for (int d = 0; d < kDirs; d++)
        for (int p = 0; p < kSlots; p++)
            fcTable[d][p].assign(static_cast<std::size_t>(nodeNum), 0);
    for (int p = 0; p < kSlots; p++)
        mergeTable[p].assign(static_cast<std::size_t>(nodeNum), 0);
}

void NiFcState::onAttempt(int dir) {
    if (!enabled) return;
    attemptFlag[dir] = true;
}

void NiFcState::onBlockedByFc(int dir) {
    if (!enabled) return;
    failByFc = true;
    failByFcDir[dir] = true;
    blocked++;
}

void NiFcState::onInjectFailed(int dir, bool blockedByFc) {
    if (!enabled) return;
    failAllFlag[dir] = true;
    failNoFcFlag[dir] = !blockedByFc;
}

void NiFcState::onEjectFail(int dir) {
    if (!enabled) return;
    outputFailCnt[dir]++;
}

void NiFcState::onCycleStats(const std::array<int, kDirs> &successNum) {
    if (!enabled) return;
    for (int d = 0; d < kDirs; d++) {
        if (attemptFlag[d]) attemptCnt[d]++;
        if (failNoFcFlag[d]) failNoFcCnt[d]++;
        if (failAllFlag[d]) failAllCnt[d]++;
        succCnt[d] += static_cast<std::uint64_t>(successNum[d]);
    }
}

void NiFcState::work() {
    if (!enabled) return;
    if (staticMode) {
        // Fixed-rate refill; no sampling, level lookup or message propagation.
        token[CC] = std::min(token[CC] + creditRate[CC] + creditRate[CW], tokenCap);
        token[CW] = token[CC];
        return;
    }

    // 1. Window sampling (check BEFORE increment -> samples at 65, 130, 195...; doc 13 §4.3)
    if (slide >= static_cast<std::uint64_t>(cntWindow)) {
        slide = 0;
        for (int d = 0; d < kDirs; d++) {
            pushSample(sampleAttempt[d], static_cast<std::uint32_t>(attemptCnt[d] - attemptOld[d]), sampleCap);
            pushSample(sampleSucc[d], static_cast<std::uint32_t>(succCnt[d] - succOld[d]), sampleCap);
            pushSample(sampleFailAll[d], static_cast<std::uint32_t>(failAllCnt[d] - failAllOld[d]), sampleCap);
            pushSample(sampleFailNoFc[d], static_cast<std::uint32_t>(failNoFcCnt[d] - failNoFcOld[d]), sampleCap);
            attemptOld[d] = attemptCnt[d];
            succOld[d] = succCnt[d];
            failAllOld[d] = failAllCnt[d];
            failNoFcOld[d] = failNoFcCnt[d];
        }
        const std::uint64_t mergeFail = outputFailCnt[CC] + outputFailCnt[CW];
        pushSample(sampleMerge, static_cast<std::uint32_t>(mergeFail - mergeFailOld), sampleCap);
        mergeFailOld = mergeFail;
    } else {
        slide++;
    }

    // 2. Integer floor averages (doc 13 §4.4)
    std::array<std::uint32_t, kDirs> failAvg{{0, 0}}, ownFailAvg{{0, 0}};
    for (int d = 0; d < kDirs; d++) {
        avgAttempt[d] = meanFloor(sampleAttempt[d]);
        avgSucc[d] = meanFloor(sampleSucc[d]);
        avgFailAll[d] = meanFloor(sampleFailAll[d]);
        avgFailNoFc[d] = meanFloor(sampleFailNoFc[d]);
        failAvg[d] = useNoFcFailRate ? avgFailNoFc[d] : avgFailAll[d];
        ownFailAvg[d] = ownUseTotalFailRate ? avgFailAll[d] : failAvg[d];
    }
    avgMerge = meanFloor(sampleMerge);

    // 3. Spatial aggregation: receive table max with direction reversal (doc 13 §5.2, §5.3)
    for (int travel = 0; travel < kDirs; travel++) {
        int best = 0;
        for (int p = 0; p < kSlots; p++) {
            const std::uint64_t mask = (p == UP) ? tableUpMask : tableDownMask;
            const auto &row = fcTable[travel][p];
            for (int cs = 0; cs < nodeNum; cs++) {
                if (((mask >> cs) & 1ull) && row[static_cast<std::size_t>(cs)] >= best)
                    best = row[static_cast<std::size_t>(cs)];
            }
        }
        rcvFc[1 - travel] = best;
    }
    {
        int best = 0;
        for (int p = 0; p < kSlots; p++) {
            const std::uint64_t mask = (p == UP) ? mergeTableUpMask : mergeTableDownMask;
            const auto &row = mergeTable[p];
            for (int cs = 0; cs < nodeNum; cs++) {
                if (((mask >> cs) & 1ull) && row[static_cast<std::size_t>(cs)] >= best)
                    best = row[static_cast<std::size_t>(cs)];
            }
        }
        rcvMerge = best;
    }

    // 4. Send level update & FC message generation (doc 13 §6.1, §6.2, §6.4)
    if (!halfRing) {
        for (int d = 0; d < kDirs; d++) {
            const int newLv = mapLevelGe(failAvg[d], cfg.levels);
            if (newLv != sendFc[d]) {
                const int txDir = 1 - d;
                if (sendMsg[txDir].has_value()) {
                    sendMsg[txDir]->fcValue = newLv;
                } else {
                    FlowCtrlMsg msg;
                    msg.csId = csId;
                    msg.localPort = localPort;
                    msg.fcValue = newLv;
                    msg.spreadCnt = spreadCnt;
                    msg.isMerge = false;
                    sendMsg[txDir] = msg;
                }
            }
            sendFc[d] = newLv;
            ownFc[d] = mapLevelGe(ownFailAvg[d], cfg.levels);
            ownSucc[d] = mapLevelGe(avgSucc[d], cfg.levels);
        }
    } else {
        const int newLv = mapLevelGe(failAvg[CC], cfg.levels);
        for (int d = 0; d < kDirs; d++) {
            if (newLv != sendFc[d]) {
                FlowCtrlMsg msg;
                msg.csId = csId;
                msg.localPort = localPort;
                msg.fcValue = newLv;
                msg.spreadCnt = spreadCnt;
                msg.isMerge = false;
                sendMsg[d] = msg;
            }
            sendFc[d] = newLv;
        }
        ownFc[CC] = ownFc[CW] = mapLevelGe(ownFailAvg[CC], cfg.levels);
        ownSucc[CC] = ownSucc[CW] = mapLevelGe(avgSucc[CC], cfg.levels);
    }

    if (mergeEnabled) {
        const int newMerge = mapLevelGt(avgMerge, cfg.mergeLevels);
        if (newMerge != sendMergeValue) {
            for (int d = 0; d < kDirs; d++) {
                if (sendMergeMsg[d].has_value()) {
                    sendMergeMsg[d]->fcValue = newMerge;
                } else {
                    FlowCtrlMsg msg;
                    msg.csId = csId;
                    msg.localPort = localPort;
                    msg.fcValue = newMerge;
                    msg.spreadCnt = spreadCnt;
                    msg.isMerge = true;
                    sendMergeMsg[d] = msg;
                }
            }
        }
        sendMergeValue = newMerge;
    }

    // 5. Timeout evaluation & credit rate update (increment BEFORE check -> timeouts at 64, 128...; doc 13 §4.3, §6.3, §8)
    for (int d = 0; d < kDirs; d++) {
        timeoutCnt[d]++;
        if (timeoutCnt[d] >= static_cast<std::uint64_t>(cntWindow)) {
            timeoutCnt[d] = 0;
            timeout[d] = true;
        } else {
            timeout[d] = false;
        }
    }

    for (int d = 0; d < kDirs; d++) {
        if (!timeout[d]) continue;
        if (steadyEn) steady = true;
        const int rcv = sharedBucket ? std::max(rcvFc[CC], rcvFc[CW]) : rcvFc[d];
        const int own = sharedBucket ? std::max(ownFc[CC], ownFc[CW]) : ownFc[d];
        calcFc[d] = std::clamp(rcvMerge + rcv - own + 7, 0, 14);
        const int fcLevel = lookupLevelTable(rcvMerge, calcFc[d]);
        if (fcLevel != 0) {
            const int idx = std::abs(fcLevel) - 1;
            const double high = (rcvMerge > 0 ? cfg.egrCreditRateHighWater : cfg.ingCreditRateHighWater) / 128.0;
            const double low = (rcvMerge > 0 ? cfg.egrCreditRateLowWater : cfg.ingCreditRateLowWater) / 128.0;
            if (fcLevel > 0) {
                if (creditRate[d] > high)
                    creditRate[d] *= cfg.punishMul[static_cast<std::size_t>(idx)] / 128.0;
                else
                    creditRate[d] += cfg.punishSub[static_cast<std::size_t>(idx)] / 128.0;
            } else {
                if (creditRate[d] < low)
                    creditRate[d] += cfg.rewardLo[static_cast<std::size_t>(idx)] / 128.0;
                else
                    creditRate[d] += cfg.rewardHi[static_cast<std::size_t>(idx)] / 128.0;
            }
            creditRate[d] = std::max(2.0 / 128.0, creditRate[d]);
        }
    }

    if (timeout[CC] || timeout[CW]) {
        const double cmin = (rcvMerge > 0 ? cfg.egrCreditRateMin : cfg.ingCreditRateMin) / 128.0;
        const double cmax = (rcvMerge > 0 ? cfg.egrCreditRateMax : cfg.ingCreditRateMax) / 128.0;
        const double total = creditRate[CC] + creditRate[CW];
        const double clamped = std::clamp(total, cmin, cmax);
        if (sharedBucket) {
            creditRate[CC] = creditRate[CW] = clamped / 2.0;
        } else if (total > 0.0) {
            creditRate[CC] = creditRate[CC] / total * clamped;
            creditRate[CW] = creditRate[CW] / total * clamped;
        }
    }

    // 6. Token bucket refill (doc 13 §9.1)
    if (sharedBucket) {
        token[CC] = std::min(token[CC] + creditRate[CC] + creditRate[CW], tokenCap);
        token[CW] = token[CC];
    } else {
        for (int d = 0; d < kDirs; d++)
            token[d] = std::min(token[d] + creditRate[d], tokenCap);
    }
}

void NiFcState::xfer() {
    if (!enabled) return;

    // Main table accepts spreadCnt >= 0 (doc 13 §7.6, §15 #8); replica readyTime ignored (§15 #9).
    for (int travel = 0; travel < kDirs; travel++) {
        for (const FlowCtrlMsg &fc : outMsgBuf[travel]) {
            if (fc.spreadCnt >= 0 && fc.localPort >= 0 && fc.localPort < kSlots && fc.csId >= 0 && fc.csId < nodeNum) {
                fcTable[travel][fc.localPort][static_cast<std::size_t>(fc.csId)] = fc.fcValue;
            }
        }
        outMsgBuf[travel].clear();
    }

    // Merge table accepts spreadCnt > 0 only (doc 13 §7.4, §7.6, §15 #8, #15).
    if (mergeEnabled) {
        for (const FlowCtrlMsg &fc : outMergeMsgBuf) {
            if (fc.spreadCnt > 0 && fc.localPort >= 0 && fc.localPort < kSlots && fc.csId >= 0 && fc.csId < nodeNum) {
                mergeTable[fc.localPort][static_cast<std::size_t>(fc.csId)] = fc.fcValue;
            }
        }
    }
    outMergeMsgBuf.clear();

    // Clear per-cycle flags (doc 13 §2.3 step 6, §4.2).
    attemptFlag = {{false, false}};
    failAllFlag = {{false, false}};
    failNoFcFlag = {{false, false}};
    failByFc = false;
    failByFcDir = {{false, false}};
}

bool NiFcState::blocks(int dir, bool inSwap) const {
    return enabled && !inSwap && !steady && token[dir] < 1.0;
}

void NiFcState::consume(int bufferDir, bool inSwap) {
    if (!enabled || inSwap || steady) return;
    ASSERT(token[bufferDir] >= 1.0, "NI flow control token underflow");
    token[bufferDir] -= 1.0;
    if (halfRing || sharedBucket)
        token[1 - bufferDir] -= 1.0;
}

void NiFcState::deliverMsg(int travelDir, const FlowCtrlMsg &msg) {
    if (!enabled) return;
    outMsgBuf[travelDir].push_back(msg);
}

void NiFcState::deliverMergeMsg(const FlowCtrlMsg &msg) {
    if (!enabled) return;
    outMergeMsgBuf.push_back(msg);
}

bool NiFcState::idle() const {
    if (!enabled) return true;
    for (int d = 0; d < kDirs; d++) {
        if (sendMsg[d].has_value() || sendMergeMsg[d].has_value() || !outMsgBuf[d].empty()) return false;
        if (token[d] < tokenCap) return false;
    }
    if (!outMergeMsgBuf.empty()) return false;
    const bool mainCanDecay = cfg.levels.empty() || cfg.levels.front() > 0;
    if (mainCanDecay && (sendFc[CC] != 0 || sendFc[CW] != 0)) return false;
    const bool mergeCanDecay = cfg.mergeLevels.empty() || cfg.mergeLevels.front() > 0;
    if (mergeCanDecay && sendMergeValue != 0) return false;
    return true;
}

} // namespace ring
