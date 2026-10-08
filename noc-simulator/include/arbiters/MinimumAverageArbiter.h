#ifndef MINIMUM_AVERAGE_ARBITER_H
#define MINIMUM_AVERAGE_ARBITER_H

#include "Arbiter.h"
#include "Packet.h"
#include "RoutingAlgorithm.h"

class MinimumAverageArbiter : public Arbiter {
  public:
    std::vector<std::array<int, 4>> permutations;
    std::vector<std::array<int, 4>> derangements;
    std::vector<std::array<int, 4>> uTurnPossibilities;

    MinimumAverageArbiter(RoutingAlgorithm &algo);

    ~MinimumAverageArbiter() override = default;

    inline std::string getName() const override {
        return "MinimumAverageArbiter";
    }

    std::vector<int> arbitrate(const std::vector<Packet> &packetStorage,
                               const std::vector<int> &indices,
                               int node) const override;
};

#endif
