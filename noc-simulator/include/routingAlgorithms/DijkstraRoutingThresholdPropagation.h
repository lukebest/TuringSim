#ifndef DIJKSTRA_ROUTING_THRESHOLD_PROPAGATION_H
#define DIJKSTRA_ROUTING_THRESHOLD_PROPAGATION_H

#include "DijkstraRoutingUpdateWeights.h"
#include "Utils.h"
#include <algorithm>
#include <string>
#include <vector>

class DijkstraRoutingThresholdPropagation
    : public DijkstraRoutingUpdateWeights {
  public:
    std::vector<int> thresholds;
    std::vector<int> previousPosition;
    DijkstraRoutingThresholdPropagation(const Graph &g,
                                        std::vector<int> thresholds)
        : DijkstraRoutingUpdateWeights(g), thresholds(thresholds),
          previousPosition(g.n){};

    ~DijkstraRoutingThresholdPropagation() override = default;

    std::string getName() const override {
        std::string name = "DijkstraRoutingThresholdPropagation";
        for (auto x : thresholds) {
            name += "-" + std::to_string(x);
        }
        return name;
    }

    void dfs(int node, utils::Direction takenDir, int signal, int curDepth,
             int maxDepth) {
        if (curDepth == maxDepth)
            return;

        for (auto dir : utils::allDirections) {
            if (takenDir == utils::opposite(dir))
                continue;
            int newNode = g.adjacencyList[node][dir];
            if (newNode == -1)
                continue;

            auto &w = weights[newNode][utils::opposite(dir)];
            if (signal == 1) {
                if (w == 0)
                    w = 1;
                else if (w * 2 < 2000)
                    w *= 2;
            } else if (signal == 0) {
                w /= 2;
            }

            dfs(newNode, dir, signal, curDepth + 1, maxDepth);
        }
    }

    int iter = 0;
    void clear() override {
        iter++;
        if (iter % 10000 != 0)
            return;

        for (int nid = 0; nid < g.n; nid++) {
            for (auto dir : utils::allDirections) {
                if (g.adjacencyList[nid][dir] == -1)
                    continue;
                std::cerr << previousPosition[nid] << "," << weights[nid][dir]
                          << ' ';
            }
        }
        std::cerr << std::endl;
    };

    void updateWeights(int node, utils::PropagationInfo propInfo) override {

        int newPosition = std::upper_bound(thresholds.begin(), thresholds.end(),
                                           propInfo.injectionQueueSize) -
                          thresholds.begin();
        int &oldPosition = previousPosition[node];

        // WARNING:
        ASSERT(abs(oldPosition - newPosition) <= 1,
               "Program assumes that it's not possible to jump multiple "
               "thresholds at the same time, it jumped from " +
                   std::to_string(oldPosition) + " to " +
                   std::to_string(newPosition));

        if (newPosition > oldPosition) {
            dfs(node, utils::None, 1, 0, oldPosition);
        } else if (newPosition < oldPosition) {
            if (oldPosition != (int)thresholds.size())
                dfs(node, utils::None, 0, 0, oldPosition);
        }
        oldPosition = newPosition;
    };
};

#endif
