#ifndef MEMSIM_HOMEAGENT_HOME_AGENT_H
#define MEMSIM_HOMEAGENT_HOME_AGENT_H

// Placeholder: Home Agent / HHA (docs/external_impl/02_ha_node.md).
//
// The memory-side CHI home node on AI_BOTTOM_DIE: protocol handling of
// REQ/RSP/SNP/DAT, L2 tag / directory, snoop decisions, lock table, merge
// buffer and memory command management towards the DDR interface (HBM).
// Data lives in the L2Buffer, DRAM timing in the HBM model.
//
// Not implemented yet. Until then the HA ports are served by the reference
// memories of noc-simulator (endpoints::FixedLatencyMemory / CycleMemory).
// The future model will be a fabric::Endpoint created through a factory in
// memsim/api/, like the COC (memsim/api/CocNodeIf.h).

#endif
