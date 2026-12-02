#ifndef RING_FLIT_H
#define RING_FLIT_H

#include "fabric/Transaction.h"
#include "graphs/ring/RingTypes.h"
#include <cstdint>
#include <memory>
#include <vector>

namespace ring {

struct Route;

// Output selector stored in a flit (same encoding as RouteDir).
enum Outport : std::uint8_t { O_CC = 0, O_CW = 1, O_UP = 2, O_DOWN = 3 };
inline bool isLocalOut(int o) { return o == O_UP || o == O_DOWN; }

// One flit on a ring network. A flit with txn == nullptr / valid == false is
// a placeholder (i-tag hole, leaf-tag or change-ring slot) that keeps
// circulating so a specific injector can claim it later.
struct Flit {
    fabric::Transaction *txn = nullptr;
    std::uint64_t flitId = 0; // unique per DEV_IN flit when FlitTrace is attached
    std::uint32_t seq = 0, total = 1;
    bool valid = true;

    // ---- routing (reference TNoCRouterInf + NetworkFlit target bits)
    const Route *route = nullptr;
    int routeSelect = 0;
    int routerLevel = 0;
    std::uint32_t localPort = 0; // target port on this die
    bool isGroupTgt = false;
    int groupId = -1;
    std::uint64_t tgtCs = 0, tgtAllCs = 0, tgtPort = 0;
    int outport = O_CC;

    std::int64_t readyTime = 0;
    std::int64_t checkedTime = 0;
    int ejectFailed = 0;
    int looped = 0;
    // ---- U-turn (TCsHighWay.cpp: can_uturn / uturn_times, max 3 swaps)
    bool canUturn = false;
    std::uint8_t uturnTimes = 0;

    // ---- i-tag
    bool senderTagged = false;
    int taggerCs = -1, taggerNi = 0, taggerOutDir = 0;
    bool canCancel = false;
    bool sentTag = false;
    // ---- e-tag
    bool destTagged = false;
    int taggerDestCs = -1;
    // ---- reserved slots / leaf tag
    bool changeRingReserved = false;
    bool staLeaf = false;
    bool dynLeaf = false;
    std::uint32_t slotKinds = 0;   // DeviceKind bitmask that may claim the slot
    bool slotThisDieOnly = false;  // claimable only for die-local targets
    // ---- L2 swap
    bool secSwap = false;
    bool onceSecSwap = false;
    // ---- cbusy (0..3)
    std::uint8_t cbusy = 0;
    // ---- srcfc_dfw (independent of cbusy)
    std::uint8_t dfwLevel = 0;
    std::uint8_t dfwSrc = 0;
    // ---- ringGrant: a transit flit (ring change / inter-die re-injection)
    // does not request a new credit; only the first hop at the source die does.
    bool grantBypass = false;
    // True while this flit holds a ringGrant credit; released on ejection.
    bool grantCharged = false;

    bool isSlotReserved() const { return senderTagged || changeRingReserved || staLeaf || dynLeaf; }
};

inline std::uint32_t kindBit(DeviceKind k) { return 1u << static_cast<int>(k); }

// Reference copyTagStatusToOther: slot ownership and i-tag state move from
// `src` (the slot being replaced) to `dst` (the flit taking the slot).
inline void copyTagStatus(Flit &src, Flit &dst) {
    dst.changeRingReserved = src.changeRingReserved;
    dst.staLeaf = src.staLeaf;
    dst.dynLeaf = src.dynLeaf;
    dst.slotKinds = src.slotKinds;
    dst.slotThisDieOnly = src.slotThisDieOnly;
    src.changeRingReserved = src.staLeaf = src.dynLeaf = false;
    dst.senderTagged = src.senderTagged;
    dst.taggerCs = src.taggerCs;
    dst.taggerOutDir = src.taggerOutDir;
    dst.taggerNi = src.taggerNi;
    dst.canCancel = src.canCancel;
    src.senderTagged = false;
    src.destTagged = false;
}

// Free-list allocator; flits are recycled at a high rate.
class FlitPool {
  public:
    Flit *alloc() {
        if (free_.empty()) {
            blocks_.emplace_back(new Flit[kBlock]);
            for (int i = 0; i < kBlock; i++) free_.push_back(&blocks_.back()[i]);
        }
        Flit *f = free_.back();
        free_.pop_back();
        *f = Flit();
        live_++;
        return f;
    }
    void release(Flit *f) {
        free_.push_back(f);
        live_--;
    }
    std::int64_t live() const { return live_; }

  private:
    static constexpr int kBlock = 4096;
    std::vector<std::unique_ptr<Flit[]>> blocks_;
    std::vector<Flit *> free_;
    std::int64_t live_ = 0;
};

} // namespace ring

#endif
