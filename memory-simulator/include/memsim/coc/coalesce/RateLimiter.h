#ifndef MEMSIM_COC_COALESCE_RATE_LIMITER_H
#define MEMSIM_COC_COALESCE_RATE_LIMITER_H

#include "fabric/Time.h"

namespace memsim {

// Accumulator-decay limiter of the reference work_phase (doc 4.3): sending
// adds its bytes to the accumulator, every cycle drains `bytesPerCycle`, and
// nothing may be sent while the accumulator is at or above `threshold`. The
// long-run rate is therefore bytesPerCycle, with bursts up to the threshold.
class RateLimiter {
  public:
    RateLimiter(bool enabled, double bytesPerCycle, double threshold)
        : en_(enabled), rate_(bytesPerCycle), threshold_(threshold) {}

    double level(fabric::Cycle c) const;
    bool canSend(fabric::Cycle c) const { return !en_ || level(c) < threshold_; }
    void onSend(double bytes, fabric::Cycle c);
    // First cycle >= c at which canSend() holds.
    fabric::Cycle nextFree(fabric::Cycle c) const;

  private:
    bool en_;
    double rate_, threshold_;
    double level_ = 0;          // accumulator at cycle at_
    fabric::Cycle at_ = 0;
};

} // namespace memsim

#endif
