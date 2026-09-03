#ifndef DIRECTIONAL_ARBITER_H
#define DIRECTIONAL_ARBITER_H

#include "Arbiter.h"
#include "Packet.h"
#include "RoutingAlgorithm.h"

class DirectionalArbiter : public Arbiter {
  public:
    std::string orderS;
    std::vector<int> order;
    std::vector<std::vector<int>> preference;

    DirectionalArbiter(RoutingAlgorithm &algo, const std::string &order);

    ~DirectionalArbiter() override = default;

    inline std::string getName() const override {
        return "DirectionalArbiter" + orderS;
    }

    std::vector<int> arbitrate(const std::vector<Packet> &packetStorage,
                               const std::vector<int> &wrongIndices,
                               int node) const override;
};

#endif
