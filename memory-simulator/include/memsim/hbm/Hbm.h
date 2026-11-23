#ifndef MEMSIM_HBM_HBM_H
#define MEMSIM_HBM_HBM_H

// Placeholder: HBM memory subsystem (docs/external_impl/05_memory_subsystem.md).
//
// DRAM timing behind the HHA: DDR interface (AXI AW/W/B/AR/R), per-channel
// DMC scheduling and the DRAM timing model (reference: HBM_121 LPSystemTop +
// DRAMSim). It speaks to the HomeAgent, not to the NoC.
//
// Not implemented yet. The HomeAgent talks to its DMCs through IDmc
// (memsim/homeagent/DmcIf.h); today a stub with the DMC bus bandwidth and a
// fixed latency stands in for this model.

#endif
