#include "DijkstraRoutingUpdateWeights.h"
#include "DijkstraRouting.h"
#include "Utils.h"
#include <iostream>

DijkstraRoutingUpdateWeights::DijkstraRoutingUpdateWeights(const Graph &g)
    : DijkstraRouting(g) {

    weights.resize(g.n);
    for (auto &x : weights) {
        x = {0, 0, 0, 0};
    }
}

void DijkstraRoutingUpdateWeights::dfs(int node, utils::Direction takenDir,
                                       int newExtraWeight, int curDepth,
                                       int maxDepth) {
    if (curDepth == maxDepth)
        return;
    if (newExtraWeight == 0)
        return;

    for (auto dir : utils::allDirections) {
        if (takenDir == utils::opposite(dir))
            continue;
        int newNode = g.adjacencyList[node][dir];
        if (newNode == -1)
            continue;

        weights[newNode][utils::opposite(dir)] += newExtraWeight;

        dfs(newNode, dir, newExtraWeight / 3, curDepth + 1, maxDepth);
    }
}

void DijkstraRoutingUpdateWeights::clear() {
    for (auto &vec : weights) {
        for (auto &x : vec) {
            x = 0;
        }
    }
}

std::array<int, 4>
DijkstraRoutingUpdateWeights::getPreferences(const Packet &packet,
                                             int node) const {
    auto options = DijkstraRouting::getPreferences(packet, node);
    for (auto dir : utils::allDirections) {
        if (g.adjacencyList[node][dir] != packet.destination) {
            options[dir] =
                std::min(utils::INF, options[dir] + weights[node][dir]);
        }
    }
    return options;
}
