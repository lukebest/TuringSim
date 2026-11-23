#include "memsim/hbm/Tdm.h"
#include <limits>

namespace memsim {
namespace hbm {

Tdm::Tdm(const HbmConfig &cfg, HbmCounters &ctr, int channels)
    : cfg_(cfg), ctr_(ctr), period_(fabric::periodFromGHz(cfg.dmcGhz)), busy_(static_cast<std::size_t>(channels), 0),
      idleSince_(static_cast<std::size_t>(channels), std::numeric_limits<fabric::Tick>::min() / 2) {}

fabric::Tick Tdm::admit(int ch, fabric::Tick t) {
    const auto i = static_cast<std::size_t>(ch);
    if (cfg_.tdmBypass || busy_[i] > 0 || t - idleSince_[i] < static_cast<fabric::Tick>(cfg_.tdmIdleTh) * period_)
        return t;
    // IDLE: wake up at the channel's slot of the TDM frame.
    const fabric::Cycle frame = cfg_.tdmTh + 1, slot = cfg_.tdmSlot[i % cfg_.tdmSlot.size()];
    const fabric::Cycle c = (t + period_ - 1) / period_;
    const fabric::Cycle wake = c + ((slot - c % frame) % frame + frame) % frame;
    ctr_.tdmWakeups++;
    ctr_.tdmWakeStallCycles += wake - c;
    return wake * period_;
}

void Tdm::outstanding(int ch, int delta, fabric::Tick t) {
    const auto i = static_cast<std::size_t>(ch);
    busy_[i] += delta;
    if (busy_[i] == 0) idleSince_[i] = t;
}

} // namespace hbm
} // namespace memsim
