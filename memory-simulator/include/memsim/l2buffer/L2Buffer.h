#ifndef MEMSIM_L2BUFFER_L2_BUFFER_H
#define MEMSIM_L2BUFFER_L2_BUFFER_H

// Placeholder: L2Buffer (docs/external_impl/07_l2buffer.md).
//
// On AI_BOTTOM_DIE every HHA owns one L2Buffer through a direct link. It is
// the physical data store of the HHA's L2: it executes the reads / writes /
// SNPs the HHA sends it and knows nothing about coherence state (tag,
// directory and snoop decisions stay in the HomeAgent).
//
// Not implemented yet. The future model will be a fabric::Endpoint bound to
// the HHA's direct link and created through a factory in memsim/api/, like
// the COC (memsim/api/CocNodeIf.h).

#endif
