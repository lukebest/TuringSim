#ifndef RING_RING_H
#define RING_RING_H

#include "graphs/ring/RingTypes.h"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ring {

// Ring-level NI flow control parameters (docs/external_impl/13_ring_ni_flow_control.md §10.2).
// Default disabled (en=false); all adaptive parameters follow the 12top ESL defaults.
struct RingFlowCtrlConfig {
    struct PerCsEntry {
        int csId = 0;
        int localPort = 0; // UP=0, DOWN=1
        std::uint64_t upMask = 0;
        std::uint64_t downMask = 0;
        int rate = 128;        // parsed, unused per doc 13 §15 #4
        int window = 64;
        int timeoutLine = 128;
    };

    bool en = false;                     // flowCtrl_En
    bool forAllCs = false;               // flowCtrl_For_ALLCS
    // Legacy static token bucket (flowCtrl_Static_Rate / flowCtrl_Credit /
    // flowCtrl_Static_CS). Fixed rate per NI, no adaptive loop.
    bool staticEn = false;               // flowCtrl_Static_CS present
    int staticRate = 72;                 // tokens per timeoutLine window
    int staticCredit = 4;                // bucket capacity (flowCtrl_Credit)
    std::uint64_t staticUpMask = 0;      // flowCtrl_Static_CS <upMask>
    std::uint64_t staticDownMask = 0;    // flowCtrl_Static_CS <downMask>
    int rateForAllCs = 128;              // flowCtrlRate_For_ALLCS (parsed, unused per §15 #4)
    int window = 64;                     // flowCtrlWindow_For_ALLCS / flowCtrlWindow
    int timeoutLine = 128;               // flowCtrlTimeoutLine_For_ALLCS / flowCtrlTimeoutLine
    std::vector<int> levels;             // flowCtrlLevel
    int spreadCnt = 8;                   // flowCtrlSpreadCnt
    bool useNoFlowctlFailRate = true;    // flowCtrlUseNoFlowctlFailRate
    bool ownUseTotalFailRate = false;    // flowCtrlOwnUseTotalFailRate
    bool sharedBucket = true;            // flowCtrlSharedBucket
    double tokenBucketCap = 4.0;         // flowCtrlTokenBucketCap (TCsConfig default 4.0)
    uint32_t holdCycles = 0;             // flowCtrlHoldCycles
    bool steadyEn = false;               // flowCtrlSteadyEn
    bool rwSplit = false;                // flowCtrlRWSplit
    bool ejectFeedback = false;          // flowCtrlEjectFeedback
    std::uint32_t gateMask = 0xF;        // flowCtrlGateMask: bit (dir*2+class), class 0=read 1=write
    double baseRate = 1.0;               // flowCtrlBaseRate
    double slope = 0.3;                  // flowCtrlSlope
    double writeSlope = -1.0;            // flowCtrlWriteSlope
    bool crossCouple = false;            // flowCtrlCrossCouple
    bool writePureOnly = false;          // flowCtrlWritePureOnly
    bool classIsolate = false;           // flowCtrlClassIsolate
    std::uint32_t mixedGateMask = 0xFFFFFFFFu; // flowCtrlMixedGateMask
    double mixedBaseRate = -1.0;         // flowCtrlMixedBaseRate
    double mixedSlope = -1.0;            // flowCtrlMixedSlope
    std::uint32_t locMask = 0xF;         // flowCtrlLocMask
    std::uint32_t startDelay = 0;        // flowCtrlStartDelay

    int egrCreditRateMax = 128;          // flowCtrlEgrCreditRateMax[_For_ALLCS]
    int egrCreditRateMin = 2;            // flowCtrlEgrCreditRateMin[_For_ALLCS]
    int ingCreditRateMax = 128;          // flowCtrlIngCreditRateMax[_For_ALLCS]
    int ingCreditRateMin = 2;            // flowCtrlIngCreditRateMin[_For_ALLCS]
    int egrCreditRateHighWater = 36;     // flowCtrlEgrCreditRateHighWater[_For_ALLCS]
    int egrCreditRateLowWater = 36;      // flowCtrlEgrCreditRateLowWater[_For_ALLCS]
    int ingCreditRateHighWater = 36;     // flowCtrlIngCreditRateHighWater[_For_ALLCS]
    int ingCreditRateLowWater = 36;      // flowCtrlIngCreditRateLowWater[_For_ALLCS]

    std::array<int, 3> punishMul{{112, 96, 64}}; // flowCtrlPunishMulL1..L3
    std::array<int, 3> punishSub{{-2, -4, -8}};  // flowCtrlPunishSubL1..L3
    std::array<int, 3> rewardLo{{8, 16, 32}};    // flowCtrlRewardAddLoL1..L3
    std::array<int, 3> rewardHi{{2, 4, 8}};      // flowCtrlRewardAddHiL1..L3

    bool mergeForAllCs = false;          // flowCtrlMerge_For_ALLCS
    int mergeRateForAllCs = 128;         // flowCtrlMergeRate_For_ALLCS (parsed, unused per §15 #5)
    int mergeWindowForAllCs = 64;        // flowCtrlMergeWindow_For_ALLCS (parsed, unused per §15 #5)
    int mergeTimeoutLineForAllCs = 128;  // flowCtrlMergeTimeoutLine_For_ALLCS (parsed, unused per §15 #5)
    std::vector<int> mergeLevels;        // flowCtrlMergeLevel

    // 8 rows (rcv_merge 0..7) x 15 cols (calc_fc 0..14), values in [-3, 3].
    std::vector<std::vector<int>> levelTable;

    // Fine-grained per-(cs, port) overrides (flowCtrl_For_CS / flowCtrlMerge_For_CS).
    std::vector<PerCsEntry> perCs;
    std::vector<PerCsEntry> perCsMerge;
};

// Static description of one ring for one channel: cross stations, links,
// shortest paths and ring-level mechanism parameters. Parsed from the ESL
// Network_parameter files:
//   Network_parameter_common.csv, Network_parameter<N>.csv,
//   Network_parameter<N>.csv_<Req|Rsp|Snp|Dat>   (later files override)
struct RingParams {
    int csNum = 0;
    Topology topology = Topology::HalfRing;
    std::vector<int> nodeIds;      // ring order (position -> cs id)
    std::vector<int> posOf;        // cs id -> position
    // linkLatency[cs][CC|CW]: cycles to the CC (left) / CW (right) neighbour
    std::vector<std::array<int, kDirs>> linkLatency;
    std::vector<std::vector<int>> weight;  // routing weight graph
    std::vector<std::vector<int>> dist;    // shortest weighted distance
    std::vector<std::vector<int>> nextHop; // Floyd next node
    std::vector<std::map<int, int>> neighbourPort; // [cs][neighbour] -> port (0 CC / 1 CW)
    std::vector<int> circleDirection;      // direction used for "same CS" targets
    std::vector<std::vector<int>> routeDir;// [src][dst] -> CC/CW
    int oneCycleLatency = 0;               // e-tag timing base (sum of CC link latencies)

    // ---- U-turn and per-ring Special_Routing overrides
    std::vector<bool> uturnCs;             // [cs] -> true if listed in UturnConnect
    std::vector<std::map<int, int>> specialRouteDir; // [srcCs][dstCs] -> CC/CW override

    // ---- ring-level mechanism parameters
    int etagReserveCycle = 0;
    int etagMaxReserveSlots = 1;
    bool reservedChangeRingSlot = false;
    int changeRingSlotNum = 2;
    std::vector<int> staLeafTagCc, staLeafTagCw;
    bool dynLeafTagEn = false;
    int dynLeafTagWindow = 0;
    std::vector<int> dynLeafTagTh, dynLeafTagNum;
    RingFlowCtrlConfig fc;
    int inoutStatWinSize = 64;
    int inoutStatWinNum = 2;

    // Load for ring file `base` (".../Network_parameterN.csv") and channel
    // suffix ("Req", "Rsp", "Snp", "Dat"). `common` may be empty / missing.
    static RingParams load(const std::string &common, const std::string &base,
                           const std::string &channelSuffix);
    void finalize(); // Floyd + derived tables; called by load()
};

} // namespace ring

#endif
