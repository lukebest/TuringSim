#ifndef MEMSIM_HOMEAGENT_L2_BUFFER_IF_H
#define MEMSIM_HOMEAGENT_L2_BUFFER_IF_H

// The HHA's L2 data store interface (IL2Buffer) lives in memsim/api/L2BufferIf.h;
// the default implementation is memsim/l2buffer/L2Buffer.h.
#include "fabric/Kernel.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/api/L2BufferIf.h"
#include "memsim/homeagent/HaConfig.h"
#include <memory>

namespace memsim {

// Simple stand-in (HA param l2_model=stub): fixed l2_latency plus
// l2_bus_bytes per HHA cycle on independent read / write buses.
std::unique_ptr<IL2Buffer> makeL2BufferStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr);

} // namespace memsim

#endif
