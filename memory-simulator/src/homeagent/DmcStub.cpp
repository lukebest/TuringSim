#include "memsim/homeagent/DmcIf.h"
#include <algorithm>

namespace memsim {

namespace {

using fabric::Cycle;
using fabric::Tick;

class DmcStub final : public IDmc {
  public:
    DmcStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr)
        : k_(k), ctr_(ctr), period_(fabric::periodFromGHz(cfg.dmcGhz)), lat_(fabric::nsToTicks(cfg.dmcLatencyNs)),
          bus_(cfg.dmcBytesPerCycle()), burst_(cfg.dmcBurstBytes) {}

    void issue(Op op, std::uint64_t, std::uint32_t bytes, Tick now, Done done) override {
        const std::uint32_t moved = std::max<std::uint32_t>(1, (bytes + burst_ - 1) / burst_) * burst_;
        const Cycle xfer = std::max<Cycle>(1, (moved + bus_ - 1) / bus_);
        const Cycle start = std::max((now + period_ - 1) / period_, free_);
        free_ = start + xfer;
        ctr_.dmcBusyCycles += xfer;
        (op == Op::Read ? ctr_.dmcRdBytes : ctr_.dmcWrBytes) += moved;
        const Tick at = (start + xfer) * period_ + (op == Op::Read ? lat_ : 0);
        outstanding_++;
        k_.scheduleAt(at, [this, at, done = std::move(done)] {
            outstanding_--;
            if (done) done(at);
        });
    }
    bool busy() const override { return outstanding_ > 0; }

  private:
    fabric::SimKernel &k_;
    HaCounters &ctr_;
    Tick period_, lat_;
    std::uint32_t bus_, burst_;
    Cycle free_ = 0;
    int outstanding_ = 0;
};

} // namespace

std::unique_ptr<IDmc> makeDmcStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr) {
    return std::make_unique<DmcStub>(cfg, k, ctr);
}

} // namespace memsim
