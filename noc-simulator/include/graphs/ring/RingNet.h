#ifndef RING_RING_NET_H
#define RING_RING_NET_H

#include "graphs/ring/Flit.h"
#include "fabric/FlitTrace.h"
#include "graphs/ring/MultiRing.h"
#include "graphs/ring/NetworkInterface.h"
#include "graphs/ring/policies/LeafTag.h"
#include "graphs/ring/policies/Grant.h"
#include "graphs/ring/policies/Mechanisms.h"
#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace ring {

// Hook used for aic3dioAllTgtEn. `atInject` is true in pushFlitToIn and false
// when an RBRG recomputes the next ring; the two sites assign the masks differently.
using TargetExpander = std::function<void(Flit &, int ring, bool atInject)>;

// Cross station: CC/CW highway slots + up to two NIs (reference
// TCrossStation + TCsHighWay).
struct CrossStation {
    int id = 0;
    std::array<std::deque<Flit *>, kDirs> in; // flits travelling towards this CS
    std::array<Flit *, kDirs> send{{nullptr, nullptr}};
    std::array<NetworkInterface *, kSlots> ni{{nullptr, nullptr}};
    std::array<int, kDirs> outLat{{1, 1}};
    std::array<int, kDirs> neighbour{{-1, -1}}; // cs id; == id at HalfRing ends
    std::array<int, kDirs> localToken{{UP, UP}};
    std::array<bool, kDirs> hasOutputFlit{{false, false}};
    bool haveItag = false;
    bool insertAfterRemove = false;
    int niCount = 0;
    DynLeafTagState leaf;
    std::array<int, kDirs> leafIssued{{0, 0}};

    // Independent NI flow control bypass channels (doc 13 §3.2, §7.3, §7.7).
    std::array<std::deque<FlowCtrlMsg>, kDirs> fcIn;
    std::array<std::optional<FlowCtrlMsg>, kDirs> fcSend;
    std::array<std::deque<FlowCtrlMsg>, kDirs> fcMergeIn;
    std::array<std::optional<FlowCtrlMsg>, kDirs> fcMergeSend;
    std::array<int, kDirs> fcTxRr{{UP, UP}};
    std::array<int, kDirs> fcMergeTxRr{{UP, UP}};

    // statistics
    std::array<std::uint64_t, kDirs> busy{{0, 0}}, validBusy{{0, 0}};
    std::uint64_t itagIssued = 0, itagReplaced = 0, itagCancelled = 0;
};

// One ring for one (channel, sub-channel): the unit of cycle simulation.
class RingNet {
  public:
    RingNet(const MultiRing &mr, int ring, Channel ch, int sub, int die, bool topDie,
            const Mechanisms &mech, FlitPool &pool);

    const MultiRing &mr;
    const RingParams &rp;
    const int ring;
    const Channel channel;
    const int sub;
    const int die;
    const bool topDie;
    const Mechanisms &mech;
    FlitPool &pool;
    TargetExpander expandTargets;
    // True when `dieId` is a top die. Empty outside a multi-die fabric.
    std::function<bool(int dieId)> dieIsTop;
    fabric::FlitTrace *flitTrace = nullptr;
    fabric::Tick currentTick = 0;

    NetworkInterface *addNi(int cs, Slot slot, const PortParams &cfg, DeviceKind kind,
                            std::uint32_t portId, bool isRbrg);
    void finalizeNis(); // after all NIs exist: seeds leaf slots, CS flags

    void evaluate(std::int64_t now);
    void commitHighway(std::int64_t now);
    void commitNis(std::int64_t now); // cbusy windows (read by other nets)

    // ---- queries used by NIs
    CrossStation &cs(int id) { return css_[id]; }
    const CrossStation &cs(int id) const { return css_[id]; }
    int csCount() const { return static_cast<int>(css_.size()); }
    bool isSameDirection(int cs, int flitOut, int out) const {
        return flitOut == out || (isLocalOut(flitOut) && out == rp.circleDirection[cs]);
    }
    bool canSendFlitToLocal(Flit *f, NetworkInterface *ni, int dir, int csId, std::int64_t now);
    bool isHighwayItag(int csId, int dir, int slot) const;
    bool awake() const { return awake_; }
    void wake() { awake_ = true; }
    std::int64_t flitsOnRing() const { return activeFlits_; }

    // ---- ringGrant (per-source-ring aggregate credits, central arbiter)
    bool grantActive() const;
    void grantTick(std::int64_t now);
    bool grantAllowed(const Flit *f) const;
    void grantConsume(Flit *f);
    void grantRelease(Flit *f);

    std::vector<std::unique_ptr<NetworkInterface>> &nis() { return nis_; }
    const std::vector<std::unique_ptr<NetworkInterface>> &nis() const { return nis_; }

    // statistics
    std::uint64_t ejectFailures = 0, ejections = 0, injections = 0;
    std::uint64_t leafSet = 0, leafCleared = 0, l2Marked = 0;
    std::uint64_t uturnSwaps = 0, uturnFlits = 0;
    std::uint64_t grantBlocked = 0, grantInjected = 0;
    std::int64_t staticSlots = 0; // permanent leaf-tag placeholder flits

  private:
    std::vector<CrossStation> css_;
    std::vector<std::unique_ptr<NetworkInterface>> nis_;
    std::int64_t activeFlits_ = 0; // flits on highways / slots (incl. placeholders)
    bool awake_ = true;

    // ringGrant: one aggregate request per window, shared credit pool.
    std::int64_t grantNextReq = 0;
    std::int64_t grantReadyTick = 0;
    bool grantAwait = false;
    std::array<int, kGrantMaxDests> grantVec{};
    std::array<int, kGrantMaxDests> grantCredit{};

    void evaluateCs(CrossStation &c, std::int64_t now);
    static bool canUTurn(const Flit *f);
    void tryUTurn(CrossStation &c);
    bool isTgtCs(Flit *f, CrossStation &c, bool &initTgt);
    void wayToLocal(CrossStation &c, int dir, std::int64_t now);
    void itagProcess(CrossStation &c, int dir, std::int64_t now);
    void localToWay(CrossStation &c, int dir, std::int64_t now);
    bool sendFlitToWay(CrossStation &c, Flit *f, int inport, int dir, std::int64_t now);
    bool wantItag(CrossStation &c, Flit *f, int inport, std::int64_t now) const;
    void markL2Swap(CrossStation &c);
    void updateLeafTag(CrossStation &c, std::int64_t now);
    void arbitrateFc(CrossStation &c, std::int64_t now);
    void releaseFlit(Flit *f);
    friend class NetworkInterface;
};

} // namespace ring

#endif
