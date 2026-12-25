#include "graphs/ring/Ring.h"
#include "Utils.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace ring {

namespace {

constexpr int kInf = std::numeric_limits<int>::max() / 4;

std::vector<std::string> tokenize(const std::string &line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == '#') break;
        if (std::isspace(static_cast<unsigned char>(c)) || c == '(' || c == ')') {
            if (!cur.empty()) out.push_back(cur), cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

int toInt(const std::string &s, const std::string &ctx) {
    try {
        std::size_t pos = 0;
        long long v = std::stoll(s, &pos, 0);
        if (pos != s.size()) throw std::invalid_argument(s);
        return static_cast<int>(v);
    } catch (const std::exception &) {
        throw std::runtime_error(ctx + ": expected integer, got '" + s + "'");
    }
}

std::uint64_t toU64(const std::string &s, const std::string &ctx) {
    try {
        std::size_t pos = 0;
        const unsigned long long v = std::stoull(s, &pos, 0);
        if (pos != s.size()) throw std::invalid_argument(s);
        return static_cast<std::uint64_t>(v);
    } catch (const std::exception &) {
        throw std::runtime_error(ctx + ": expected integer, got '" + s + "'");
    }
}

double toDouble(const std::string &s, const std::string &ctx) {
    try {
        std::size_t pos = 0;
        const double v = std::stod(s, &pos);
        if (pos != s.size()) throw std::invalid_argument(s);
        return v;
    } catch (const std::exception &) {
        throw std::runtime_error(ctx + ": expected number, got '" + s + "'");
    }
}

bool toBool(const std::string &s, const std::string &ctx) {
    if (s == "true" || s == "1") return true;
    if (s == "false" || s == "0") return false;
    throw std::runtime_error(ctx + ": expected bool, got '" + s + "'");
}

void parseFile(RingParams &p, const std::string &path, bool mustExist) {
    std::ifstream in(path);
    if (!in.is_open()) {
        if (mustExist) throw std::runtime_error("cannot open ring parameter file " + path);
        return;
    }
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        lineNo++;
        auto t = tokenize(line);
        if (t.empty()) continue;
        const std::string ctx = path + ":" + std::to_string(lineNo);
        const std::string &key = t[0];
        auto need = [&](std::size_t n) {
            if (t.size() < n) throw std::runtime_error(ctx + ": too few fields for " + key);
        };
        auto intList = [&](std::vector<int> &dst) {
            dst.clear();
            for (std::size_t i = 1; i < t.size(); i++) dst.push_back(toInt(t[i], ctx));
        };
        if (key == "CS_NUM") {
            need(2);
            p.csNum = toInt(t[1], ctx);
            if (p.csNum < 2 || p.csNum > 64)
                throw std::runtime_error(ctx + ": CS_NUM must be in [2, 64]");
            p.linkLatency.assign(p.csNum, {{1, 1}});
            p.weight.assign(p.csNum, std::vector<int>(p.csNum, kInf));
            for (int i = 0; i < p.csNum; i++) p.weight[i][i] = 0;
            p.neighbourPort.assign(p.csNum, {});
            p.posOf.assign(p.csNum, -1);
            p.uturnCs.assign(p.csNum, false);
            p.specialRouteDir.assign(p.csNum, {});
        } else if (key == "Node_list") {
            if (p.csNum == 0) throw std::runtime_error(ctx + ": Node_list before CS_NUM");
            p.nodeIds.clear();
            for (std::size_t i = 1; i < t.size(); i++) {
                int id = toInt(t[i], ctx);
                if (id < 0 || id >= p.csNum) throw std::runtime_error(ctx + ": node id out of range");
                p.posOf[id] = static_cast<int>(p.nodeIds.size());
                p.nodeIds.push_back(id);
            }
            if (static_cast<int>(p.nodeIds.size()) != p.csNum)
                throw std::runtime_error(ctx + ": Node_list must list CS_NUM nodes");
        } else if (key == "Topology") {
            need(2);
            if (t[1] == "FullRing") p.topology = Topology::FullRing;
            else if (t[1] == "HalfRing") p.topology = Topology::HalfRing;
            else throw std::runtime_error(ctx + ": unknown topology " + t[1]);
            int n = static_cast<int>(p.nodeIds.size());
            int check = p.topology == Topology::FullRing ? n : n - 1;
            for (int i = 0; i < check; i++) {
                int a = p.nodeIds[i], b = p.nodeIds[(i + 1) % n];
                p.weight[a][b] = p.weight[b][a] = 1;
                p.neighbourPort[a][b] = CW;
                p.neighbourPort[b][a] = CC;
                p.linkLatency[a][CW] = 1;
                p.linkLatency[b][CC] = 1;
            }
        } else if (key == "Link") {
            // Link CS a pa CS b pb latency [weight]
            need(8);
            if (t[1] != "CS" || t[4] != "CS") throw std::runtime_error(ctx + ": malformed Link");
            int a = toInt(t[2], ctx), pa = toInt(t[3], ctx);
            int b = toInt(t[5], ctx), pb = toInt(t[6], ctx);
            int lat = toInt(t[7], ctx);
            int w = t.size() >= 9 ? toInt(t[8], ctx) : lat;
            if (a < 0 || a >= p.csNum || b < 0 || b >= p.csNum || pa < 0 || pa > 1 || pb < 0 || pb > 1)
                throw std::runtime_error(ctx + ": Link endpoint out of range");
            if (lat < 0) throw std::runtime_error(ctx + ": link latency must be >= 0");
            int n = static_cast<int>(p.nodeIds.size());
            int da = p.posOf[a], db = p.posOf[b];
            bool adjacent = std::abs(da - db) == 1 ||
                            (p.topology == Topology::FullRing && std::abs(da - db) == n - 1);
            if (!adjacent)
                throw std::runtime_error(ctx + ": cut-through links are not supported");
            p.weight[a][b] = p.weight[b][a] = w;
            p.neighbourPort[a][b] = pa;
            p.neighbourPort[b][a] = pb;
            p.linkLatency[a][pa] = lat;
            p.linkLatency[b][pb] = lat;
        } else if (key == "singleDirAddLink") {
            for (std::size_t i = 1; i + 1 < t.size(); i += 2) {
                int cs = toInt(t[i], ctx), d = toInt(t[i + 1], ctx);
                if (cs < 0 || cs >= p.csNum || d < 0 || d > 1)
                    throw std::runtime_error(ctx + ": bad singleDirAddLink");
                p.linkLatency[cs][d]++;
            }
        } else if (key == "etagReserveCycle") {
            need(2); p.etagReserveCycle = toInt(t[1], ctx);
        } else if (key == "etagMaxReserveSlots") {
            need(2); p.etagMaxReserveSlots = std::max(1, toInt(t[1], ctx));
        } else if (key == "etagFcEn" || key == "etagUarch") {
            need(2); (void)toBool(t[1], ctx);
        } else if (key == "etagFcWindow" || key == "etagUarchSlots") {
            need(2); (void)toInt(t[1], ctx);
        } else if (key == "etagFcLevel") {
            need(2); for (std::size_t i = 1; i < t.size(); i++) (void)toInt(t[i], ctx);
        } else if (key == "reservedChangeRingSlot") {
            need(2); p.reservedChangeRingSlot = toBool(t[1], ctx);
        } else if (key == "reservedChangeRingSlotNum") {
            need(2); p.changeRingSlotNum = toInt(t[1], ctx);
        } else if (key == "justCcRingSlot") {
            need(2); toBool(t[1], ctx); // only meaningful for HalfRing slot seeding
        } else if (key == "sta_leaf_tag_cc_cs") {
            intList(p.staLeafTagCc);
        } else if (key == "sta_leaf_tag_cw_cs") {
            intList(p.staLeafTagCw);
        } else if (key == "dyn_leaf_tag_en") {
            need(2); p.dynLeafTagEn = toBool(t[1], ctx);
        } else if (key == "dyn_leaf_tag_monitor_window") {
            need(2); p.dynLeafTagWindow = toInt(t[1], ctx);
        } else if (key == "dyn_leaf_tag_th") {
            intList(p.dynLeafTagTh);
        } else if (key == "dyn_leaf_tag_num") {
            intList(p.dynLeafTagNum);
        } else if (key == "flowCtrl_En") {
            need(2); p.fc.en = toBool(t[1], ctx);
        } else if (key == "flowCtrl_For_ALLCS") {
            need(2); p.fc.forAllCs = toBool(t[1], ctx);
        } else if (key == "flowCtrlRate_For_ALLCS") {
            // Parsed and explicitly unused per doc 13 §15 #4 (reference overwrites base rate with 1.0).
            need(2); p.fc.rateForAllCs = toInt(t[1], ctx);
        } else if (key == "flowCtrlWindow_For_ALLCS" || key == "flowCtrlWindow") {
            need(2); p.fc.window = toInt(t[1], ctx);
        } else if (key == "flowCtrlTimeoutLine_For_ALLCS" || key == "flowCtrlTimeoutLine") {
            need(2); p.fc.timeoutLine = toInt(t[1], ctx);
        } else if (key == "flowCtrlLevel") {
            need(2); intList(p.fc.levels);
        } else if (key == "flowCtrlSpreadCnt") {
            need(2); p.fc.spreadCnt = toInt(t[1], ctx);
        } else if (key == "flowCtrlUseNoFlowctlFailRate") {
            need(2); p.fc.useNoFlowctlFailRate = toBool(t[1], ctx);
        } else if (key == "flowCtrlOwnUseTotalFailRate") {
            need(2); p.fc.ownUseTotalFailRate = toBool(t[1], ctx);
        } else if (key == "flowCtrlSharedBucket") {
            need(2); p.fc.sharedBucket = toBool(t[1], ctx);
        } else if (key == "flowCtrlTokenBucketCap") {
            need(2); p.fc.tokenBucketCap = toDouble(t[1], ctx);
        } else if (key == "flowCtrlHoldCycles") {
            need(2); p.fc.holdCycles = toInt(t[1], ctx);
        } else if (key == "flowCtrlCrossCouple") {
            need(2); p.fc.crossCouple = toBool(t[1], ctx);
        } else if (key == "flowCtrlWritePureOnly") {
            need(2); p.fc.writePureOnly = toBool(t[1], ctx);
        } else if (key == "flowCtrlClassIsolate") {
            need(2); p.fc.classIsolate = toBool(t[1], ctx);
        } else if (key == "flowCtrlMixedGateMask") {
            need(2); p.fc.mixedGateMask = static_cast<std::uint32_t>(toInt(t[1], ctx));
        } else if (key == "flowCtrlMixedBaseRate") {
            need(2); p.fc.mixedBaseRate = toDouble(t[1], ctx);
        } else if (key == "flowCtrlMixedSlope") {
            need(2); p.fc.mixedSlope = toDouble(t[1], ctx);
        } else if (key == "flowCtrlLocMask") {
            need(2); p.fc.locMask = static_cast<std::uint32_t>(toInt(t[1], ctx));
        } else if (key == "flowCtrlStartDelay") {
            need(2); p.fc.startDelay = static_cast<std::uint32_t>(toInt(t[1], ctx));
        } else if (key == "flowCtrlSteadyEn") {
            need(2); p.fc.steadyEn = toBool(t[1], ctx);
        } else if (key == "flowCtrlRWSplit") {
            need(2); p.fc.rwSplit = toBool(t[1], ctx);
        } else if (key == "flowCtrlEjectFeedback") {
            need(2); p.fc.ejectFeedback = toBool(t[1], ctx);
        } else if (key == "flowCtrlGateMask") {
            need(2); p.fc.gateMask = static_cast<std::uint32_t>(toInt(t[1], ctx));
        } else if (key == "flowCtrlBaseRate") {
            need(2); p.fc.baseRate = toDouble(t[1], ctx);
        } else if (key == "flowCtrlSlope") {
            need(2); p.fc.slope = toDouble(t[1], ctx);
        } else if (key == "flowCtrlWriteSlope") {
            need(2); p.fc.writeSlope = toDouble(t[1], ctx);
        } else if (key == "flowCtrlEgrCreditRateMax_For_ALLCS" || key == "flowCtrlEgrCreditRateMax") {
            need(2); p.fc.egrCreditRateMax = toInt(t[1], ctx);
        } else if (key == "flowCtrlEgrCreditRateMin_For_ALLCS" || key == "flowCtrlEgrCreditRateMin") {
            need(2); p.fc.egrCreditRateMin = toInt(t[1], ctx);
        } else if (key == "flowCtrlIngCreditRateMax_For_ALLCS" || key == "flowCtrlIngCreditRateMax") {
            need(2); p.fc.ingCreditRateMax = toInt(t[1], ctx);
        } else if (key == "flowCtrlIngCreditRateMin_For_ALLCS" || key == "flowCtrlIngCreditRateMin") {
            need(2); p.fc.ingCreditRateMin = toInt(t[1], ctx);
        } else if (key == "flowCtrlEgrCreditRateHighWater_For_ALLCS" || key == "flowCtrlEgrCreditRateHighWater") {
            need(2); p.fc.egrCreditRateHighWater = toInt(t[1], ctx);
        } else if (key == "flowCtrlEgrCreditRateLowWater_For_ALLCS" || key == "flowCtrlEgrCreditRateLowWater") {
            need(2); p.fc.egrCreditRateLowWater = toInt(t[1], ctx);
        } else if (key == "flowCtrlIngCreditRateHighWater_For_ALLCS" || key == "flowCtrlIngCreditRateHighWater") {
            need(2); p.fc.ingCreditRateHighWater = toInt(t[1], ctx);
        } else if (key == "flowCtrlIngCreditRateLowWater_For_ALLCS" || key == "flowCtrlIngCreditRateLowWater") {
            need(2); p.fc.ingCreditRateLowWater = toInt(t[1], ctx);
        } else if (key == "flowCtrlPunishMulL1") {
            need(2); p.fc.punishMul[0] = toInt(t[1], ctx);
        } else if (key == "flowCtrlPunishMulL2") {
            need(2); p.fc.punishMul[1] = toInt(t[1], ctx);
        } else if (key == "flowCtrlPunishMulL3") {
            need(2); p.fc.punishMul[2] = toInt(t[1], ctx);
        } else if (key == "flowCtrlPunishSubL1") {
            need(2); p.fc.punishSub[0] = toInt(t[1], ctx);
        } else if (key == "flowCtrlPunishSubL2") {
            need(2); p.fc.punishSub[1] = toInt(t[1], ctx);
        } else if (key == "flowCtrlPunishSubL3") {
            need(2); p.fc.punishSub[2] = toInt(t[1], ctx);
        } else if (key == "flowCtrlRewardAddLoL1") {
            need(2); p.fc.rewardLo[0] = toInt(t[1], ctx);
        } else if (key == "flowCtrlRewardAddLoL2") {
            need(2); p.fc.rewardLo[1] = toInt(t[1], ctx);
        } else if (key == "flowCtrlRewardAddLoL3") {
            need(2); p.fc.rewardLo[2] = toInt(t[1], ctx);
        } else if (key == "flowCtrlRewardAddHiL1") {
            need(2); p.fc.rewardHi[0] = toInt(t[1], ctx);
        } else if (key == "flowCtrlRewardAddHiL2") {
            need(2); p.fc.rewardHi[1] = toInt(t[1], ctx);
        } else if (key == "flowCtrlRewardAddHiL3") {
            need(2); p.fc.rewardHi[2] = toInt(t[1], ctx);
        } else if (key == "flowCtrlMerge_For_ALLCS") {
            need(2); p.fc.mergeForAllCs = toBool(t[1], ctx);
        } else if (key == "flowCtrlMergeRate_For_ALLCS") {
            // Parsed and explicitly unused per doc 13 §15 #5 (merge shares main window/rate).
            need(2); p.fc.mergeRateForAllCs = toInt(t[1], ctx);
        } else if (key == "flowCtrlMergeWindow_For_ALLCS") {
            // Parsed and explicitly unused per doc 13 §15 #5.
            need(2); p.fc.mergeWindowForAllCs = toInt(t[1], ctx);
        } else if (key == "flowCtrlMergeTimeoutLine_For_ALLCS") {
            // Parsed and explicitly unused per doc 13 §15 #5.
            need(2); p.fc.mergeTimeoutLineForAllCs = toInt(t[1], ctx);
        } else if (key == "flowCtrlMergeLevel") {
            need(2); intList(p.fc.mergeLevels);
        } else if (key == "flowCtrlLevelTableRow") {
            // Format: flowCtrlLevelTableRow <row 0..7> <15 values in [-3, 3]> (doc 13 §6.5, §10.6).
            if (t.size() != 17)
                throw std::runtime_error(ctx + ": flowCtrlLevelTableRow expects row index + 15 values");
            const int row = toInt(t[1], ctx);
            if (row < 0 || row >= 8)
                throw std::runtime_error(ctx + ": flowCtrlLevelTableRow row index out of range 0..7");
            if (p.fc.levelTable.size() < 8) p.fc.levelTable.resize(8);
            p.fc.levelTable[static_cast<std::size_t>(row)].clear();
            for (std::size_t i = 2; i < 17; i++) {
                const int v = toInt(t[i], ctx);
                if (v < -3 || v > 3)
                    throw std::runtime_error(ctx + ": flowCtrlLevelTableRow value out of range [-3, 3]");
                p.fc.levelTable[static_cast<std::size_t>(row)].push_back(v);
            }
        } else if (key == "flowCtrl_For_CS" || key == "flowCtrlMerge_For_CS") {
            // CS_ID local_port up_mask down_mask rate window [timeoutLine] (doc 13 §10.2)
            need(7);
            RingFlowCtrlConfig::PerCsEntry e;
            e.csId = toInt(t[1], ctx);
            e.localPort = toInt(t[2], ctx);
            e.upMask = toU64(t[3], ctx);
            e.downMask = toU64(t[4], ctx);
            e.rate = toInt(t[5], ctx);
            e.window = toInt(t[6], ctx);
            e.timeoutLine = t.size() >= 8 ? toInt(t[7], ctx) : p.fc.timeoutLine;
            if (key == "flowCtrl_For_CS") p.fc.perCs.push_back(e);
            else p.fc.perCsMerge.push_back(e);
        } else if (key == "flowCtrl_Static_Rate") {
            need(2); p.fc.staticRate = toInt(t[1], ctx);
        } else if (key == "flowCtrl_Credit") {
            need(2); p.fc.staticCredit = toInt(t[1], ctx);
        } else if (key == "flowCtrl_Static_CS") {
            need(3);
            p.fc.staticEn = true;
            p.fc.staticUpMask = toU64(t[1], ctx);
            p.fc.staticDownMask = toU64(t[2], ctx);
        } else if (key == "inoutStatWinSize") {
            need(2); p.inoutStatWinSize = toInt(t[1], ctx);
        } else if (key == "inoutStatWinNum") {
            need(2); p.inoutStatWinNum = toInt(t[1], ctx);
        } else if (key == "UturnConnect") {
            if (p.csNum == 0) throw std::runtime_error(ctx + ": UturnConnect before CS_NUM");
            if ((t.size() - 1) % 2 != 0)
                throw std::runtime_error(ctx + ": UturnConnect expects pairs of 'CS <id>'");
            for (std::size_t i = 1; i + 1 < t.size(); i += 2) {
                if (t[i] != "CS") throw std::runtime_error(ctx + ": UturnConnect expected 'CS', got '" + t[i] + "'");
                const int csId = toInt(t[i + 1], ctx);
                if (csId < 0 || csId >= p.csNum)
                    throw std::runtime_error(ctx + ": UturnConnect CS out of range: " + std::to_string(csId));
                p.uturnCs[csId] = true;
            }
        } else if (key == "Special_Routing") {
            if (p.csNum == 0) throw std::runtime_error(ctx + ": Special_Routing before CS_NUM");
            if ((t.size() - 1) % 4 != 0)
                throw std::runtime_error(ctx + ": Special_Routing expects groups of 'CS <src> <dst> <dir>'");
            for (std::size_t i = 1; i + 3 < t.size(); i += 4) {
                if (t[i] != "CS") throw std::runtime_error(ctx + ": Special_Routing expected 'CS', got '" + t[i] + "'");
                const int src = toInt(t[i + 1], ctx);
                const int dst = toInt(t[i + 2], ctx);
                const int dir = toInt(t[i + 3], ctx);
                if (src < 0 || src >= p.csNum || dst < 0 || dst >= p.csNum || (dir != CC && dir != CW))
                    throw std::runtime_error(ctx + ": Special_Routing entry out of range");
                p.specialRouteDir[src][dst] = dir;
            }
        } else if (key.rfind("Change_Ring", 0) == 0 || key == "NodesInsertInterRingSlot" ||
                   key == "NodesInterRingCrossing") {
            if (t.size() > 1)
                throw std::runtime_error(ctx + ": '" + key + "' is not supported by this ring engine");
        } else if (key.rfind("###", 0) == 0) {
            continue;
        } else {
            throw std::runtime_error(ctx + ": unknown ring parameter '" + key + "'");
        }
    }
}

} // namespace

RingParams RingParams::load(const std::string &common, const std::string &base,
                            const std::string &channelSuffix) {
    RingParams p;
    if (!common.empty()) parseFile(p, common, false);
    // Ring-level keys from the common file must survive; topology keys come
    // from the ring file.
    parseFile(p, base, true);
    if (!channelSuffix.empty()) parseFile(p, base + "_" + channelSuffix, false);
    if (p.csNum == 0 || p.nodeIds.empty())
        throw std::runtime_error(base + ": missing CS_NUM / Node_list");
    p.finalize();
    return p;
}

void RingParams::finalize() {
    const int n = csNum;
    dist = weight;
    nextHop.assign(n, std::vector<int>(n));
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) nextHop[i][j] = j;
    // Same relaxation order and strict comparison as the reference Floyd, so
    // ties resolve identically.
    for (int k = 0; k < n; k++)
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                if (dist[i][k] + dist[k][j] < dist[i][j]) {
                    dist[i][j] = dist[i][k] + dist[k][j];
                    nextHop[i][j] = nextHop[i][k];
                }

    circleDirection.assign(n, CC);
    const int left = nodeIds.front(), right = nodeIds.back();
    for (int cs = 0; cs < n; cs++) {
        if (topology == Topology::FullRing)
            circleDirection[cs] = posOf[cs] % 2;
        else
            circleDirection[cs] = dist[cs][left] < dist[cs][right] ? CC : CW;
    }
    routeDir.assign(n, std::vector<int>(n, CC));
    for (int s = 0; s < n; s++) {
        // ESL stores circleDirection of CS id `pos(s)` into the self entry of
        // node `s` (generateCsConfig indexes csConfig by the Node_list slot).
        neighbourPort[s][s] = circleDirection[posOf[s]];
        for (int d = 0; d < n; d++) {
            if (dist[s][d] >= kInf)
                throw std::runtime_error("ring is not connected");
            routeDir[s][d] = neighbourPort[s].at(nextHop[s][d]);
        }
        if (s < static_cast<int>(specialRouteDir.size()))
            for (const auto &kv : specialRouteDir[s]) routeDir[s][kv.first] = kv.second;
    }
    oneCycleLatency = 0;
    if (topology == Topology::FullRing) {
        for (int cs : nodeIds) oneCycleLatency += linkLatency[cs][CC];
    } else {
        for (std::size_t i = 1; i < nodeIds.size(); i++)
            oneCycleLatency += linkLatency[nodeIds[i - 1]][CW];
        oneCycleLatency = oneCycleLatency * 2 + 2;
    }
    ASSERT(oneCycleLatency < 1000, "implausible ring latency " << oneCycleLatency);

    // Validate NI flow control parameters (doc 13 §4.3, §6.5, §10.2).
    if (fc.window <= 0)
        throw std::runtime_error("ring flowCtrlWindow must be > 0");
    if (fc.timeoutLine < 0)
        throw std::runtime_error("ring flowCtrlTimeoutLine must be >= 0");
    if (fc.spreadCnt < 0)
        throw std::runtime_error("ring flowCtrlSpreadCnt must be >= 0");
    if (fc.tokenBucketCap <= 0.0)
        throw std::runtime_error("ring flowCtrlTokenBucketCap must be > 0");
    auto checkAsc = [](const std::vector<int> &v, const char *name) {
        for (std::size_t i = 0; i < v.size(); i++) {
            if (v[i] < 0) throw std::runtime_error(std::string(name) + " thresholds must be >= 0");
            if (i > 0 && v[i] <= v[i - 1])
                throw std::runtime_error(std::string(name) + " thresholds must be strictly ascending");
        }
    };
    checkAsc(fc.levels, "flowCtrlLevel");
    checkAsc(fc.mergeLevels, "flowCtrlMergeLevel");
    if (!fc.levelTable.empty()) {
        if (fc.levelTable.size() != 8)
            throw std::runtime_error("flowCtrlLevelTable must have 8 rows");
        for (std::size_t r = 0; r < 8; r++)
            if (fc.levelTable[r].size() != 15)
                throw std::runtime_error("flowCtrlLevelTable row " + std::to_string(r) + " must have 15 columns");
    }
    if (fc.egrCreditRateMin <= 0 || fc.egrCreditRateMax <= 0 || fc.egrCreditRateMin > fc.egrCreditRateMax)
        throw std::runtime_error("ring flowCtrlEgrCreditRate Min/Max invalid");
    if (fc.ingCreditRateMin <= 0 || fc.ingCreditRateMax <= 0 || fc.ingCreditRateMin > fc.ingCreditRateMax)
        throw std::runtime_error("ring flowCtrlIngCreditRate Min/Max invalid");
    auto checkPerCs = [&](const std::vector<RingFlowCtrlConfig::PerCsEntry> &v, const char *name) {
        for (const auto &e : v) {
            if (e.csId < 0 || e.csId >= csNum)
                throw std::runtime_error(std::string(name) + ": CS_ID out of range");
            if (e.localPort != UP && e.localPort != DOWN)
                throw std::runtime_error(std::string(name) + ": local_port must be 0 or 1");
            if (e.window <= 0)
                throw std::runtime_error(std::string(name) + ": window must be > 0");
        }
    };
    checkPerCs(fc.perCs, "flowCtrl_For_CS");
    checkPerCs(fc.perCsMerge, "flowCtrlMerge_For_CS");
}

} // namespace ring
