#ifndef MEMSIM_INTERLEAVE_DAW_MODES_H
#define MEMSIM_INTERLEAVE_DAW_MODES_H

#include "memsim/api/Interleave.h"
#include "memsim/interleave/InterleaveConfig.h"

namespace memsim {
namespace intlv {

// getV200InterleaveInfo per hha_intlv_mode (doc 3.3 - 3.5). `pa` is already
// linearized and inside the MSD window.

// Mode 4, IPoly 2-level (getV200InterleaveInfoIPoly_level2, doc 3.4):
//   A = pa >> 9; P = IPoly(A low window bits) | A high bits
//   modValue = P (hha_intlv_mod_bits = 0) or the slice above mod_bits
//   asymIdHA = modValue % nWays   (no %3 in 2-level)
//   P LSB fields: {localSymIdHa: localHaBits}{symIdDMC: dmcBits}{symIdBA: 4|5}
//   haId = asymIdHA * 2^localHaBits + localSymIdHa; haPipId = symIdDMC
//   Mapped 188-HA path (port_partition_map / ha_to_partition), group A:
//     local = butterfly(partition % 8), ioPortId = partition < 8 ? 1 : 0
//     group B (daw(pa, topDie) for dies 4,5,6,11,12,13): local ^= 3, port bit flipped
//   Unmapped fallback: ioPortId = partition(haId) & 1
//   cobRingPortIdx = local * 2 + ioPortId
//   cobLocalPipeId = (symIdDMC & 1) | ioPortId << 1 (cob_intlv_vh_seperate)
//   cobLocalBankId = (symIdBA >> 2) & 1
DawResult dawMode4(const InterleaveConfig &c, std::uint64_t pa, int lowBitsOverride = -1);

// Partition -> (local 3DIO 0..7, port 0/1). butterfly(p%8) = [0,7,1,6,2,5,3,4].
// groupB mirrors the link (local ^ 3) and flips the port bit.
struct Top3dioRoute {
    int local = 0;
    int port = 0;
};
inline Top3dioRoute top3dioRoute(int partition, bool groupB) {
    const int p = partition % 8;
    const int butterfly = (p % 2 == 0) ? (p / 2) : (7 - p / 2);
    const bool upper = partition >= 8;
    Top3dioRoute r;
    if (groupB) {
        r.local = butterfly ^ 3;
        r.port = upper ? 1 : 0;
    } else {
        r.local = butterfly;
        r.port = upper ? 0 : 1;
    }
    return r;
}
inline void applyTop3dio(const InterleaveConfig &c, DawResult &d, bool groupB) {
    const Top3dioRoute r = top3dioRoute(d.partitionId, groupB);
    d.cobSuperPipeId = r.local;
    d.ioPortId = r.port;
    d.cobRingPortIdx = r.local * 2 + r.port;
    d.cobLocalPipeId = c.cobVhSeparate ? ((d.symIdDMC & 1) | (r.port << 1)) : (d.symIdBA & 3);
    d.cobLocalBankId = (d.symIdBA >> 2) & 1;
}

// Mode 1, 121 (doc 3.3); the MSD window high bits are taken as 0 and there
// is a single memory die.
DawResult dawMode1(const InterleaveConfig &c, std::uint64_t pa);

// Mode 3, random but stable per 512B block (doc 3.5). TDaw uses rand() into a
// static map (not reproducible across runs); here a seeded hash of the block
// (reproducible, same per-block stability).
DawResult dawMode3(const InterleaveConfig &c, std::uint64_t pa);

} // namespace intlv
} // namespace memsim

#endif
