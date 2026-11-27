#ifndef CORESIM_CORE_CONFIG_H
#define CORESIM_CORE_CONFIG_H

#include "coresim/api/CoreParams.h"
#include <cstdint>
#include <vector>

namespace coresim {

// Typed parameters of the TLM AI Core (defaults: DV200, davidV200_cloud_config.toml).
struct CoreConfig {
    double ghz = 1.5;              // aic_clk
    std::uint32_t frac = 16;       // m/n/k fractal size of the cube
    std::uint32_t cycleRatio = 1;  // cube cycles per frac x frac x frac MMA
    int l1Buffers = 2;             // A+B tile slots in L1 (2 = double buffer)
    int l0abBuffers = 2;           // L0A/L0B ping-pong
    int l0cBuffers = 2;            // L0C ping-pong (one output tile each)
    double mte1BytesPerCycle = 256;
    double mte3BytesPerCycle = 256;
    double vecElemsPerCycle = 128;
    std::vector<std::uint32_t> rdBursts{512, 256, 128, 64}; // descending
    std::vector<std::uint32_t> wrBursts{512, 256, 128, 64};
    int readOstd64B = 512;         // brif_ostd_64B
    int robDepth = 720;            // brif_rob_depth (reads in flight)
    int stbDepth = 720;            // bwif_stb_depth (writes in flight)
    int taskOstd = 1;              // task_ostd_num
    int kickLatency = 1;           // core cycles from kickstart to block start
    int bootProbeCycles = 0;       // optional pre-kernel 64B para-fetch time (0 = disabled)
    std::uint64_t bootProbeAddr = 0; // optional pre-kernel para-fetch physical address
    std::uint64_t interleave = 512; // used by the driver for the AddressMap

    // Spec 07 / O11 calibration knobs (defaults preserve legacy behavior).
    int issueIntervalCycles = 0;   // issue_interval_cycles: min AIC cycles between REQs (0 = unlimited)
    int overheadCycles = 0;        // overhead_cycles: fixed per-block overhead in AIC cycles (0 = none)
    enum class PortSelect { Addr, RR };
    PortSelect portSelect = PortSelect::Addr; // port_select: addr | rr

    // cbusy based read throttling (BIF_REV_LIMIT). Waterlines in 64B units,
    // one per cbusy level 0..3.
    bool cbusyEn = false;
    int cbusyWindow = 64;          // cbusy_update_win_num (core cycles)
    std::vector<int> cbusyWaterline{512, 384, 256, 128};
    bool cbusyMostEn = true;       // cbusy_rd_ostd_most_en
    std::vector<int> cbusyMostStep{128, 88, 88, 164};

    // Throws std::runtime_error on unknown keys or invalid values.
    static CoreConfig from(const CoreParams &p);
};

} // namespace coresim

#endif
