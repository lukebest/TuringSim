#ifndef SLLC_CONFIG_H
#define SLLC_CONFIG_H

#include "fabric/Transaction.h"
#include <array>
#include <string>

namespace sllc {

using fabric::Channel;
using fabric::kChannelCount;
using PerChannel = std::array<int, kChannelCount>; // REQ, RSP, SNP, DAT

// parameter_base/sllc_d2d.cfg: lightweight symmetric D2D SLLC link parameters
// taken from docs/NOC_TOPOLOGY.md §9.3 and §9.5 (line 981).
// File format: one `key value` per line, `#` comments, booleans true/false.
struct SllcConfig {
    double phyGhz = 1.8;
    // DAT flit payload size (bytes) sent over the link. Default 64 B (to be
    // confirmed against T3_SLLC; 760-bit DAT PLD carries 64 B payload + CHI
    // header/control).
    int datFlitBytes = 64;
    PerChannel subChannels{{1, 2, 1, 2}};

    // Per (channel, sub) buffer depths on each side (symmetric).
    // rxBuf is also the credit window granted to the local NoC gateway.
    PerChannel rxBuf{{8, 8, 8, 8}};
    PerChannel txBuf{{12, 12, 12, 12}};
    // Remote SIO credit per (channel, sub): caps in-flight pipe + remote tx.
    PerChannel remoteCredit{{64, 64, 64, 68}};

    // Fixed one-way pipeline latency stages (in PHY cycles):
    //   sllc2ring + sllcToSioe + sllcCrossSio + syncLat + sioeSyncLat +
    //   sioeToSllc + decoder + ring2sllc + txBuf
    // Extra 12top stages default to 0 so legacy sllc_d2d.cfg keeps 13 cycles;
    // 12top spec sets 1+1+8+3+3+1+0+1+1 = 19 PHY cycles (05_3dio_sllc.md §3.3).
    int sllcToSioeDelay = 1;
    int sllcCrossSioDelay = 8;
    int sioeToSllcDelay = 1;
    int syncLat = 3;
    int ring2sllcDelay = 0;
    int sllc2ringDelay = 0;
    int sioeSyncLat = 0;
    int decoderDelay = 0;
    int txBufDelay = 0;

    // Bandwidth budget per PHY cycle: laneCnt lanes of txPldBits each, shared
    // by all channels; per-channel flit widths. maxFlitsPerCycle caps the
    // flits a channel packs per PHY cycle (0 = only the bit budget limits).
    int txPldBits = 769;
    int laneCnt = 1;
    PerChannel flitBits{{159, 70, 159, 760}};
    PerChannel maxFlitsPerCycle{{0, 0, 0, 0}};
    bool txPldDatMixEnable = true;
    // txPLD packing policy:
    //   0 = legacy per-flit round-robin (fragments 2-lane DAT pairs under mixed traffic)
    //   1 = whole-flit DAT-pair coalescing + 1-cycle control aging (<= pldBitsPerCycle)
    //   2 = continuous payload-unit stream across PHY cycles (laneCnt > 1 streams with carry
    //       only when a ready flit is budget-blocked; 1-lane links stay whole-flit)
    //   3 = per-lane 769-bit SIO flit with no cross-cycle residual-bit carry and fixed priority
    //       REQ/SNP interleaved RR -> RSP RR -> 152-bit segmented DAT RR (default for laneCnt > 1;
    //       1-lane links remain strictly whole-flit RR)
    int txPldPackMode = 3;

    int pldBitsPerCycle() const { return txPldBits * laneCnt; }

    static SllcConfig load(const std::string &path);
    static SllcConfig parse(const std::string &text, const std::string &origin);
    void validate(const std::string &origin) const;

    int pipelineLatency() const {
        return sllc2ringDelay + sllcToSioeDelay + sllcCrossSioDelay + syncLat + sioeSyncLat +
               sioeToSllcDelay + decoderDelay + ring2sllcDelay + txBufDelay;
    }
    int transitCycles(Channel) const { return pipelineLatency() > 0 ? pipelineLatency() : 1; }
};

} // namespace sllc

#endif
