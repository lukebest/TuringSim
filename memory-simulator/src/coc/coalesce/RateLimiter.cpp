#include "memsim/coc/coalesce/RateLimiter.h"
#include <algorithm>
#include <cmath>

namespace memsim {

double RateLimiter::level(fabric::Cycle c) const {
    return std::max(0.0, level_ - rate_ * static_cast<double>(std::max<fabric::Cycle>(0, c - at_)));
}

void RateLimiter::onSend(double bytes, fabric::Cycle c) {
    if (!en_) return;
    level_ = level(c) + bytes;
    at_ = std::max(at_, c);
}

fabric::Cycle RateLimiter::nextFree(fabric::Cycle c) const {
    if (canSend(c)) return c;
    // level_ - rate * (n - at_) < threshold  <=>  n > at_ + (level_ - threshold) / rate
    const auto n = at_ + static_cast<fabric::Cycle>(std::floor((level_ - threshold_) / rate_)) + 1;
    return std::max(c, n);
}

} // namespace memsim
