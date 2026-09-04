#ifndef ROUTING_ALGORITHM_H
#define ROUTING_ALGORITHM_H

#include "Graph.h"
#include <array>
#include "Packet.h"
#include "Utils.h"
#include <functional>
#include <memory>
#include <string>

class RoutingAlgorithm;

using RoutingAlgorithmCreator =
    std::function<std::unique_ptr<RoutingAlgorithm>(const Graph &)>;

class RoutingAlgorithm {
  public:
    const Graph &g;
    RoutingAlgorithm(const Graph &g) : g(g) {}
    virtual ~RoutingAlgorithm() = default;
    virtual std::string getName() const { return "RoutingAlgorithm"; }
    virtual std::array<int, 4> getPreferences(const Packet &, int) const {
        ASSERT(false, "Calling virtual getPreferences function");
    }
    virtual void updateWeights(int, utils::PropagationInfo) {
        ASSERT(false, "Calling virtual updateWeights function");
    };
    virtual void clear() { ASSERT(false, "Calling virtual clear function"); }
};

#endif
