#ifndef MEMSIM_INTERLEAVE_INTERLEAVE_CONFIG_H
#define MEMSIM_INTERLEAVE_INTERLEAVE_CONFIG_H

#include "memsim/api/MemParams.h"
#include "memsim/interleave/IPoly.h"
#include <cstdint>
#include <vector>

namespace memsim {

// Typed DAW interleave parameters. Keys keep the daw.cfg / TopologyAndIDMap.cfg
// names (docs/external_impl/08_interleaving.md 3.2) and default to the DV200
// reference values. The ipoly_bit_config block is one key per row,
// ipoly_bit_config_<out>=<out>,<bit>,<bit>,... (MemParams has no blocks).
// Lower-case model keys without a daw.cfg counterpart: msd_size_msb (single
// MSD window, linearize = identity; to be confirmed), dmc_per_hha, intlv_seed.
class InterleaveConfig {
  public:
    int intlvLog = 9;                 // interleave_log_size (512B)
    int mode = 4;                     // hha_intlv_mode: 1 (121), 3 (random), 4 (IPoly 2-level); 2 unsupported
    int modBits = 0;                  // hha_intlv_mod_bits
    bool zhuque = true;               // zhuque_en: symIdBA width 4 (else 5)
    bool cobVhSeparate = true;        // cob_intlv_vh_seperate
    int partitionNum = 16;            // HApartitionNum
    int memDieNum = 1;                // mem_die_num: 1 (single bottom die) or 2 (die0 + die7)
    bool usePortPartitionMap = false; // port_partition_map: exact 188-HA ha_id -> partition_id table
    bool ipolyClip = false;           // ipoly_clip: mask IPoly bits >= lowBits instead of throwing
    int msdSizeMsb = 34;              // msd_size_msb: MSD window 2^34 = 16GB (37 = 128GB on DV200)
    std::uint64_t msdWindowBase = 0;  // msd_window_base: base subtracted by addrLinearize (0x8000000000 on DV200)
    int dmcPerHha = 2;                // dmc_per_hha: DMCNum / hhaNum (p_pipelineCnt x p_dmc_cnt_per_pipe)
    std::uint64_t seed = 1;           // intlv_seed (mode 3)
    std::vector<std::vector<int>> ipolyRows; // ipoly_bit_config_0..7

    // Derived from hhaNum (TDaw.cpp:1764-1780): nWays = odd factor, the rest
    // symmetric bits; window low part sizeLsb = sizeMsb - ceil(log2 nWays) + 1.
    int hhaNum = 0, nWays = 1, localHaBits = 0, dmcBits = 1, baBits = 4, sizeLsb = 0;
    intlv::IPoly ipoly{std::vector<std::vector<int>>{}};

    // Bits of A = pa >> intlvLog that take part in the permutation.
    int lowBits() const { return sizeLsb - intlvLog; }

    // Throws std::runtime_error on unknown keys, invalid values or a matrix
    // that does not fit the window (doc 4.3 checks).
    static InterleaveConfig from(const MemParams &p, int hhaNum);
};

} // namespace memsim

#endif
