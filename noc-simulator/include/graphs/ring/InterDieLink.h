#ifndef RING_INTER_DIE_LINK_H
#define RING_INTER_DIE_LINK_H

#include "fabric/Kernel.h"
#include "fabric/Transaction.h"
#include <array>
#include <deque>
#include <string>

namespace ring {

class Bridge;

struct LinkParams {
    double ghz = 2.5;          // 3DIO clock
    int latency = 32;          // pipe 20 + 2 x AFIFO 6 (reference Mux3dio)
    int bytesPerCycle = 32;    // link width
    int depth = 40;            // rx/tx 5 + pipe 20 + AFIFO 15, in 64 B beats
    int beatBytes = 64;
};

// Die-to-die link (3DIO). Two directions, one FIFO per channel each,
// transaction granular: a transaction occupies the link for
// ceil(bytes / bytesPerCycle) cycles (one beat for non-DAT) and arrives
// `latency` cycles after its last beat. Runs in its own clock domain.
class InterDieLink : public fabric::Clocked {
  public:
    InterDieLink(std::string name, const LinkParams &p);
    void attach(fabric::SimKernel &k);
    void setEnd(int side, Bridge *gateway) { ends_[side].push_back(gateway); }

    // Push from gateway on `side` (towards the other side).
    bool canPush(int side, fabric::Channel ch) const;
    void push(int side, fabric::TxnPtr txn, fabric::Tick now);

    void evaluate(fabric::Cycle cycle) override;
    bool idle() const;

    const std::string name;
    const LinkParams params;
    std::array<std::uint64_t, 2> txns{{0, 0}}, beats{{0, 0}};
    std::array<std::uint64_t, 2> busyCycles{{0, 0}};

  private:
    struct Item {
        fabric::Tick readyAt;
        int beats;
        fabric::TxnPtr txn;
    };
    fabric::SimKernel *kernel_ = nullptr;
    fabric::ClockDomain domain_;
    std::array<std::vector<Bridge *>, 2> ends_;
    // q_[dir][ch]: dir 0 = side0 -> side1
    std::array<std::array<std::deque<Item>, fabric::kChannelCount>, 2> q_;
    std::array<std::array<int, fabric::kChannelCount>, 2> occ_{};
    std::array<fabric::Tick, 2> wireFreeAt_{{0, 0}};
    std::array<int, 2> rr_{{0, 0}};
    int beatsFor(const fabric::Transaction &t) const;
};

} // namespace ring

#endif
