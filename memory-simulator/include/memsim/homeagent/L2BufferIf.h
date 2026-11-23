#ifndef MEMSIM_HOMEAGENT_L2_BUFFER_IF_H
#define MEMSIM_HOMEAGENT_L2_BUFFER_IF_H

#include "fabric/Kernel.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/homeagent/HaConfig.h"
#include <cstdint>
#include <functional>
#include <memory>

namespace memsim {

// The HHA's view of its L2 data store (L2Buffer over the direct link,
// docs/external_impl/07_l2buffer.md). The HHA decides hit / miss / eviction
// (TagDir); the L2Buffer only moves data. Asynchronous: `done` is called at
// the time the access completes, so a fabric-attached L2Buffer endpoint can
// replace the stub without changing the HHA.
class IL2Buffer {
  public:
    using Done = std::function<void(fabric::Tick)>;
    virtual ~IL2Buffer() = default;
    virtual void read(std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) = 0;
    virtual void write(std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) = 0;
    virtual bool busy() const = 0;
};

// PLACEHOLDER until the L2Buffer model exists: fixed l2_latency plus
// l2_bus_bytes per HHA cycle on independent read / write buses.
std::unique_ptr<IL2Buffer> makeL2BufferStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr);

} // namespace memsim

#endif
