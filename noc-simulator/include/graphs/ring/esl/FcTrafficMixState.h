#ifndef RING_ESL_FC_TRAFFIC_MIX_STATE_H
#define RING_ESL_FC_TRAFFIC_MIX_STATE_H

namespace totem_v2_chi_ring {

// Chip-wide read/write traffic presence for class-isolation flow control.
// Each die owns a TMultiRing, so this state is shared by the fabric.
struct FcTrafficMixState {
    bool readSeen = false;
    bool writeSeen = false;
    bool readTimeSet = false;
    bool writeTimeSet = false;
    uint64_t firstReadCycle = 0;
    uint64_t firstWriteCycle = 0;
};

} // namespace totem_v2_chi_ring

#endif
