#ifndef RING_POLICIES_CBUSY_H
#define RING_POLICIES_CBUSY_H

#include "graphs/ring/PortConfig.h"
#include <algorithm>
#include <cstdint>

namespace ring {

// Congestion marking (reference TCsHighWay / TNetworkInterface):
//  * eject cbusy: an ejection failure opens a window of
//    ejectCbusyWindowSize cycles; while it is open the NI reports level 3
//    (bottom die) or 2 (top die) and stamps it on ejected DAT / RSP flits.
//  * buf cbusy: output-buffer occupancy mapped to 1..3 by bufCbusyThd1..3
//    when a flit leaves the NI towards the device.
// Only marks; never throttles.
struct CbusyState {
    std::int64_t windowLeft = 0;
    int level = 0;
    std::uint64_t marks = 0;

    void onEjectFail(const PortParams &p) {
        if (p.ejectCbusyEn) windowLeft = p.ejectCbusyWindowSize;
    }
    void tick(bool topDie) {
        windowLeft = windowLeft > 0 ? windowLeft - 1 : 0;
        level = windowLeft > 0 ? (topDie ? 2 : 3) : 0;
    }
    static int bufLevel(const PortParams &p, double occupancy) {
        if (!p.bufCbusyEn) return 0;
        if (occupancy > p.bufCbusyThd3) return 3;
        if (occupancy > p.bufCbusyThd2) return 2;
        if (occupancy > p.bufCbusyThd1) return 1;
        return 0;
    }
};

inline void raiseCbusy(std::uint8_t &dst, int level) {
    dst = static_cast<std::uint8_t>(std::max<int>(dst, level));
}

} // namespace ring

#endif
