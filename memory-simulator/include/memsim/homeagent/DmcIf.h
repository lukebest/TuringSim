#ifndef MEMSIM_HOMEAGENT_DMC_IF_H
#define MEMSIM_HOMEAGENT_DMC_IF_H

#include "fabric/Kernel.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/homeagent/HaConfig.h"
#include <cstdint>
#include <functional>
#include <memory>

namespace memsim {

// One DMC behind the HHA (m_pDdrInf, p_dmc_cnt_per_pipe per pipeline). The
// HBM model (docs/external_impl/05_memory_subsystem.md) will implement it;
// `done` is called when a read's data is back / a write is accepted.
class IDmc {
  public:
    enum class Op { Read, Write };
    using Done = std::function<void(fabric::Tick)>;
    virtual ~IDmc() = default;
    virtual void issue(Op op, std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) = 0;
    virtual bool busy() const = 0;
};

// PLACEHOLDER until the HBM model exists: one data bus of
// p_dmcDatBusWidthInBit at dmc_frequency shared by reads and writes, accesses
// rounded up to p_dmcBusrtSizeInByte, reads complete dmc_latency_ns after
// their transfer.
std::unique_ptr<IDmc> makeDmcStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr);

} // namespace memsim

#endif
