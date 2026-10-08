#ifndef DIJKSTRA_ROUTING_H
#define DIJKSTRA_ROUTING_H

#include "RoutingAlgorithm.h"
#include "Utils.h"

class DijkstraRouting : public RoutingAlgorithm {
  public:
    const Graph &g;

    // distance[y][x][dir] -> minimum distance of going from node x to y,
    // having entered through dir in x
    std::vector<std::vector<std::vector<int>>> distance;

    // pureDistance[x][y] -> minimum distance of going from node x to node y
    std::vector<std::vector<int>> pureDistance;

    DijkstraRouting(const Graph &g);

    ~DijkstraRouting() override = default;

    bool isValidMovement(int node, utils::Direction enter,
                         utils::Direction exit) const;

    std::string getName() const override { return "DijkstraRouting"; }

    std::array<int, 4> getPreferences(const Packet &packet,
                                      int node) const override;

    void updateWeights(int node, utils::PropagationInfo propInfo) override;

    void clear() override;
};

#endif
