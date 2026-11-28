#ifndef RING_RING_TYPES_H
#define RING_RING_TYPES_H

#include "fabric/Transaction.h"
#include <cstdint>
#include <string>

namespace ring {

using fabric::Channel;
using fabric::kChannelCount;

// Highway directions of a cross station (CC = towards lower position,
// CW = towards higher position in Node_list).
enum Dir : std::uint8_t { CC = 0, CW = 1 };
constexpr int kDirs = 2;
inline Dir opposite(Dir d) { return d == CC ? CW : CC; }
inline const char *dirName(int d) { return d == CC ? "cc" : "cw"; }

// NI slot on a cross station.
enum Slot : std::uint8_t { UP = 0, DOWN = 1 };
constexpr int kSlots = 2;

enum class Topology { FullRing, HalfRing };

// Kind of device behind a ring NI. Only used for policy decisions that the
// reference model makes per device type (e.g. SLLC split-buffer change).
enum class DeviceKind { Generic, AIC, COC, HA, IO3D, D2D, D2U, STARS, SDMAM, RBRG };
DeviceKind deviceKindFromString(const std::string &s);
const char *deviceKindName(DeviceKind k);

// (ring, cs, slot) address of an NI inside one die.
struct NiAddr {
    int ring = -1;
    int cs = -1;
    Slot slot = UP;
    bool operator==(const NiAddr &o) const { return ring == o.ring && cs == o.cs && slot == o.slot; }
    bool operator<(const NiAddr &o) const {
        if (ring != o.ring) return ring < o.ring;
        if (cs != o.cs) return cs < o.cs;
        return slot < o.slot;
    }
};

} // namespace ring

#endif
