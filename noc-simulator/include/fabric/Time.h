#ifndef FABRIC_TIME_H
#define FABRIC_TIME_H

#include <cmath>
#include <cstdint>
#include <string>

namespace fabric {

// Global simulation time in picoseconds. 64 bits cover ~292 years of
// simulated time, far beyond any NoC run.
using Tick = std::int64_t;
// Cycle count inside one clock domain.
using Cycle = std::int64_t;

constexpr Tick kPsPerNs = 1'000;

inline Tick periodFromGHz(double ghz) {
    return static_cast<Tick>(std::llround(1e3 / ghz));
}

inline double ticksToNs(Tick t) { return static_cast<double>(t) / kPsPerNs; }
inline Tick nsToTicks(double ns) {
    return static_cast<Tick>(std::llround(ns * kPsPerNs));
}

// A clock domain is identified by its index inside the SimKernel.
struct ClockDomain {
    int id = -1;
    std::string name;
    Tick period = 0; // picoseconds per cycle
    double ghz() const { return 1e3 / static_cast<double>(period); }
};

} // namespace fabric

#endif
