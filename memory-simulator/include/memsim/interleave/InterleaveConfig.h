#ifndef MEMSIM_INTERLEAVE_INTERLEAVE_CONFIG_H
#define MEMSIM_INTERLEAVE_INTERLEAVE_CONFIG_H

#include "memsim/api/MemParams.h"
#include "memsim/interleave/IPoly.h"
#include <cstdint>
#include <vector>

namespace memsim {

struct MsdWindow {
    std::uint64_t base = 0;
    std::uint64_t size = 0;
    int sizeMsb = 34;
    int sizeLsb = 0;
    int lowBits = 0;
};

// Typed DAW interleave parameters. Keys keep the daw.cfg / TopologyAndIDMap.cfg
// names (docs/external_impl/09_interleaving.md) and default to the DV200
// reference values. The ipoly_bit_config block is one key per row,
// ipoly_bit_config_<out>=<out>,<bit>,<bit>,... (MemParams has no blocks).
// Supports either legacy single-window (msd_size_msb + msd_window_base) or
// multi-window MSD (chip_addr_offset + msd_window_cnt + msd_window_base list
// + msd_window_size list), plus optional external 188-HA tables (ha_table_file).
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
    bool top3dioRoute = false;        // top_3dio_route: partition -> 3DIO depends on the source top die
    std::vector<int> top3dioGroupBDies; // top_3dio_group_b_dies: dies that use local^3 and a flipped port bit
    bool ipolyClip = false;           // ipoly_clip: mask IPoly bits >= lowBits instead of throwing
    int cocSetMode = 0;               // coc_set_interleave_mode: 0 (legacy XOR) or 5 (09 §5.3 matrix)
    std::uint64_t chipAddrOffset = 0; // chip_addr_offset: 0 (disabled) or power-of-two mask (0x10000000000)
    int msdSizeMsb = 34;              // msd_size_msb: single-window MSD 2^34 = 16GB (37 = 128GB on DV200)
    std::uint64_t msdWindowBase = 0;  // msd_window_base: single-window base subtracted by addrLinearize
    bool multiWindow = false;         // true when msd_window_cnt / msd_window_size are provided
    std::vector<MsdWindow> msdWindows; // multi-window MSD definitions (matched in order)
    int dmcPerHha = 2;                // dmc_per_hha: DMCNum / hhaNum (p_pipelineCnt x p_dmc_cnt_per_pipe)
    std::uint64_t seed = 1;           // intlv_seed (mode 3)
    std::vector<std::vector<int>> ipolyRows; // ipoly_bit_config_0..7

    // Optional external 188-HA tables loaded from ha_table_file.
    std::string haTableFile;
    std::vector<int> haToPartition;
    std::vector<std::uint32_t> haPortsDie0;
    std::vector<std::uint32_t> haPortsDie1;
    std::vector<std::uint32_t> die7ProxyForDie0Ha;
    std::vector<int> remotePairedHaId;

    // Derived from hhaNum (TDaw.cpp:1764-1780): nWays = odd factor, the rest
    // symmetric bits; window low part sizeLsb = sizeMsb - ceil(log2 nWays) + 1.
    int hhaNum = 0, nWays = 1, localHaBits = 0, dmcBits = 1, baBits = 4, sizeLsb = 0;
    intlv::IPoly ipoly{std::vector<std::vector<int>>{}};

    // Bits of A = pa >> intlvLog that take part in the permutation (window 0 in multi-window mode).
    int lowBits() const { return sizeLsb - intlvLog; }

    // Throws std::runtime_error on unknown keys, invalid values or a matrix
    // that does not fit the window (doc 4.3 checks).
    static InterleaveConfig from(const MemParams &p, int hhaNum);
};

} // namespace memsim

#endif
