#include "graphs/ring/MultiRing.h"
#include "Utils.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <stdexcept>

namespace fs = std::filesystem;

namespace ring {

DeviceKind deviceKindFromString(const std::string &s) {
    if (s == "AIC") return DeviceKind::AIC;
    if (s == "COC") return DeviceKind::COC;
    if (s == "HA") return DeviceKind::HA;
    if (s == "3DIO") return DeviceKind::IO3D;
    if (s == "D2D_SLLC") return DeviceKind::D2D;
    if (s == "D2U_SLLC") return DeviceKind::D2U;
    if (s == "STARS") return DeviceKind::STARS;
    if (s == "SDMAM") return DeviceKind::SDMAM;
    return DeviceKind::Generic;
}

const char *deviceKindName(DeviceKind k) {
    switch (k) {
    case DeviceKind::AIC: return "AIC";
    case DeviceKind::COC: return "COC";
    case DeviceKind::HA: return "HA";
    case DeviceKind::IO3D: return "3DIO";
    case DeviceKind::D2D: return "D2D_SLLC";
    case DeviceKind::D2U: return "D2U_SLLC";
    case DeviceKind::STARS: return "STARS";
    case DeviceKind::SDMAM: return "SDMAM";
    case DeviceKind::RBRG: return "RBRG";
    default: return "Generic";
    }
}

namespace {

constexpr int kInf = std::numeric_limits<int>::max() / 4;
const char *kChannelSuffix[] = {"Req", "Rsp", "Snp", "Dat"};

std::vector<std::string> tokenize(const std::string &line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == '#') break;
        if (std::isspace(static_cast<unsigned char>(c))) {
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

Slot toSlot(const std::string &s, const std::string &ctx) {
    if (s == "UP") return UP;
    if (s == "DOWN") return DOWN;
    throw std::runtime_error(ctx + ": expected UP/DOWN, got '" + s + "'");
}

int toChannelIdx(const std::string &s, const std::string &ctx) {
    std::string u;
    u.reserve(s.size());
    for (char c : s) u.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    if (u == "REQ" || u == "0") return 0;
    if (u == "RSP" || u == "1") return 1;
    if (u == "SNP" || u == "2") return 2;
    if (u == "DAT" || u == "3") return 3;
    throw std::runtime_error(ctx + ": expected channel REQ/RSP/SNP/DAT, got '" + s + "'");
}

std::uint64_t key(std::uint32_t a, std::uint32_t b) {
    return (static_cast<std::uint64_t>(a) << 32) | b;
}

// UP_PORT / DOWN_PORT in the ESL route node. Same-CS departures use this,
// not the (unset) arrival node's direction.
int leavingPort(Slot s) { return s == UP ? R_UP : R_DOWN; }

bool starsFamily(DeviceKind k) { return k == DeviceKind::STARS || k == DeviceKind::SDMAM; }

} // namespace

std::shared_ptr<PortConfig> MultiRing::portConfig(const std::string &path) {
    auto it = portConfigs.find(path);
    if (it != portConfigs.end()) return it->second;
    auto cfg = std::make_shared<PortConfig>(PortConfig::load(path));
    portConfigs[path] = cfg;
    return cfg;
}

std::shared_ptr<MultiRing> MultiRing::load(const std::string &manyringPath, TwoHopPolicy policy,
                                              bool strictNiSlots) {
    auto mr = std::make_shared<MultiRing>();
    mr->origin = manyringPath;
    mr->twoHopPolicy = policy;
    const fs::path cfgDir = fs::path(manyringPath).parent_path();
    // Port files are referenced as "./parameter_xxx/ring_cfg/port_y.toml";
    // resolve them by file name inside the manyring directory so a copied
    // export works wherever it is placed.
    auto resolve = [&](const std::string &ref) { return (cfgDir / fs::path(ref).filename()).string(); };

    std::ifstream in(manyringPath);
    if (!in.is_open()) throw std::runtime_error("cannot open " + manyringPath);
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        lineNo++;
        auto t = tokenize(line);
        if (t.empty()) continue;
        const std::string ctx = manyringPath + ":" + std::to_string(lineNo);
        const std::string &k = t[0];
        if (k == "sub_channel_cnt") {
            if (t.size() != 9) throw std::runtime_error(ctx + ": sub_channel_cnt needs 4 name/count pairs");
            for (int c = 0; c < kChannelCount; c++) {
                mr->subCnt[c] = toInt(t[2 + 2 * c], ctx);
                if (mr->subCnt[c] < 0 || mr->subCnt[c] > 4)
                    throw std::runtime_error(ctx + ": sub-channel count must be in [0,4]");
            }
        } else if (k == "ring_cnt") {
            mr->ringCnt = toInt(t.at(1), ctx);
        } else if (k == "Hring_cnt") {
            mr->hRingCnt = toInt(t.at(1), ctx);
        } else if (k == "routingStrategy1Hop") {
            mr->routingStrategy1Hop = toInt(t.at(1), ctx);
            if (mr->routingStrategy1Hop < 0 || mr->routingStrategy1Hop > 4)
                throw std::runtime_error(ctx + ": routingStrategy1Hop must be 0..4");
        } else if (k == "routingStrategy2Hop") {
            mr->routingStrategy2Hop = toInt(t.at(1), ctx);
            if (mr->routingStrategy2Hop < 0 || mr->routingStrategy2Hop > 1)
                throw std::runtime_error(ctx + ": routingStrategy2Hop must be 0 or 1");
        } else if (k == "swapMainRing") {
            mr->swapMainRings.clear();
            for (std::size_t i = 1; i < t.size(); i++) mr->swapMainRings.push_back(toInt(t[i], ctx));
        } else if (k == "aic3dioAllTgtEn") {
            mr->aic3dioAllTgtEn = toInt(t.at(1), ctx) != 0;
        } else if (k == "d2uSllcAllTgtEn" || k == "dmt_swap_tgt01_optimization" ||
                   k == "dmt_split_at_ringBridge_optimization" || k == "bridgeDebug" || k == "bridgeDatCnt") {
            // DMT / IO-die / debug options: no effect on this engine.
        } else if (k == "portIdGroup") {
            int g = toInt(t.at(1), ctx);
            for (std::size_t i = 2; i < t.size(); i++) {
                auto p = static_cast<std::uint32_t>(toInt(t[i], ctx));
                mr->groups[g].push_back(p);
                mr->groupOfPort[p] = g;
            }
        } else if (k == "SpecialRoute") {
            // SpecialRoute <ch> <srcPort> <dstPort> Choice <n> [Route (ring cs UP|DOWN dir)* ... [highLevel ...]]
            if (t.size() < 6 || t[4] != "Choice")
                throw std::runtime_error(ctx + ": SpecialRoute expects '<ch> <src> <dst> Choice <n> ...'");
            const int ch = toChannelIdx(t[1], ctx);
            const auto srcPort = static_cast<std::uint32_t>(toInt(t[2], ctx));
            const auto dstPort = static_cast<std::uint32_t>(toInt(t[3], ctx));
            const int choiceCnt = toInt(t[5], ctx);
            if (choiceCnt < 0) throw std::runtime_error(ctx + ": SpecialRoute Choice count must be >= 0");
            Route sr;
            if (choiceCnt == 0) {
                sr.reachable = false;
                mr->specialRoutes[ch][key(srcPort, dstPort)] = std::move(sr);
            } else {
                if (t.size() < 7 || t[6] != "Route")
                    throw std::runtime_error(ctx + ": SpecialRoute Choice > 0 must be followed by 'Route'");
                sr.reachable = true;
                sr.paths.resize(static_cast<std::size_t>(choiceCnt));
                sr.priDist.assign(static_cast<std::size_t>(choiceCnt), 0);
                sr.secDist.assign(static_cast<std::size_t>(choiceCnt), 0xffff);
                sr.selectId = 0;
                int routeId = 0;
                std::size_t i = 7;
                while (i < t.size()) {
                    if (t[i] == "Route") {
                        routeId++;
                        if (routeId >= choiceCnt)
                            throw std::runtime_error(ctx + ": SpecialRoute has more Route entries than Choice count");
                        i++;
                        continue;
                    }
                    if (t[i] == "highLevel") break;
                    if (i + 3 >= t.size())
                        throw std::runtime_error(ctx + ": truncated SpecialRoute node tuple");
                    RouteNode node;
                    node.ring = toInt(t[i], ctx);
                    node.cs = toInt(t[i + 1], ctx);
                    node.slot = toSlot(t[i + 2], ctx);
                    node.dir = toInt(t[i + 3], ctx);
                    sr.paths[static_cast<std::size_t>(routeId)].push_back(node);
                    i += 4;
                }
                for (int ri = 0; ri < choiceCnt; ri++)
                    if (sr.paths[static_cast<std::size_t>(ri)].size() < 2)
                        throw std::runtime_error(ctx + ": SpecialRoute path " + std::to_string(ri) + " too short");
                mr->specialRoutes[ch][key(srcPort, dstPort)] = std::move(sr);
            }
        } else if (k == "sllcSpecialSecSwap") {
            throw std::runtime_error(ctx + ": '" + k + "' is not supported by this ring engine");
        } else if (k == "ConnectPoint") {
            if (t.size() != 9) throw std::runtime_error(ctx + ": ConnectPoint needs 8 fields");
            ConnectPointDef cp;
            cp.a = {toInt(t[1], ctx), toInt(t[2], ctx), toSlot(t[3], ctx)};
            cp.b = {toInt(t[4], ctx), toInt(t[5], ctx), toSlot(t[6], ctx)};
            cp.cfgA = resolve(t[7]);
            cp.cfgB = resolve(t[8]);
            mr->connectPoints.push_back(cp);
        } else if (k == "ConnectDev") {
            // ConnectDev KIND ID (ring cs slot)*{4|8} cfg
            std::size_t triples = t.size() - 4;
            if (t.size() < 4 || triples % 3 != 0 || (triples / 3 != 4 && triples / 3 != 8))
                throw std::runtime_error(ctx + ": ConnectDev needs 12 (1x1) or 24 (1x2) attach tokens");
            DeviceAttach d;
            d.kind = t[1];
            d.deviceKind = deviceKindFromString(d.kind);
            d.portId = static_cast<std::uint32_t>(toInt(t[2], ctx));
            d.cfgPath = resolve(t.back());
            int legs = static_cast<int>(triples / 12);
            for (int l = 0; l < legs; l++) {
                std::array<NiAddr, kChannelCount> leg;
                for (int c = 0; c < kChannelCount; c++) {
                    std::size_t b = 3 + l * 12 + c * 3;
                    leg[c] = {toInt(t[b], ctx), toInt(t[b + 1], ctx), toSlot(t[b + 2], ctx)};
                }
                d.legs.push_back(leg);
            }
            if (mr->deviceByPort.count(d.portId))
                throw std::runtime_error(ctx + ": duplicate device port id");
            mr->deviceByPort[d.portId] = static_cast<int>(mr->devices.size());
            mr->devices.push_back(d);
        } else {
            throw std::runtime_error(ctx + ": unknown manyring key '" + k + "'");
        }
    }
    if (mr->ringCnt <= 0) throw std::runtime_error(manyringPath + ": ring_cnt missing");
    if (mr->hRingCnt < 0 || mr->hRingCnt > mr->ringCnt)
        throw std::runtime_error(manyringPath + ": bad Hring_cnt");

    // Rings.
    const std::string common = (cfgDir / "Network_parameter_common.csv").string();
    mr->rings.resize(mr->ringCnt);
    for (int r = 0; r < mr->ringCnt; r++) {
        const std::string base = (cfgDir / ("Network_parameter" + std::to_string(r) + ".csv")).string();
        for (int c = 0; c < kChannelCount; c++)
            mr->rings[r][c] = RingParams::load(common, base, kChannelSuffix[c]);
        for (int c = 1; c < kChannelCount; c++)
            if (mr->rings[r][c].csNum != mr->rings[r][0].csNum)
                throw std::runtime_error(base + ": CS_NUM differs between channels");
    }

    // Validate attachments and make sure no NI slot is used twice.
    std::map<std::pair<int, NiAddr>, std::string> used;
    auto claim = [&](int ch, const NiAddr &a, const std::string &who) {
        if (a.ring < 0 || a.ring >= mr->ringCnt || a.cs < 0 || a.cs >= mr->rings[a.ring][ch].csNum)
            throw std::runtime_error(manyringPath + ": " + who + " attaches outside the topology");
        auto k2 = std::make_pair(ch, a);
        if (used.count(k2)) {
            if (strictNiSlots)
                throw std::runtime_error(manyringPath + ": " + who + " and " + used[k2] + " share an NI slot");
        } else {
            used[k2] = who;
        }
    };
    for (auto &d : mr->devices) {
        for (auto &leg : d.legs)
            for (int c = 0; c < kChannelCount; c++) claim(c, leg[c], d.kind + " " + std::to_string(d.portId));
        auto cfg = mr->portConfig(d.cfgPath);
        for (int c = 0; c < kChannelCount; c++)
            if ((*cfg)[static_cast<Channel>(c)].haSpecialRouting) {
                mr->specialHaPorts.push_back(d.portId);
                break;
            }
    }
    for (std::size_t i = 0; i < mr->connectPoints.size(); i++) {
        auto &cp = mr->connectPoints[i];
        for (int c = 0; c < kChannelCount; c++) {
            claim(c, cp.a, "ConnectPoint#" + std::to_string(i));
            claim(c, cp.b, "ConnectPoint#" + std::to_string(i));
        }
        mr->portConfig(cp.cfgA);
        mr->portConfig(cp.cfgB);
    }

    // Ring graph (reference: self 1, connected 2) and equal-cost next rings.
    const int R = mr->ringCnt;
    mr->connectRing.assign(R, std::vector<std::vector<RouteNode>>(R));
    std::vector<std::vector<int>> g(R, std::vector<int>(R, kInf));
    for (int i = 0; i < R; i++) g[i][i] = 1;
    for (auto &cp : mr->connectPoints) {
        g[cp.a.ring][cp.b.ring] = g[cp.b.ring][cp.a.ring] = 2;
        // Arrival nodes keep dir unset; same-CS departures read the slot.
        RouteNode na{cp.a.ring, cp.a.cs, cp.a.slot, kDirUnset};
        RouteNode nb{cp.b.ring, cp.b.cs, cp.b.slot, kDirUnset};
        mr->connectRing[cp.a.ring][cp.b.ring].push_back(na);
        mr->connectRing[cp.b.ring][cp.a.ring].push_back(nb);
        mr->connectPeer[cp.a] = nb;
        mr->connectPeer[cp.b] = na;
    }
    mr->ringDist = g;
    mr->ringNext.assign(R, std::vector<std::vector<int>>(R));
    for (int i = 0; i < R; i++)
        for (int j = 0; j < R; j++) mr->ringNext[i][j] = {j};
    auto &D = mr->ringDist;
    for (int k2 = 0; k2 < R; k2++)
        for (int i = 0; i < R; i++)
            for (int j = 0; j < R; j++) {
                if (D[i][k2] >= kInf || D[k2][j] >= kInf) continue;
                int v = D[i][k2] + D[k2][j];
                if (v < D[i][j]) {
                    D[i][j] = v;
                    mr->ringNext[i][j] = mr->ringNext[i][k2];
                } else if (v == D[i][j]) {
                    for (int s : mr->ringNext[i][k2])
                        if (std::find(mr->ringNext[i][j].begin(), mr->ringNext[i][j].end(), s) ==
                            mr->ringNext[i][j].end())
                            mr->ringNext[i][j].push_back(s);
                }
            }
    for (int r : mr->swapMainRings)
        if (r < 0 || r >= R) throw std::runtime_error(manyringPath + ": swapMainRing out of range");
    return mr;
}

const DeviceAttach *MultiRing::device(std::uint32_t port) const {
    auto it = deviceByPort.find(port);
    return it == deviceByPort.end() ? nullptr : &devices[it->second];
}

DeviceKind MultiRing::kindOf(std::uint32_t port) const {
    auto *d = device(port);
    return d ? d->deviceKind : DeviceKind::Generic;
}

bool MultiRing::isSwapMainRing(int r) const {
    return std::find(swapMainRings.begin(), swapMainRings.end(), r) != swapMainRings.end();
}

int MultiRing::totalCs() const {
    int n = 0;
    for (auto &r : rings) n += r[0].csNum;
    return n;
}

int MultiRing::deviceNiCount() const {
    int n = 0;
    for (auto &d : devices) n += static_cast<int>(d.legs.size());
    return n;
}

std::vector<RouteNode> MultiRing::nodesOf(std::uint32_t port, Channel ch) const {
    std::vector<RouteNode> out;
    auto *d = device(port);
    if (!d) return out;
    for (auto &leg : d->legs) {
        const NiAddr &a = leg[fabric::idx(ch)];
        out.push_back({a.ring, a.cs, a.slot, kDirUnset});
    }
    return out;
}

int MultiRing::distOfRingToPort(int ringId, std::uint32_t port) const {
    int best = kInf;
    for (auto &n : nodesOf(port, Channel::REQ)) best = std::min(best, ringDist[ringId][n.ring]);
    return best;
}

// ------------------------------------------------------------------ routes

void MultiRing::gen0Hop(Channel ch, RouteNode s, RouteNode t, Route &r) const {
    const RingParams &p = rp(s.ring, ch);
    r.reachable = true;
    s.dir = s.cs == t.cs ? leavingPort(t.slot) : p.routeDir[s.cs][t.cs];
    r.paths.push_back({s, t});
    const auto len = static_cast<std::uint32_t>(p.dist[s.cs][t.cs]);
    if (r.priDist.empty() || len < r.priDist[r.selectId]) r.selectId = static_cast<int>(r.priDist.size());
    r.priDist.push_back(len);
    r.secDist.push_back(0xffff);
}

void MultiRing::gen1Hop(Channel ch, RouteNode s, RouteNode t, Route &r) const {
    const auto &cps = connectRing[s.ring][t.ring];
    if (cps.empty()) return;
    r.reachable = true;
    const RingParams &sp = rp(s.ring, ch), &dp = rp(t.ring, ch);
    for (const RouteNode &cpS : cps) {
        RouteNode src = s, cs = cpS, cd = connectPeer.at({cpS.ring, cpS.cs, cpS.slot});
        src.dir = src.cs == cs.cs ? leavingPort(cs.slot) : sp.routeDir[src.cs][cs.cs];
        cd.dir = cd.cs == t.cs ? leavingPort(t.slot) : dp.routeDir[cd.cs][t.cs];
        r.paths.push_back({src, cs, cd, t});
        const auto a = static_cast<std::uint32_t>(sp.dist[src.cs][cs.cs]);
        const auto b = static_cast<std::uint32_t>(dp.dist[cd.cs][t.cs]);
        std::uint32_t pri = 0xffff, sec = 0xffff;
        switch (routingStrategy1Hop) {
        case 0: pri = a; sec = b; break;
        case 1: pri = b; sec = a; break;
        case 2: pri = a + b; break;
        case 3: if (isH(s.ring)) { pri = a; sec = b; } else { pri = b; sec = a; } break;
        case 4: if (isV(s.ring)) { pri = a; sec = b; } else { pri = b; sec = a; } break;
        }
        if (r.priDist.empty() || pri < r.priDist[r.selectId] ||
            (pri == r.priDist[r.selectId] && sec < r.secDist[r.selectId]))
            r.selectId = static_cast<int>(r.priDist.size());
        r.priDist.push_back(pri);
        r.secDist.push_back(sec);
    }
}

void MultiRing::gen2Hop(Channel ch, std::uint32_t srcId, std::uint32_t tgtId, RouteNode s, RouteNode t,
                        Route &r) const {
    int mappedMid = -1;
    if (twoHopPolicy == TwoHopPolicy::DV200) {
        // Reference generate2HopRouter: only selected device pairs may cross
        // two V rings, and HA / STARS traffic is pinned to one H ring.
        DeviceKind a = kindOf(srcId), b = kindOf(tgtId);
        auto pair = [&](DeviceKind x, DeviceKind y) { return (a == x && b == y) || (a == y && b == x); };
        bool allowed = pair(DeviceKind::HA, DeviceKind::D2D) || pair(DeviceKind::STARS, DeviceKind::HA) ||
                       pair(DeviceKind::SDMAM, DeviceKind::HA) || pair(DeviceKind::STARS, DeviceKind::D2D) ||
                       pair(DeviceKind::SDMAM, DeviceKind::D2D) || pair(DeviceKind::STARS, DeviceKind::D2U) ||
                       pair(DeviceKind::SDMAM, DeviceKind::D2U) || pair(DeviceKind::IO3D, DeviceKind::D2D) ||
                       pair(DeviceKind::IO3D, DeviceKind::HA) || pair(DeviceKind::HA, DeviceKind::D2U) ||
                       pair(DeviceKind::IO3D, DeviceKind::D2U) || pair(DeviceKind::D2D, DeviceKind::D2U);
        if (!allowed) return;
        if (a == DeviceKind::HA || b == DeviceKind::HA) {
            static const int g0[] = {11, 8, 7, 4, 3, 0};
            static const int g1[] = {10, 9, 6, 5, 2, 1};
            std::uint32_t haPort = a == DeviceKind::HA ? srcId : tgtId;
            int vring = a == DeviceKind::HA ? s.ring : t.ring;
            int id = static_cast<int>(((haPort & 0xffff) - 0x200) % 6);
            mappedMid = ((vring < 20 && vring % 2 == 0) || (vring >= 20 && vring % 2 == 1)) ? g0[id] : g1[id];
        }
        // STARS/SDMAM overwrites an HA mapping, matching generate2HopRouter.
        if (starsFamily(a)) mappedMid = 8 + s.ring % 2;
        else if (starsFamily(b)) mappedMid = 8 + t.ring % 2;
    }
    const RingParams &sp = rp(s.ring, ch), &dp = rp(t.ring, ch);
    for (int mid = 0; mid < ringCnt; mid++) {
        if (mid == s.ring || mid == t.ring) continue;
        if (twoHopPolicy == TwoHopPolicy::DV200 && !isH(mid)) continue;
        if (connectRing[s.ring][mid].empty() || connectRing[mid][t.ring].empty()) continue;
        if (mappedMid >= 0 && mappedMid != mid) continue;
        r.reachable = true;
        const RingParams &hp = rp(mid, ch);
        for (const RouteNode &v1 : connectRing[s.ring][mid]) {
            RouteNode h1 = connectPeer.at({v1.ring, v1.cs, v1.slot});
            for (const RouteNode &h2c : connectRing[mid][t.ring]) {
                RouteNode src = s, cv1 = v1, ch1 = h1, ch2 = h2c;
                RouteNode cv2 = connectPeer.at({h2c.ring, h2c.cs, h2c.slot});
                src.dir = src.cs == cv1.cs ? leavingPort(cv1.slot) : sp.routeDir[src.cs][cv1.cs];
                ch1.dir = ch1.cs == ch2.cs ? leavingPort(ch2.slot) : hp.routeDir[ch1.cs][ch2.cs];
                cv2.dir = cv2.cs == t.cs ? leavingPort(t.slot) : dp.routeDir[cv2.cs][t.cs];
                r.paths.push_back({src, cv1, ch1, ch2, cv2, t});
                std::uint32_t pri, sec;
                if (routingStrategy2Hop == 0) {
                    pri = static_cast<std::uint32_t>(sp.dist[src.cs][cv1.cs]) +
                          static_cast<std::uint32_t>(dp.dist[cv2.cs][t.cs]);
                    sec = static_cast<std::uint32_t>(hp.dist[ch1.cs][ch2.cs]);
                } else {
                    pri = static_cast<std::uint32_t>(sp.dist[src.cs][cv1.cs]) +
                          static_cast<std::uint32_t>(hp.dist[ch1.cs][ch2.cs]) +
                          static_cast<std::uint32_t>(dp.dist[cv2.cs][t.cs]);
                    sec = 0xffff;
                }
                if (r.priDist.empty() || pri < r.priDist[r.selectId] ||
                    (pri == r.priDist[r.selectId] && sec < r.secDist[r.selectId]))
                    r.selectId = static_cast<int>(r.priDist.size());
                r.priDist.push_back(pri);
                r.secDist.push_back(sec);
            }
        }
    }
}

void MultiRing::genVringDetour(Channel ch, std::uint32_t srcId, std::uint32_t tgtId, RouteNode s, RouteNode t,
                               Route &r) const {
    if (twoHopPolicy != TwoHopPolicy::DV200 || ringCnt < 28) return;
    if (s.ring == t.ring || s.ring < 12 || s.ring >= 28 || t.ring < 12 || t.ring >= 28) return;
    // Reference TMultiRing::generateVringDetourRouter: adjacent V-rings in the
    // same group (12<->14, 13<->15, 16<->18, ..., 25<->27), HA<->D2D or 3DIO<->D2D.
    static constexpr std::uint8_t kVringGroup[16] = {
        0, 1, 0, 1, 2, 3, 2, 3, // rings 12..19
        4, 5, 4, 5, 6, 7, 6, 7  // rings 20..27
    };
    if (kVringGroup[s.ring - 12] != kVringGroup[t.ring - 12]) return;
    const DeviceKind sk = kindOf(srcId), tk = kindOf(tgtId);
    const bool fwd = (tk == DeviceKind::D2D) && (sk == DeviceKind::HA || sk == DeviceKind::IO3D);
    const bool bwd = (sk == DeviceKind::D2D) && (tk == DeviceKind::HA || tk == DeviceKind::IO3D);
    if (!fwd && !bwd) return;

    const bool grp0 = (s.ring < 20 && s.ring % 2 == 0) || (s.ring >= 20 && s.ring % 2 == 1);
    const int mappedH = fwd ? (grp0 ? 8 : 9) : (grp0 ? 11 : 10);
    if (mappedH >= ringCnt || connectRing[s.ring][mappedH].empty() || connectRing[mappedH][t.ring].empty()) return;

    const RingParams &sp = rp(s.ring, ch), &dp = rp(t.ring, ch), &hp = rp(mappedH, ch);
    const auto &con1List = connectRing[s.ring][mappedH];
    const auto &con2List = connectRing[mappedH][t.ring];

    RouteNode con1V, con1H, con2H, con2V;
    bool found1 = false, found2 = false;
    if (fwd) {
        int bestV = kInf;
        for (const RouteNode &v : con1List) {
            int d = sp.dist[s.cs][v.cs];
            if (d < bestV) {
                bestV = d;
                con1V = v;
                con1H = connectPeer.at({v.ring, v.cs, v.slot});
                found1 = true;
            }
        }
    } else {
        // ESL walks with `cur == csNum ? 0 : cur + 1` on rings < 20, so one
        // iteration inspects a CS id that does not exist before wrapping.
        const int csNum = sp.csNum;
        int curCs = s.cs;
        for (int step = 0; step < csNum && !found1; step++) {
            for (const RouteNode &v : con1List) {
                if (v.cs == curCs) {
                    con1V = v;
                    con1H = connectPeer.at({v.ring, v.cs, v.slot});
                    found1 = true;
                    break;
                }
            }
            if (found1) break;
            if (s.ring < 20) curCs = (curCs == csNum) ? 0 : curCs + 1;
            else curCs = (curCs == 0) ? csNum - 1 : curCs - 1;
        }
    }
    if (!found1) return;

    int bestH = kInf;
    for (const RouteNode &h : con2List) {
        int d = hp.dist[con1H.cs][h.cs];
        if (d < bestH) {
            bestH = d;
            con2H = h;
            con2V = connectPeer.at({h.ring, h.cs, h.slot});
            found2 = true;
        }
    }
    if (!found2) return;

    RouteNode src = s;
    src.dir = src.cs == con1V.cs ? leavingPort(con1V.slot) : sp.routeDir[src.cs][con1V.cs];
    con1H.dir = con1H.cs == con2H.cs ? leavingPort(con2H.slot) : hp.routeDir[con1H.cs][con2H.cs];
    con2V.dir = con2V.cs == t.cs ? leavingPort(t.slot) : dp.routeDir[con2V.cs][t.cs];

    r.reachable = true;
    r.paths.push_back({src, con1V, con1H, con2H, con2V, t});
    // pri is only the last segment; the path is not a selectId candidate.
    r.priDist.push_back(static_cast<std::uint32_t>(dp.dist[con2V.cs][t.cs]));
    r.secDist.push_back(std::numeric_limits<std::uint32_t>::max());
    r.vringDetourIdx = static_cast<int>(r.paths.size()) - 1;
}

void MultiRing::addPairRoutes(Channel ch, std::uint32_t srcId, std::uint32_t tgtId, Route &r) const {
    for (const RouteNode &s : nodesOf(srcId, ch))
        for (const RouteNode &t : nodesOf(tgtId, ch)) {
            if (twoHopPolicy == TwoHopPolicy::DV200) {
                // ESL pickSrcRouteDst: 0-hop, H<->V 1-hop, V->H->V 2-hop.
                // Different H rings get no route.
                if (s.ring == t.ring) gen0Hop(ch, s, t, r);
                else if ((isH(s.ring) && isV(t.ring)) || (isV(s.ring) && isH(t.ring))) gen1Hop(ch, s, t, r);
                else if (isV(s.ring) && isV(t.ring)) {
                    gen2Hop(ch, srcId, tgtId, s, t, r);
                    genVringDetour(ch, srcId, tgtId, s, t, r);
                }
            } else if (s.ring == t.ring) {
                gen0Hop(ch, s, t, r);
            } else if (!connectRing[s.ring][t.ring].empty()) {
                gen1Hop(ch, s, t, r);
            } else {
                gen2Hop(ch, srcId, tgtId, s, t, r);
                if (isV(s.ring) && isV(t.ring)) genVringDetour(ch, srcId, tgtId, s, t, r);
            }
        }
}

void MultiRing::buildRoute(Channel ch, std::uint32_t src, std::uint32_t tgt, Route &r) const {
    addPairRoutes(ch, src, tgt, r);
    // portIdGroup: a target that belongs to a group can be served by any
    // member (reference mrgSameGrpRte), unless the source is in the group.
    auto g = groupOfPort.find(tgt);
    auto gs = groupOfPort.find(src);
    if (g != groupOfPort.end() && !(gs != groupOfPort.end() && gs->second == g->second)) {
        for (std::uint32_t other : groups.at(g->second)) {
            if (other == tgt) continue;
            Route extra;
            addPairRoutes(ch, src, other, extra);
            if (!extra.reachable) continue;
            if (!r.reachable) {
                r = extra;
                continue;
            }
            for (std::size_t i = 0; i < extra.paths.size(); i++) {
                r.paths.push_back(extra.paths[i]);
                r.priDist.push_back(extra.priDist[i]);
                r.secDist.push_back(extra.secDist[i]);
            }
            // Appending keeps selectId and vringDetourIdx. A whole-router
            // copy (the unreachable branch above) brings both across.
        }
    }
    // SpecialRoute overrides computed routes (ESL TMultiRing.cpp:654-666).
    const auto &smap = specialRoutes[fabric::idx(ch)];
    auto sit = smap.find(key(src, tgt));
    if (sit != smap.end()) r = sit->second;
}

const Route &MultiRing::route(Channel ch, std::uint32_t src, std::uint32_t tgt) const {
    auto &cache = routeCache_[fabric::idx(ch)];
    auto it = cache.find(key(src, tgt));
    if (it != cache.end()) return it->second;
    Route r;
    if (device(src) && device(tgt)) buildRoute(ch, src, tgt, r);
    return cache.emplace(key(src, tgt), std::move(r)).first->second;
}

void MultiRing::thisRingTgt(Channel ch, int ringId, int cs, std::uint32_t port, std::uint64_t &tgtCs,
                            std::uint64_t &tgtPort, int &dir) const {
    // ESL getThisRingTgt keeps a 0xff / 0xffff sentinel. A same-ring hop whose
    // weight is >= 256 does not win the direction and does not stop the search,
    // so the cross-ring ConnectPoints are OR-ed in as well. `dir` is only
    // written when a candidate beats the sentinel; otherwise the caller's value
    // stays (ESL passes the flit outport, or an uninitialized local at an RBRG).
    tgtCs = tgtPort = 0;
    std::vector<std::uint32_t> targets;
    auto g = groupOfPort.find(port);
    if (g != groupOfPort.end()) {
        for (auto p : groups.at(g->second))
            if (device(p)) targets.push_back(p);
    } else {
        targets.push_back(port);
    }
    const RingParams &p = rp(ringId, ch);
    std::uint32_t firstDistance = 0xff;
    for (auto t : targets)
        for (auto &n : nodesOf(t, ch))
            if (n.ring == ringId) {
                const auto hop = static_cast<std::uint32_t>(p.dist[cs][n.cs]);
                if (firstDistance > hop) {
                    firstDistance = hop;
                    dir = p.routeDir[cs][n.cs];
                }
                tgtCs |= 1ull << n.cs;
                if (n.slot == DOWN) tgtPort |= 1ull << n.cs;
            }
    if (firstDistance != 0xff) return;

    int dmin = kInf;
    std::vector<int> tgtRings;
    for (auto t : targets)
        for (auto &n : nodesOf(t, ch)) {
            int d = ringDist[ringId][n.ring];
            if (d < dmin) {
                dmin = d;
                tgtRings = {n.ring};
            } else if (d == dmin && d < kInf) {
                tgtRings.push_back(n.ring);
            }
        }
    ASSERT(!tgtRings.empty(), "no ring path from ring " << ringId << " to port " << port);
    std::uint32_t distance = 0xffff;
    for (int tr : tgtRings)
        for (int next : ringNext[ringId][tr])
            for (auto &cp : connectRing[ringId][next]) {
                const auto hop = static_cast<std::uint32_t>(p.dist[cs][cp.cs]);
                if (hop < distance) {
                    distance = hop;
                    dir = p.routeDir[cs][cp.cs];
                }
                tgtCs |= 1ull << cp.cs;
                if (cp.slot == DOWN) tgtPort |= 1ull << cp.cs;
            }
}

void MultiRing::goSwapMainRingCs(Channel ch, int ringId, int cs, std::uint64_t &tgtCs,
                                 std::uint64_t &tgtPort, int &dir) const {
    tgtCs = tgtPort = 0;
    const RingParams &p = rp(ringId, ch);
    // Same 0xff sentinel as ESL getGoSwapMainRingCs: hops >= 256 never win `dir`.
    std::uint32_t firstDistance = 0xff;
    for (int mr : swapMainRings) {
        if (ringDist[ringId][mr] != 2) continue;
        for (auto &cp : connectRing[ringId][mr]) {
            const auto hop = static_cast<std::uint32_t>(p.dist[cs][cp.cs]);
            if (firstDistance > hop) {
                firstDistance = hop;
                dir = p.routeDir[cs][cp.cs];
            }
            tgtCs |= 1ull << cp.cs;
            if (cp.slot == DOWN) tgtPort |= 1ull << cp.cs;
        }
    }
}

bool MultiRing::portOnRing(std::uint32_t port, int ringId) const {
    for (const RouteNode &n : nodesOf(port, Channel::REQ))
        if (n.ring == ringId) return true;
    return false;
}

void MultiRing::compileAll(Channel ch) const {
    for (const DeviceAttach &s : devices)
        for (const DeviceAttach &d : devices) (void)route(ch, s.portId, d.portId);
}

void MultiRing::dumpRoutes(Channel ch, std::ostream &out) const {
    compileAll(ch);
    for (const DeviceAttach &s : devices) {
        for (const DeviceAttach &d : devices) {
            const Route &r = route(ch, s.portId, d.portId);
            if (!r.reachable) continue;
            out << "src: 0x" << std::hex << s.portId << ", dst: 0x" << d.portId << std::dec
                << ", router: <reachable=1,select=" << r.selectId;
            for (const auto &path : r.paths) {
                out << ",path=[";
                for (const RouteNode &n : path) {
                    const unsigned dir = n.dir < 0 ? 4294967295u : static_cast<unsigned>(n.dir);
                    out << "<ring=" << n.ring << ",cs=" << n.cs << ",port=" << (n.slot == UP ? 2 : 3)
                        << ",dir=" << dir << ">";
                }
                out << "]";
            }
            out << ">\n";
        }
    }
}

} // namespace ring
