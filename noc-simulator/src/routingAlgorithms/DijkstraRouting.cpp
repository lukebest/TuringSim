#include "DijkstraRouting.h"
#include "Utils.h"
#include <queue>

DijkstraRouting::DijkstraRouting(const Graph &g) : RoutingAlgorithm(g), g(g) {

    distance.resize(g.n);
    for (int y = 0; y < g.n; y++) {
        distance[y].resize(g.n);
        for (int x = 0; x < g.n; x++) {
            distance[y][x] = {
                utils::INF,
                utils::INF,
                utils::INF,
                utils::INF,
            };
        }
    }

    using PQElement = std::tuple<int, int, utils::Direction>;
    std::priority_queue<PQElement, std::vector<PQElement>,
                        std::greater<PQElement>>
        pq;

    std::cerr << "Precomputing Dijkstra" << std::endl;

    // WARNING: it assumes graph is undirected
    for (int validDestIds = 0;
         validDestIds < (int)(g.cores.size() + g.memoryControllers.size());
         validDestIds++) {

        int destination =
            (validDestIds < (int)g.cores.size())
                ? g.cores[validDestIds]
                : g.memoryControllers[validDestIds - g.cores.size()];

        for (auto dir : utils::allDirections) {
            if (g.adjacencyList[destination][dir] == -1)
                continue;
            pq.push({0, destination, dir});
        }

        while (pq.size()) {
            auto [dist, x, xDir] = pq.top();
            pq.pop();

            if (distance[destination][x][xDir] <= dist)
                continue;
            distance[destination][x][xDir] = dist;

            int z = g.adjacencyList[x][xDir];

            for (auto zDir : utils::allDirections) {

                if (g.adjacencyList[z][zDir] == -1)
                    continue;

                if (!isValidMovement(z, zDir, opposite(xDir)))
                    continue;

                // the step crosses the link z -> x
                int newDist = dist + g.linkLatency[z][opposite(xDir)];
                int newX = z;
                auto newDir = zDir;

                if (distance[destination][newX][newDir] > newDist) {
                    pq.push({newDist, newX, newDir});
                }
            }
        }
    }

    pureDistance.resize(g.n);
    for (int x = 0; x < g.n; x++) {
        pureDistance[x].resize(g.n, utils::INF);
    }

    for (int validDestIds = 0;
         validDestIds < (int)(g.cores.size() + g.memoryControllers.size());
         validDestIds++) {

        int y = (validDestIds < (int)g.cores.size())
                    ? g.cores[validDestIds]
                    : g.memoryControllers[validDestIds - g.cores.size()];

        for (int x = 0; x < g.n; x++) {
            if (x == y) {
                pureDistance[x][y] = 0;
            } else {
                for (auto dir : utils::allDirections) {
                    int neigh = g.adjacencyList[x][dir];
                    if (neigh == -1)
                        continue;

                    pureDistance[x][y] = std::min(
                        pureDistance[x][y],
                        g.linkLatency[x][dir] + distance[y][neigh][opposite(dir)]);
                }
            }
        }
    }
}

bool DijkstraRouting::isValidMovement(int node, utils::Direction enter,
                                      utils::Direction exit) const {
    if (enter == utils::None) {
        return true;
    }

    if (enter == exit) {
        return g.canUTurn(node);
    }

    if (g.nodeType[node] == utils::LargeRouterLeft &&
        (enter == utils::North || enter == utils::South)) {
        return exit == utils::opposite(enter);
    }

    if (g.nodeType[node] == utils::LargeRouterRight &&
        (enter == utils::East || enter == utils::West)) {
        return exit == utils::opposite(enter);
    }

    return true;
}

void DijkstraRouting::updateWeights(int, utils::PropagationInfo) {}

void DijkstraRouting::clear() {}

std::array<int, 4> DijkstraRouting::getPreferences(const Packet &packet,
                                                   int node) const {

    std::array<int, 4> preferences{
        utils::INF,
        utils::INF,
        utils::INF,
        utils::INF,
    };

    for (auto dir : utils::allDirections) {
        int neigh = g.adjacencyList[node][dir];

        if (neigh == -1)
            continue;

        if (!isValidMovement(node, utils::opposite(packet.previousDirection),
                             dir))
            continue;

        // Plus the link to neigh beyond its first cycle, so graphs with
        // 1-cycle links keep pure hop counts.
        int rest = distance[packet.destination][neigh][utils::opposite(dir)];
        preferences[dir] =
            rest == utils::INF ? rest : rest + g.linkLatency[node][dir] - 1;
    }
    return preferences;
}
