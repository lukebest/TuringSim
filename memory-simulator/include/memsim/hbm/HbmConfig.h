#ifndef MEMSIM_HBM_HBM_CONFIG_H
#define MEMSIM_HBM_HBM_CONFIG_H

#include "memsim/api/MemParams.h"
#include <array>
#include <cstdint>

namespace memsim {

// Typed parameters of the TLM HBM model (HBM_121: LPSystemTop + LPINTF +
// DRAMSim). Keys keep the names of parameter_base/public.ini, pi_tdm.ini,
// HBM/hbmsystem.ini and HBM/hbm3_9600M.ini (docs/external_impl/05_memory_subsystem.md
// 3.6) and default to the DV200 values. DRAM timings are DFI cycles (tDFI),
// interface / TDM values DMC cycles (hbm_dmc_clk_frequency). Lower-case keys
// belong to this model only (not given by the doc; HBM3-typical values, to be
// confirmed).
struct HbmConfig {
    // Clocks.
    double dmcGhz = 1.6;               // hbm_dmc_clk_frequency (TopologyAndIDMap.cfg)
    double tDfiNs = 0.834;             // tDFI

    // public.ini
    int intlvLog = 9;                  // INTLV_LOG_SIZE: 512B blocks stay in one row
    bool perfectDmc = false;           // PERFECT_DMC_EN: RL + bus only, no bank timing
    bool zhuque = true;                // ZHUQUE_ENABLE: FR-FCFS (false: FCFS)
    int banks = 48;                    // ZHUQUE_BA_MODE (3 SID x 4 BG x 4 banks)

    // pi_tdm.ini
    bool tdmBypass = false;            // TDM_BYP
    int tdmIdleTh = 16;                // TDM_IDLE_TH: empty this many DMC cycles -> IDLE
    int tdmTh = 159;                   // TDM_TH: frame of TDM_TH + 1 DMC cycles
    std::array<int, 4> tdmSlot{{0, 63, 95, 127}}; // CH0, TDM_IDEL2BUSY_CH1/2/3_TH

    // hbmsystem.ini
    int timeoutRd = 256;               // TIMEOUT_PRI_RD[0] (DMC cycles)
    int timeoutWr = 256;               // TIMEOUT_PRI_WR[0]

    // hbm3_9600M.ini (DFI cycles)
    int jedecBits = 32;                // JEDEC_DATA_BUS_BITS
    int dmcBits = 256;                 // DMC_DATA_BUS_BITS
    int wck2dfi = 4;                   // WCK2DFI_RATIO
    int bl = 8;                        // BL
    int rl = 37, wl = 9;               // RL, WL
    int tCmdPhy = 0, tDatPhy = 0;      // tCMD_PHY, tDAT_PHY (DFI cycles; spec 08: 7, 13; default 0 = legacy)
    double writeAckLatencyNs = 0.0;    // write_ack_latency_ns (ns; spec 08: 20.0; 0 = posted 1 DMC cycle)
    int tRCD = 22, tRPpb = 23;
    int tCCD_S = 1, tCCD_L = 3;
    int tFAW = 12;
    // Model timings (to be confirmed).
    int tRAS = 40, tRRD_S = 2, tRRD_L = 3, tWR = 20, tRTP = 4, tWTR_S = 3, tWTR_L = 7, tRTW = 8;
    // Refresh (AREF_EN / PBR_EN follow the doc's names; values to be confirmed).
    bool aref = true;                  // AREF_EN
    bool pbr = true;                   // PBR_EN: per-bank refresh, round robin
    int tREFI = 4680;                  // 3.9 us
    int tRFC = 420, tRFCpb = 200;
    // Address map and queues (to be confirmed). Queue depths and watermarks
    // are in BL8 bursts.
    std::uint32_t rowBytes = 1024;     // row_bytes
    int banksPerBg = 4;                // banks_per_bg: tCCD_L / tRRD_L / tWTR_L inside a bank group
    int rdQueue = 128, wrQueue = 128;  // rd_queue_depth, wr_queue_depth
    int wrDrainHigh = 96, wrDrainLow = 32; // wr_drain_high, wr_drain_low
    // AXI (TDdrInt) side, DMC cycles.
    std::uint32_t axiBytes = 32;       // axi_bytes_per_cycle (W and R, per direction)
    int ctrlLatency = 4;               // ctrl_latency: AXI -> DMC queue
    // Address de-interleave (docs/external_impl/08_interleaving.md 4.1 step 7):
    // the bank / row map works on the channel-local address, the PA with the
    // interleave over HHAs x channels removed. 1 = none (standalone); the
    // HomeAgent sets it when it runs with the shared Interleaver.
    int deintlvWays = 1;               // deintlv_ways
    bool closePageAp = false;          // close_page_ap: auto-precharge on final burst of open row (RD_AP / WR_AP)

    std::uint32_t burstBytes() const { return static_cast<std::uint32_t>(jedecBits * bl / 8); }
    // Peak data rate of one channel in GB/s.
    double peakGBps() const { return burstBytes() / tDfiNs; }

    // Throws std::runtime_error on unknown keys, invalid values, an unknown
    // DDR_TYPE / DMC_RATE pair, or ECC_MERGE_ENABLE set.
    static HbmConfig from(const MemParams &p);
};

} // namespace memsim

#endif
