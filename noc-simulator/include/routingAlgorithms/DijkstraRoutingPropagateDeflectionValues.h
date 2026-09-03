#ifndef DIJKSTRA_ROUTING_PROPAGATE_DEFLECTION_VALUES_H
#define DIJKSTRA_ROUTING_PROPAGATE_DEFLECTION_VALUES_H

#include "DijkstraRoutingUpdateWeights.h"
#include "Utils.h"
#include <string>

class DijkstraRoutingPropagateDeflectionValues
    : public DijkstraRoutingUpdateWeights {
  public:
    int maxDepth;
    DijkstraRoutingPropagateDeflectionValues(const Graph &g, int maxDepth)
        : DijkstraRoutingUpdateWeights(g), maxDepth(maxDepth){};

    ~DijkstraRoutingPropagateDeflectionValues() override = default;

    std::string getName() const override {
        return "DijkstraRoutingPropagateDeflectionValues" +
               std::to_string(maxDepth);
    }

    void updateWeights(int node, utils::PropagationInfo propInfo) override {
        dfs(node, utils::None, propInfo.deflectionValue, 0, maxDepth);
    };
};

#endif
