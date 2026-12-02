#ifndef RING_POLICIES_GRANT_H
#define RING_POLICIES_GRANT_H

#include <array>
#include <cstdint>

namespace ring {

// Per-destination-die credit window, granted to source rings by a central
// arbiter. A source ring aggregates the demand of all its NIs and sends one
// request per window; the arbiter deducts from the destination's shared
// window and returns credits. A flit may only enter the ring (first hop) with
// a credit for its destination die; the credit returns when the flit reaches
// that die and is ejected. This bounds the end-to-end in-flight flits per
// destination, independent of the number of source rings.
constexpr int kGrantMaxDests = 24;

enum GrantChannelBit : int {
    kGrantChReq = 1,
    kGrantChRsp = 2,
    kGrantChSnp = 4,
    kGrantChDat = 8,
};

// CHI-like REQ opcodes that carry a write (endpoints/Protocol.h).
inline bool grantIsWriteOpcode(std::uint16_t op) {
    return op == 2 || op == 7 || op == 11 || op == 12; // WriteNoSnp, AtomicStore, MakeUnique, WriteNoSnpFull
}

struct GrantConfig {
    bool en = false;
    std::int64_t windowPs = 51200; // request period (20.5 ns @ 2.5 GHz)
    std::int64_t latencyPs = 8000; // request+grant sideband round trip
    int window = 2048;             // outstanding flits per destination die
    int cap = 64;                  // outstanding flits per source ring per destination
    int minWindow = 32;            // adaptive floor
    bool adaptive = false;         // shrink the window on destination pressure
    bool localExempt = true;       // destinations on the source die are not gated
    bool reqWriteOnly = false;     // REQ gating applies to writes only; reads bypass
    int chMask = kGrantChDat | kGrantChReq;
    int dests = 0;                 // number of valid destination dies
};

// Central arbiter: one end-to-end window per destination die, shared by all
// source rings. See policies/Grant.cpp.
class GrantArbiter {
  public:
    void configure(const GrantConfig &c);
    bool enabled() const { return cfg_.en; }
    bool channelEnabled(int ch) const;
    const GrantConfig &config() const { return cfg_; }

    int window(int dst) const;
    int available(int dst) const;

    // Source ring asks for `n` credits towards destination `dst` at tick `now`.
    int request(int dst, int n, std::int64_t now);
    // A flit that consumed a credit has reached destination `dst`.
    void release(int dst);
    // Destination `dst` reported congestion at tick `now` (adaptive mode).
    void pressure(int dst, std::int64_t now);
    // Grow the window back when a destination has been quiet (adaptive mode).
    void relax(int dst, std::int64_t now);

    std::uint64_t granted() const { return granted_; }
    std::uint64_t released() const { return released_; }
    std::uint64_t requests() const { return requests_; }
    std::uint64_t pressured() const { return pressured_; }
    void resetStats();

  private:
    GrantConfig cfg_{};
    std::array<int, kGrantMaxDests> avail_{};
    std::array<int, kGrantMaxDests> win_{};
    std::array<std::int64_t, kGrantMaxDests> lastEvent_{};
    std::uint64_t granted_ = 0, released_ = 0, requests_ = 0, pressured_ = 0;
};

// One process-wide instance, configured before a multi-ring run is built.
GrantArbiter &globalGrantArbiter();

} // namespace ring

#endif
