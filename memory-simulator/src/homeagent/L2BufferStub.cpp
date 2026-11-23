#include "memsim/homeagent/L2BufferIf.h"
#include <algorithm>

namespace memsim {

namespace {

using fabric::Cycle;
using fabric::Tick;

class L2BufferStub final : public IL2Buffer {
  public:
    L2BufferStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr)
        : k_(k), ctr_(ctr), period_(fabric::periodFromGHz(cfg.ghz)), lat_(cfg.l2Latency), bus_(cfg.l2BusBytes) {}

    void read(std::uint64_t, std::uint32_t bytes, Tick now, Done done) override {
        ctr_.l2RdBytes += bytes;
        access(rdFree_, bytes, now, std::move(done));
    }
    void write(std::uint64_t, std::uint32_t bytes, Tick now, Done done) override {
        ctr_.l2WrBytes += bytes;
        access(wrFree_, bytes, now, std::move(done));
    }
    bool busy() const override { return outstanding_ > 0; }

  private:
    fabric::SimKernel &k_;
    HaCounters &ctr_;
    Tick period_;
    int lat_;
    std::uint32_t bus_;
    Cycle rdFree_ = 0, wrFree_ = 0;
    int outstanding_ = 0;

    void access(Cycle &freeAt, std::uint32_t bytes, Tick now, Done done) {
        const Cycle xfer = std::max<Cycle>(1, (bytes + bus_ - 1) / bus_);
        const Cycle start = std::max((now + period_ - 1) / period_, freeAt);
        freeAt = start + xfer;
        const Tick at = (start + xfer + lat_) * period_;
        outstanding_++;
        k_.scheduleAt(at, [this, at, done = std::move(done)] {
            outstanding_--;
            if (done) done(at);
        });
    }
};

} // namespace

std::unique_ptr<IL2Buffer> makeL2BufferStub(const HaConfig &cfg, fabric::SimKernel &k, HaCounters &ctr) {
    return std::make_unique<L2BufferStub>(cfg, k, ctr);
}

} // namespace memsim
