#include "graphs/ring/policies/Grant.h"

#include <algorithm>

namespace ring {

void GrantArbiter::configure(const GrantConfig &c) {
    cfg_ = c;
    const int w = std::max(1, cfg_.window);
    win_.fill(w);
    avail_.fill(w);
    if (cfg_.minWindow < 1) cfg_.minWindow = 1;
    resetStats();
}

bool GrantArbiter::channelEnabled(int ch) const {
    return cfg_.en && (cfg_.chMask & (1 << ch)) != 0;
}

int GrantArbiter::window(int dst) const {
    if (dst < 0 || dst >= kGrantMaxDests) return 0;
    return win_[dst];
}

int GrantArbiter::available(int dst) const {
    if (dst < 0 || dst >= kGrantMaxDests) return 0;
    return avail_[dst];
}

int GrantArbiter::request(int dst, int n, std::int64_t now) {
    if (!cfg_.en || dst < 0 || dst >= kGrantMaxDests || n <= 0) return 0;
    relax(dst, now);
    requests_++;
    const int g = std::min({n, avail_[dst], win_[dst]});
    avail_[dst] -= g;
    granted_ += static_cast<std::uint64_t>(g);
    return g;
}

void GrantArbiter::release(int dst) {
    if (!cfg_.en || dst < 0 || dst >= kGrantMaxDests) return;
    if (avail_[dst] < win_[dst]) avail_[dst]++;
    released_++;
}

void GrantArbiter::pressure(int dst, std::int64_t now) {
    if (!cfg_.en || !cfg_.adaptive || dst < 0 || dst >= kGrantMaxDests) return;
    if (now - lastEvent_[dst] < cfg_.windowPs) return;
    lastEvent_[dst] = now;
    win_[dst] = std::max(cfg_.minWindow, win_[dst] * 7 / 8);
    avail_[dst] = std::min(avail_[dst], win_[dst]);
    pressured_++;
}

void GrantArbiter::relax(int dst, std::int64_t now) {
    if (!cfg_.en || !cfg_.adaptive || dst < 0 || dst >= kGrantMaxDests) return;
    if (now - lastEvent_[dst] < 4 * cfg_.windowPs) return;
    lastEvent_[dst] = now;
    if (win_[dst] < cfg_.window) win_[dst] = std::min(cfg_.window, win_[dst] + std::max(1, cfg_.window / 16));
}

void GrantArbiter::resetStats() {
    granted_ = released_ = requests_ = pressured_ = 0;
}

GrantArbiter &globalGrantArbiter() {
    static GrantArbiter arb;
    return arb;
}

} // namespace ring
