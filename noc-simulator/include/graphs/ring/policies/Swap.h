#ifndef RING_POLICIES_SWAP_H
#define RING_POLICIES_SWAP_H

#include "graphs/ring/PortConfig.h"
#include <cstdint>

namespace ring {

// L1 / L2 swap state of one NI (reference TNetworkInterfaceBase).
//  L1: NI-level cc/cw redirect. Entered when free output slots (incl. the
//      downstream credit) fall below l1SwapOutBufferThLow, left above ThHigh.
//      While active the NI injects in the fixed swap direction, flips its
//      buffer direction every 2 injected flits, and ejects only when it can
//      inject in the same cycle (insert-after-removal).
//  L2: main-ring detour for l2SwapDuration cycles; flits injected next to the
//      NI get extra targets on the swap main ring.
struct SwapState {
    bool l1 = false;
    bool l1ByIngress = false;
    int l1InputCur = 0;
    std::uint64_t l1InputAll = 0;
    int l1CurrDir = 0; // fixed injection direction while in L1 (2 = none)
    int l1DirRR = 0;   // buffer direction round robin
    bool l2 = false;
    int l2Remain = 0;
    int inputStall = 0;  // consecutive cycles with a blocked candidate
    int outputStall = 0; // cycles since the last successful ejection

    std::uint64_t l1Entries = 0, l2Entries = 0, l1Cycles = 0, l2Cycles = 0;

    void init(const PortParams &p) { l1CurrDir = p.l1SwapDirection; }

    // `outSlots` = free output entries + downstream credit (getOutSlotWithCrd).
    void update(const PortParams &p, int outSlots, bool l1On, bool l2On) {
        if (p.l1SwapEn && l1On) {
            bool enter1 = p.l1SwapEnterByIngress && inputStall >= p.l1SwapIngressTh * 8;
            bool enter2 = p.l1SwapEnterByOutBuffer && outSlots < p.l1SwapOutBufferThLow;
            bool exit1 = !p.l1SwapExitByIngress || !l1ByIngress || l1InputCur >= p.l1SwapIngressTh;
            bool exit2 = outSlots > p.l1SwapOutBufferThHigh;
            if (!l1) {
                if (enter1 || enter2) {
                    l1 = true;
                    l1ByIngress = enter1;
                    l1InputCur = 0;
                    l1Entries++;
                }
            } else if (exit2 && (exit1 || true)) {
                l1 = false;
            }
        }
        if (p.l2SwapEn && l2On) {
            bool enter1 = p.l2SwapEnterByIngress && inputStall >= p.l2SwapInOutTh * 8;
            bool enter2 = p.l2SwapEnterByEgress && outputStall >= p.l2SwapInOutTh * 8;
            if (!l2) {
                if (enter1 || enter2) {
                    l2 = true;
                    l2Remain = p.l2SwapDuration;
                    l2Entries++;
                }
            } else if (--l2Remain <= 0) {
                l2 = false;
            }
        }
        if (l1) l1Cycles++;
        if (l2) l2Cycles++;
    }

    // Bookkeeping when the NI injects one flit.
    void onInject() {
        if (!l1) return;
        l1InputCur++;
        l1InputAll++;
        if (l1InputAll % 2 == 0) l1DirRR ^= 1;
    }
};

} // namespace ring

#endif
