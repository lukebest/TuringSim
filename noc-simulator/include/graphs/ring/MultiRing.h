#ifndef RING_MULTI_RING_H
#define RING_MULTI_RING_H

#include "graphs/ring/PortConfig.h"
#include "graphs/ring/Ring.h"
#include "graphs/ring/RingTypes.h"
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace ring {

// Output selector of a route node: CC / CW highway or local UP / DOWN NI.
enum RouteDir : std::uint8_t { R_CC = 0, R_CW = 1, R_UP = 2, R_DOWN = 3 };
// ESL leaves TRouterNode::m_direction uninitialized (printed as 4294967295)
// on nodes that are arrived at rather than departed from.
constexpr int kDirUnset = -1;

struct RouteNode {
    int ring = -1;
    int cs = -1;
    Slot slot = UP;
    int dir = kDirUnset; // direction to take when leaving this node on its ring
};

// All candidate paths between two ports on one die for one channel.
// Path layout (same as the reference TRouter):
//   0-hop: [src, tgt]
//   1-hop: [src, cpSrc, cpDst, tgt]
//   2-hop: [src, cp1V, cp1H, cp2H, cp2V, tgt]
struct Route {
    bool reachable = false;
    std::vector<std::vector<RouteNode>> paths;
    std::vector<std::uint32_t> priDist, secDist;
    int selectId = 0;
    int vringDetourIdx = -1; // index into paths for V-ring PG SLLC detour, or -1
};

// One ConnectDev line: a device and its NI(s). nis[k][ch] is the NI of
// bridge leg k (1x1 -> 1 leg, 1x2 -> 2 legs) for channel ch.
struct DeviceAttach {
    std::string kind;
    DeviceKind deviceKind = DeviceKind::Generic;
    std::uint32_t portId = 0;
    std::vector<std::array<NiAddr, kChannelCount>> legs;
    std::string cfgPath;
};

struct ConnectPointDef {
    NiAddr a, b;
    std::string cfgA, cfgB;
};

enum class TwoHopPolicy { Any, DV200 };

// Static multi-ring topology of one die (the reference TMultiRing without
// timing): rings, devices, ring bridges and routing tables.
class MultiRing {
  public:
    // manyringPath: ".../ring_cfg/manyring.csv". Ring and port files are
    // resolved relative to the directory that contains `ring_cfg/`.
    // strictNiSlots rejects two devices on one (channel, ring, cs, slot). ESL's
    // router still emits a table when a reconstructed export shares a slot;
    // the timing engine keeps the check, the route dump can turn it off.
    static std::shared_ptr<MultiRing> load(const std::string &manyringPath, TwoHopPolicy policy,
                                           bool strictNiSlots = true);

    std::string origin;
    int ringCnt = 0;
    int hRingCnt = 0;
    std::array<int, kChannelCount> subCnt{{1, 1, 1, 1}};
    int routingStrategy1Hop = 1;
    int routingStrategy2Hop = 0;
    std::vector<int> swapMainRings;
    bool aic3dioAllTgtEn = false;
    TwoHopPolicy twoHopPolicy = TwoHopPolicy::Any;

    std::vector<DeviceAttach> devices;
    std::map<std::uint32_t, int> deviceByPort;
    std::map<int, std::vector<std::uint32_t>> groups;  // group id -> ports
    std::map<std::uint32_t, int> groupOfPort;
    std::vector<ConnectPointDef> connectPoints;

    // rings[r][ch]
    std::vector<std::array<RingParams, kChannelCount>> rings;
    // Port configs by resolved path (shared).
    std::map<std::string, std::shared_ptr<PortConfig>> portConfigs;
    std::shared_ptr<PortConfig> portConfig(const std::string &path);
    // Ports whose config enables ha_special_routing on any channel (the
    // targets of sllc_special_routing).
    std::vector<std::uint32_t> specialHaPorts;
    // Per-channel SpecialRoute overrides keyed by (srcPort<<32)|tgtPort.
    std::array<std::unordered_map<std::uint64_t, Route>, kChannelCount> specialRoutes;

    bool isH(int r) const { return r < hRingCnt; }
    bool isV(int r) const { return r >= hRingCnt; }
    const DeviceAttach *device(std::uint32_t port) const;
    DeviceKind kindOf(std::uint32_t port) const;

    // Shortest-path machinery (identical for all channels: every
    // ConnectPoint carries all channels).
    std::vector<std::vector<int>> ringDist;                // hops*2 style weights
    std::vector<std::vector<std::vector<int>>> ringNext;    // equal-cost next rings
    // connectRing[src][dst]: CP endpoints on ring src that lead to ring dst
    std::vector<std::vector<std::vector<RouteNode>>> connectRing;
    // CP endpoint (ring,cs,slot) -> the endpoint on the other ring
    std::map<NiAddr, RouteNode> connectPeer;

    const Route &route(Channel ch, std::uint32_t src, std::uint32_t tgt) const;
    // Fill the per-channel route cache for every device pair.
    void compileAll(Channel ch) const;
    // ESL `{module}_router_<channel>.txt` text. Only reachable routes are written.
    void dumpRoutes(Channel ch, std::ostream &out) const;
    // True when `port` has an attachment on `ring` (ESL isPortConnectToRing).
    bool portOnRing(std::uint32_t port, int ring) const;
    int distOfRingToPort(int ring, std::uint32_t port) const;
    // Target CS set on `ring` for reaching `port` from (ring, cs) (used by
    // adaptive / L2-swap re-routing). dir receives the best direction.
    void thisRingTgt(Channel ch, int ring, int cs, std::uint32_t port, std::uint64_t &tgtCs,
                     std::uint64_t &tgtPort, int &dir) const;
    void goSwapMainRingCs(Channel ch, int ring, int cs, std::uint64_t &tgtCs,
                          std::uint64_t &tgtPort, int &dir) const;
    bool isSwapMainRing(int r) const;

    // Counts used for validation.
    int totalCs() const;
    int deviceNiCount() const;

  private:
    mutable std::array<std::unordered_map<std::uint64_t, Route>, kChannelCount> routeCache_;
    void buildRoute(Channel ch, std::uint32_t src, std::uint32_t tgt, Route &r) const;
    void addPairRoutes(Channel ch, std::uint32_t srcId, std::uint32_t tgtId, Route &r) const;
    void gen0Hop(Channel ch, RouteNode s, RouteNode t, Route &r) const;
    void gen1Hop(Channel ch, RouteNode s, RouteNode t, Route &r) const;
    void gen2Hop(Channel ch, std::uint32_t srcId, std::uint32_t tgtId, RouteNode s, RouteNode t,
                 Route &r) const;
    void genVringDetour(Channel ch, std::uint32_t srcId, std::uint32_t tgtId, RouteNode s, RouteNode t,
                        Route &r) const;
    const RingParams &rp(int ring, Channel ch) const { return rings[ring][fabric::idx(ch)]; }
    std::vector<RouteNode> nodesOf(std::uint32_t port, Channel ch) const;
};

} // namespace ring

#endif
