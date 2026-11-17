#include "graphs/ring/MultiRing.h"
#include "Utils.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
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

std::uint64_t key(std::uint32_t a, std::uint32_t b) {
    return (static_cast<std::uint64_t>(a) << 32) | b;
}

} // namespace

std::shared_ptr<PortConfig> MultiRing::portConfig(const std::string &path) {
    auto it = portConfigs.find(path);
    if (it != portConfigs.end()) return it->second;
    auto cfg = std::make_shared<PortConfig>(PortConfig::load(path));
    portConfigs[path] = cfg;
    return cfg;
}

std::shared_ptr<MultiRing> MultiRing::load(const std::string &manyringPath, TwoHopPolicy policy) {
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
        } else if (k == "sllcSpecialSecSwap" || k == "SpecialRoute") {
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
        if (used.count(k2))
            throw std::runtime_error(manyringPath + ": " + who + " and " + used[k2] + " share an NI slot");
        used[k2] = who;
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
        RouteNode na{cp.a.ring, cp.a.cs, cp.a.slot, cp.a.slot == UP ? R_UP : R_DOWN};
        RouteNode nb{cp.b.ring, cp.b.cs, cp.b.slot, cp.b.slot == UP ? R_UP : R_DOWN};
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
        out.push_back({a.ring, a.cs, a.slot, a.slot == UP ? R_UP : R_DOWN});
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
    s.dir = s.cs == t.cs ? (t.slot == UP ? R_UP : R_DOWN) : p.routeDir[s.cs][t.cs];
    r.paths.push_back({s, t});
    int len = p.dist[s.cs][t.cs];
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
        src.dir = src.cs == cs.cs ? cs.dir : sp.routeDir[src.cs][cs.cs];
        cd.dir = cd.cs == t.cs ? (t.slot == UP ? R_UP : R_DOWN) : dp.routeDir[cd.cs][t.cs];
        r.paths.push_back({src, cs, cd, t});
        int a = sp.dist[src.cs][cs.cs], b = dp.dist[cd.cs][t.cs];
        int pri = 0xffff, sec = 0xffff;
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
                       pair(DeviceKind::STARS, DeviceKind::D2D) || pair(DeviceKind::STARS, DeviceKind::D2U) ||
                       pair(DeviceKind::IO3D, DeviceKind::D2D) || pair(DeviceKind::IO3D, DeviceKind::HA) ||
                       pair(DeviceKind::HA, DeviceKind::D2U) || pair(DeviceKind::IO3D, DeviceKind::D2U) ||
                       pair(DeviceKind::D2D, DeviceKind::D2U);
        if (!allowed) return;
        if (a == DeviceKind::HA || b == DeviceKind::HA) {
            static const int g0[] = {11, 8, 7, 4, 3, 0};
            static const int g1[] = {10, 9, 6, 5, 2, 1};
            std::uint32_t haPort = a == DeviceKind::HA ? srcId : tgtId;
            int vring = a == DeviceKind::HA ? s.ring : t.ring;
            int id = static_cast<int>(((haPort & 0xffff) - 0x200) % 6);
            mappedMid = ((vring < 20 && vring % 2 == 0) || (vring >= 20 && vring % 2 == 1)) ? g0[id] : g1[id];
        }
        if (a == DeviceKind::STARS) mappedMid = 8 + s.ring % 2;
        else if (b == DeviceKind::STARS) mappedMid = 8 + t.ring % 2;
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
                src.dir = src.cs == cv1.cs ? cv1.dir : sp.routeDir[src.cs][cv1.cs];
                ch1.dir = ch1.cs == ch2.cs ? ch2.dir : hp.routeDir[ch1.cs][ch2.cs];
                cv2.dir = cv2.cs == t.cs ? (t.slot == UP ? R_UP : R_DOWN) : dp.routeDir[cv2.cs][t.cs];
                r.paths.push_back({src, cv1, ch1, ch2, cv2, t});
                int pri, sec;
                if (routingStrategy2Hop == 0) {
                    pri = sp.dist[src.cs][cv1.cs] + dp.dist[cv2.cs][t.cs];
                    sec = hp.dist[ch1.cs][ch2.cs];
                } else {
                    pri = sp.dist[src.cs][cv1.cs] + hp.dist[ch1.cs][ch2.cs] + dp.dist[cv2.cs][t.cs];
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

void MultiRing::addPairRoutes(Channel ch, std::uint32_t srcId, std::uint32_t tgtId, Route &r) const {
    for (const RouteNode &s : nodesOf(srcId, ch))
        for (const RouteNode &t : nodesOf(tgtId, ch)) {
            if (s.ring == t.ring) gen0Hop(ch, s, t, r);
            else if (!connectRing[s.ring][t.ring].empty()) gen1Hop(ch, s, t, r);
            else gen2Hop(ch, srcId, tgtId, s, t, r);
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
        }
    }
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
    int best = kInf;
    for (auto t : targets)
        for (auto &n : nodesOf(t, ch))
            if (n.ring == ringId) {
                if (p.dist[cs][n.cs] < best) {
                    best = p.dist[cs][n.cs];
                    dir = n.cs == cs ? n.dir : p.routeDir[cs][n.cs];
                }
                tgtCs |= 1ull << n.cs;
                if (n.slot == DOWN) tgtPort |= 1ull << n.cs;
            }
    if (best < kInf) return;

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
    best = kInf;
    for (int tr : tgtRings)
        for (int next : ringNext[ringId][tr])
            for (auto &cp : connectRing[ringId][next]) {
                if (p.dist[cs][cp.cs] < best) {
                    best = p.dist[cs][cp.cs];
                    dir = cp.cs == cs ? cp.dir : p.routeDir[cs][cp.cs];
                }
                tgtCs |= 1ull << cp.cs;
                if (cp.slot == DOWN) tgtPort |= 1ull << cp.cs;
            }
}

void MultiRing::goSwapMainRingCs(Channel ch, int ringId, int cs, std::uint64_t &tgtCs,
                                 std::uint64_t &tgtPort, int &dir) const {
    tgtCs = tgtPort = 0;
    const RingParams &p = rp(ringId, ch);
    int best = 0xff;
    for (int mr : swapMainRings) {
        if (ringDist[ringId][mr] != 2) continue;
        for (auto &cp : connectRing[ringId][mr]) {
            if (p.dist[cs][cp.cs] < best) {
                best = p.dist[cs][cp.cs];
                dir = cp.cs == cs ? cp.dir : p.routeDir[cs][cp.cs];
            }
            tgtCs |= 1ull << cp.cs;
            if (cp.slot == DOWN) tgtPort |= 1ull << cp.cs;
        }
    }
}

} // namespace ring
