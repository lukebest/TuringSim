#ifndef RING_POLICIES_FLOW_CTRL_H
#define RING_POLICIES_FLOW_CTRL_H

#include <algorithm>

namespace ring {

// Static injection token bucket enabled by flowCtrl_En / flowCtrl_Static_CS /
// flowCtrl_Static_Rate / flowCtrl_Credit. Tokens refill at rate/128 per
// cycle up to `credit`; an NI may inject only with a whole token unless it is
// in a swap state. The adaptive part of the reference controller (failure
// feedback over a reverse-direction fc network) is not modelled.
struct FlowCtrlState {
    bool enabled = false;
    double tokens = 0;
    double rate = 1;   // tokens per cycle
    double credit = 4; // bucket size
    unsigned long long blocked = 0;

    void configure(int staticRate, int creditCfg) {
        enabled = true;
        rate = std::max(0, staticRate) / 128.0;
        credit = std::max(1, creditCfg);
        tokens = credit;
    }
    void tick() {
        if (enabled) tokens = std::min(credit, tokens + rate);
    }
    bool blocks(bool inSwap) const { return enabled && tokens < 1 && !inSwap; }
    void consume(bool inSwap) {
        if (enabled && !inSwap) tokens -= 1;
    }
};

} // namespace ring

#endif
