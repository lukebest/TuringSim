#ifndef DIJKSTRA_ROUTING_PROPAGATE_QUEUE_SIZE_H
#define DIJKSTRA_ROUTING_PROPAGATE_QUEUE_SIZE_H

#include "DijkstraRoutingUpdateWeights.h"
#include "Utils.h"
#include <string>

class DijkstraRoutingPropagateQueueSize : public DijkstraRoutingUpdateWeights {
  public:
    int maxDepth;
    DijkstraRoutingPropagateQueueSize(const Graph &g, int maxDepth)
        : DijkstraRoutingUpdateWeights(g), maxDepth(maxDepth){};

    ~DijkstraRoutingPropagateQueueSize() override = default;

    std::string getName() const override {
        return "DijkstraRoutingPropagateQueueSize" + std::to_string(maxDepth);
    }

    void updateWeights(int node, utils::PropagationInfo propInfo) override {
        dfs(node, utils::None, propInfo.injectionQueueSize, 0, maxDepth);
    };
};

#endif
