#ifndef DIJKSTRA_ROUTING_UPDATE_WEIGHTS_H
#define DIJKSTRA_ROUTING_UPDATE_WEIGHTS_H

#include "DijkstraRouting.h"
#include "Utils.h"
#include <string>

class DijkstraRoutingUpdateWeights : public DijkstraRouting {
  public:
    std::vector<std::array<int, 4>> weights;

    DijkstraRoutingUpdateWeights(const Graph &g);

    ~DijkstraRoutingUpdateWeights() override = default;

    std::string getName() const override {
        return "DijkstraRoutingUpdateWeights";
    }

    std::array<int, 4> getPreferences(const Packet &packet,
                                      int node) const override;

    void dfs(int node, utils::Direction dir, int newExtraWeight, int curDepth,
             int maxDepth);

    void clear() override;
};

#endif
