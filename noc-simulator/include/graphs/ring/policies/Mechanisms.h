#ifndef RING_POLICIES_MECHANISMS_H
#define RING_POLICIES_MECHANISMS_H

#include <cstdint>
#include <string>

namespace ring {

// Global on/off switches for the ring mechanisms. A mechanism is active only
// if its switch is on AND the port / ring configuration enables it, so the
// defaults reproduce the configuration files exactly. Switching everything
// off gives the plain bufferless ring (inject / pass / eject / RBRG only).
struct Mechanisms {
    bool itag = true;     // injection starvation tag      (policies/ITag.h)
    bool etag = true;     // ejection slot reservation     (policies/ETag.h)
    bool l1Swap = true;   // NI-level cc/cw swap           (policies/Swap.h)
    bool l2Swap = true;   // main-ring detour              (policies/Swap.h)
    bool cbusy = true;    // congestion marking            (policies/Cbusy.h)
    bool leafTag = true;    // static / dynamic leaf tags    (policies/LeafTag.h)
    bool niFlowCtrl = false; // six-step adaptive NI flow control (policies/FlowCtrl.h; off by default, not enabled by "all")
    bool uturn = true;      // UturnConnect CC/CW slot swap  (RingNet::tryUTurn)
    bool detour = true;     // V-ring PG SLLC detour         (Bridge / MultiRing)

    static Mechanisms none() {
        Mechanisms m;
        m.itag = m.etag = m.l1Swap = m.l2Swap = m.cbusy = m.leafTag = m.niFlowCtrl = m.uturn = m.detour = false;
        return m;
    }
    // "itag,etag,-l2Swap" style list: names switch on, "-name" switches off,
    // "none" / "all" reset. Throws on unknown names.
    void apply(const std::string &spec);
    std::string str() const;
};

} // namespace ring

#endif
