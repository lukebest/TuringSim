#ifndef MEMSIM_HOMEAGENT_DMC_IF_H
#define MEMSIM_HOMEAGENT_DMC_IF_H

// The HHA's DMC interface (IDmc) lives in memsim/api/HbmIf.h; the default
// implementation is the HBM model (memsim/hbm/Hbm.h).
#include "fabric/Kernel.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/api/HbmIf.h"
#include "memsim/homeagent/HaConfig.h"
#include <memory>

namespace memsim {

// Simple stand-in (HA param dmc_model=stub): one data bus at the DRAM pin rate
// of the hbm.<key> params (38.4 GB/s per channel) shared by reads and writes,
// accesses rounded up to p_dmcBusrtSizeInByte, reads complete dmc_latency_ns
// after their transfer.
std::unique_ptr<IDmc> makeDmcStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr);

} // namespace memsim

#endif
