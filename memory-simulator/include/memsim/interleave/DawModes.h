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
//   ioPortId = partition(haId) & 1 (stands in for get3DioPortIdxByPartionId)
//   cobLocalPipeId = (symIdDMC & 1) | ioPortId << 1 (cob_intlv_vh_seperate)
//   cobLocalBankId = (symIdBA >> 2) & 1
DawResult dawMode4(const InterleaveConfig &c, std::uint64_t pa, int lowBitsOverride = -1);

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
