#ifndef MEMSIM_HBM_DDR_INTERFACE_H
#define MEMSIM_HBM_DDR_INTERFACE_H

#include "fabric/Time.h"
#include <algorithm>
#include <cstdint>

namespace memsim {
namespace hbm {

// TDdrInt AXI slave of one channel, at the DMC clock: AR and AW take one
// address per cycle, W and R move axi_bytes_per_cycle per cycle, each
// channel independently (valid / ready handshakes reduced to slot timing).
class DdrInterface {
  public:
    DdrInterface(double dmcGhz, std::uint32_t bytesPerCycle)
        : period_(fabric::periodFromGHz(dmcGhz)), bytes_(bytesPerCycle) {}

    fabric::Tick period() const { return period_; }
    // Address handshake no earlier than t; returns its cycle start.
    fabric::Tick ar(fabric::Tick t) { return slot(arFree_, t, 1); }
    fabric::Tick aw(fabric::Tick t) { return slot(awFree_, t, 1); }
    // Data of `bytes` no earlier than t; returns the end of the transfer.
    fabric::Tick w(fabric::Tick t, std::uint32_t bytes) { return end(wFree_, t, bytes); }
    fabric::Tick r(fabric::Tick t, std::uint32_t bytes) { return end(rFree_, t, bytes); }

  private:
    fabric::Tick period_;
    std::uint32_t bytes_;
    fabric::Tick arFree_ = 0, awFree_ = 0, wFree_ = 0, rFree_ = 0;

    fabric::Tick edge(fabric::Tick t) const { return (t + period_ - 1) / period_ * period_; }
    fabric::Tick slot(fabric::Tick &freeAt, fabric::Tick t, fabric::Tick cycles) {
        const fabric::Tick s = std::max(edge(t), freeAt);
        freeAt = s + cycles * period_;
        return s;
    }
    fabric::Tick end(fabric::Tick &freeAt, fabric::Tick t, std::uint32_t bytes) {
        const auto beats = static_cast<fabric::Tick>(std::max<std::uint32_t>(1, (bytes + bytes_ - 1) / bytes_));
        return slot(freeAt, t, beats) + beats * period_;
    }
};

} // namespace hbm
} // namespace memsim

#endif
