#ifndef RING_NETWORK_INTERFACE_H
#define RING_NETWORK_INTERFACE_H

#include "graphs/ring/Flit.h"
#include "graphs/ring/PortConfig.h"
#include "graphs/ring/policies/Cbusy.h"
#include "graphs/ring/policies/ETag.h"
#include "graphs/ring/policies/FlowCtrl.h"
#include "graphs/ring/policies/Grant.h"
#include "graphs/ring/policies/Swap.h"
#include <array>
#include <deque>
#include <vector>

namespace ring {

class RingNet;
class MultiRing;
struct Mechanisms;

// Ring network interface (reference TNetworkInterfaceBase + TNetworkInterface
// + TNetworkInterfaceRbrg). Input side: share buffer / split buffer(s) ->
// one input head per direction -> highway. Output side: an output buffer the
// device (or the peer ring bridge) drains.
class NetworkInterface {
  public:
    NetworkInterface(RingNet &net, int cs, Slot slot, const PortParams &cfg, DeviceKind kind,
                     std::uint32_t portId, bool isRbrg);

    RingNet &net;
    const int cs;
    const Slot slot;
    const PortParams &cfg;
    const DeviceKind kind;
    const std::uint32_t portId; // device port (0 for RBRG)
    const bool isRbrg;
    bool isGroupPort = false;
    int groupId = -1;
    NetworkInterface *peer = nullptr;            // RBRG partner on the other ring
    std::vector<NetworkInterface *> datPeers;    // same location, DAT sub-networks (RSP cbusy)
    int deviceCredits = 2;                       // device-side free slots (normal NI)

    // ---- per-cycle phases (called by the cross station)
    void preWork(std::int64_t now);
    void work(std::int64_t now, const Mechanisms &m);
    void xferRbrg(std::int64_t now, const Mechanisms &m);

    // ---- input side
    int creditNum() const;        // credits towards the bridge
    int credit(int dir) const;    // credits of one buffer direction
    void pushFlitToIn(Flit *f, std::int64_t now); // from the bridge (routing applied)
    void pushToInBuffer(Flit *f, int dir, std::int64_t now);
    void updateMerge();
    void setCandidate(std::int64_t now);
    Flit *peekCandidate(int hwDir) const;
    void popCandidate(int hwDir, std::int64_t now);
    bool isIntoWay() const { return successIntoway[0] + successIntoway[1] < cfg.maxSplitNum; }
    bool isInjectFailed(int hwDir) const {
        return successIntoway[hwDir] == 0 && peekCandidate(hwDir) != nullptr;
    }
    int inputOccupancy(int dir) const { return inOccu[dir]; }

    // ---- output side
    bool noReservedBuf(int dir) const { return isOutFull || (mergeRR && dir != rrMergeDir); }
    int outBufFree() const;  // free entries not reserved by e-tag
    int outSlotsWithCrd() const;
    void pushFlitToOut(Flit *f, int dir, std::int64_t now, const Mechanisms &m);
    Flit *getFlitFromOut(std::int64_t now, const Mechanisms &m); // normal NI -> device
    const Flit *peekOut(std::int64_t now) const;                    // same readiness, does not pop
    int outOccupancy() const;
    // True when the NI holds no flit and no state that evolves on its own;
    // an all-idle ring network is skipped until something wakes it.
    bool idle() const;

    ReserveState reserve;
    SwapState swap;
    CbusyState cbusy;
    NiFcState fc;

    // ringGrant: first-hop flits queued in this NI, per destination die.
    std::array<std::uint16_t, kGrantMaxDests> grantPending{};
    int grantDemand(int dst) const {
        return (dst >= 0 && dst < kGrantMaxDests) ? static_cast<int>(grantPending[dst]) : 0;
    }
    bool grantCounts(const Flit *f) const;

    std::array<int, 2> successIntoway{{0, 0}};
    std::array<bool, 2> candVld{{false, false}};
    std::array<int, 2> candBufDir{{0, 0}};

    // statistics
    std::uint64_t injected = 0, ejected = 0, ejectFails = 0, injectStallCycles = 0;

  private:
    // input structures
    std::vector<Flit *> shareBuf;
    std::deque<int> shareFree;
    std::array<std::deque<int>, 2> shareUsed;
    std::array<std::deque<Flit *>, 2> split;
    std::array<std::deque<Flit *>, 2> head;
    int shareCrd = 0;
    std::array<int, 2> splitCrd{{0, 0}};
    std::deque<std::int64_t> shareCrdRdy;
    std::array<std::deque<std::int64_t>, 2> splitCrdRdy;
    std::array<int, 2> inOccu{{0, 0}};
    int lastInputDir = 0;
    int directionRR = 0;
    int haSpecialRR = 0, sllcSpecialRR = 0;

    // output structures
    std::deque<Flit *> outBuf;                 // normal NI
    std::array<std::deque<Flit *>, 2> rbrgOut; // RBRG, per next-ring direction
    int rbrgUsed = 0;
    int mergeIn = 0, mergeOut = 0, lastMergeIn = 0, lastMergeOut = 0;
    bool isOutFull = false, mergeRR = false;
    int rrMergeDir = 0;

    void inputBufferFlow(std::int64_t now);
    void candidateArb(int &hwDir, int &bufDir, std::int64_t now);
    void updateInputCredit(std::int64_t now);
    int outBufDepthRaw() const;
    void popFromOut(std::int64_t now, const Mechanisms &m);
    void applyRouteTargets(Flit *f);
    void reinitForNextRing(Flit *f);
    friend class RingNet;
};

} // namespace ring

#endif
