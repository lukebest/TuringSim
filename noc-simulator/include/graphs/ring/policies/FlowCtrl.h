#ifndef RING_POLICIES_FLOW_CTRL_H
#define RING_POLICIES_FLOW_CTRL_H

#include "graphs/ring/Ring.h"
#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace ring {

// Ring NI flow control bypass message (docs/external_impl/13_ring_ni_flow_control.md §7.1).
// Travels on an independent CS bypass channel alongside data flits.
struct FlowCtrlMsg {
    int csId = 0;               // source CS id
    int localPort = 0;          // source NI port: UP=0, DOWN=1
    int fcValue = 0;            // congestion level 0..7
    int spreadCnt = 0;          // remaining hops
    std::int64_t readyTime = 0; // highway arrival cycle
    bool isMerge = false;       // true for merge FC channel
};

// Six-step adaptive ring NI flow controller (docs/external_impl/13_ring_ni_flow_control.md):
//   1. Per-NI, per-direction inject attempt / succ / fail_all / fail_no_fc & eject fail stats
//   2. Sliding-window integer floor mean + receive table max + merge table max
//   3. Threshold mapping (>= main, > merge), calc_fc, 8x15 level table lookup
//   4. Reverse-direction NetworkFlowCtrl bypass propagation (main & merge)
//   5. High/low watermark punish/reward credit rate update + total-rate clamping
//   6. Floating-point token bucket refill, inject gating, and consumption
//
// Disabled by default (enabled == false): all runtime hooks return immediately
// for cycle-exact zero difference against the 12top baseline.
struct NiFcState {
    // ---- configuration (frozen on configure())
    bool enabled = false;
    bool mergeEnabled = false;
    bool staticMode = false; // legacy fixed-rate bucket (flowCtrl_Static_*)
    bool halfRing = false;
    // Doc 13 §4.6, §15 #1 & #20: replicate reference fail_no_fc attribution by default.
    bool legacyFailAttribution = true;

    int csId = 0;
    int localPort = UP;
    int nodeNum = 0;
    int cntWindow = 64;
    int timeoutLine = 128;
    int sampleCap = 2;
    int spreadCnt = 8;

    std::uint64_t tableUpMask = 0;
    std::uint64_t tableDownMask = 0;
    std::uint64_t mergeTableUpMask = 0;
    std::uint64_t mergeTableDownMask = 0;

    bool sharedBucket = true;
    bool useNoFcFailRate = true;
    bool ownUseTotalFailRate = false;
    bool steadyEn = false;
    double tokenCap = 4.0;
    RingFlowCtrlConfig cfg;

    // ---- step 1: cumulative counters & window samples (per dir CC=0, CW=1)
    std::array<std::uint64_t, kDirs> attemptCnt{{0, 0}};
    std::array<std::uint64_t, kDirs> succCnt{{0, 0}};
    std::array<std::uint64_t, kDirs> failAllCnt{{0, 0}};
    std::array<std::uint64_t, kDirs> failNoFcCnt{{0, 0}};

    std::array<std::uint64_t, kDirs> attemptOld{{0, 0}};
    std::array<std::uint64_t, kDirs> succOld{{0, 0}};
    std::array<std::uint64_t, kDirs> failAllOld{{0, 0}};
    std::array<std::uint64_t, kDirs> failNoFcOld{{0, 0}};

    std::array<std::deque<std::uint32_t>, kDirs> sampleAttempt;
    std::array<std::deque<std::uint32_t>, kDirs> sampleSucc;
    std::array<std::deque<std::uint32_t>, kDirs> sampleFailAll;
    std::array<std::deque<std::uint32_t>, kDirs> sampleFailNoFc;

    std::array<std::uint32_t, kDirs> avgAttempt{{0, 0}};
    std::array<std::uint32_t, kDirs> avgSucc{{0, 0}};
    std::array<std::uint32_t, kDirs> avgFailAll{{0, 0}};
    std::array<std::uint32_t, kDirs> avgFailNoFc{{0, 0}};

    // Merge (local eject failure) counters & samples
    std::array<std::uint64_t, kDirs> outputFailCnt{{0, 0}};
    std::uint64_t mergeFailOld = 0;
    std::deque<std::uint32_t> sampleMerge;
    std::uint32_t avgMerge = 0;

    // Per-cycle arbitration flags (cleared in xfer())
    std::array<bool, kDirs> attemptFlag{{false, false}};
    std::array<bool, kDirs> failAllFlag{{false, false}};
    std::array<bool, kDirs> failNoFcFlag{{false, false}};
    bool failByFc = false;                      // NI-level bool (doc 13 §15 #20)
    std::array<bool, kDirs> failByFcDir{{false, false}};

    // ---- step 2 & 3: levels & tables
    std::array<int, kDirs> sendFc{{0, 0}};
    std::array<int, kDirs> ownFc{{0, 0}};
    std::array<int, kDirs> ownSucc{{0, 0}};
    int sendMergeValue = 0;

    // fcTable[travel_dir][src_port][src_cs], mergeTable[src_port][src_cs]
    std::array<std::array<std::vector<int>, kSlots>, kDirs> fcTable;
    std::array<std::vector<int>, kSlots> mergeTable;

    std::array<int, kDirs> rcvFc{{0, 0}};
    int rcvMerge = 0;
    std::array<int, kDirs> calcFc{{0, 0}};

    // ---- step 4: outbound & inbound FC messages
    std::array<std::optional<FlowCtrlMsg>, kDirs> sendMsg;
    std::array<std::optional<FlowCtrlMsg>, kDirs> sendMergeMsg;
    std::array<std::vector<FlowCtrlMsg>, kDirs> outMsgBuf;
    std::vector<FlowCtrlMsg> outMergeMsgBuf;

    // ---- step 5 & 6: timeout, slide, credit rate, token bucket
    std::array<std::uint64_t, kDirs> timeoutCnt{{0, 0}};
    std::array<bool, kDirs> timeout{{false, false}};
    std::uint64_t slide = 0;
    std::array<double, kDirs> creditRate{{1.0, 1.0}};
    std::array<double, kDirs> token{{4.0, 4.0}};
    bool steady = false;

    // Statistics
    unsigned long long blocked = 0;

    // Initialize from ring parameters; remains disabled unless mechEnabled && rp.fc.en
    // and this (cs, slot) is selected by flowCtrl_For_ALLCS or flowCtrl_For_CS.
    void configure(const RingParams &rp, int cs, Slot slot, bool mechEnabled);

    // Step 1 hooks (CS data arbitration & eject)
    void onAttempt(int dir);
    void onBlockedByFc(int dir);
    void onInjectFailed(int dir, bool blockedByFc);
    void onEjectFail(int dir);

    // Step 3 hook (CS work end, before NI work clears successIntoway)
    void onCycleStats(const std::array<int, kDirs> &successNum);

    // Step 4 hook (NI work): sample -> averages -> aggregate -> send level/msg -> timeout/rate -> refill
    void work();

    // Step 6 hook (NI xfer): commit outMsgBuf / outMergeMsgBuf to tables, clear per-cycle flags
    void xfer();

    // Step 6 token gating & consumption
    bool blocks(int dir, bool inSwap) const;
    void consume(int bufferDir, bool inSwap);

    // Inbound message delivery from CS FC arbitration
    void deliverMsg(int travelDir, const FlowCtrlMsg &msg);
    void deliverMergeMsg(const FlowCtrlMsg &msg);

    // True when no tokens are refilling and no FC state/messages need further cycles to drain.
    bool idle() const;

    // Pure helpers (exposed for unit tests)
    static int mapLevelGe(std::uint32_t avg, const std::vector<int> &levels);
    static int mapLevelGt(std::uint32_t avg, const std::vector<int> &levels);
    int lookupLevelTable(int mergeLv, int calc) const;
};

using FlowCtrlState = NiFcState;

} // namespace ring

#endif
