#ifndef GRAPH_H
#define GRAPH_H

#include "Utils.h"
#include <array>
#include <cassert>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Graph;

using GraphCreator = std::function<std::unique_ptr<Graph>()>;

class Graph {
  public:
    Graph() = default;

    // number of nodes
    int n;
    int maxX, maxY;

    // Whether the coordinate space wraps around on each axis (true only for a
    // Torus). Lets geometric routers (e.g. BestEffortXYRouting) pick the
    // shorter of the two directions along a wrapped axis. Default: no wrap.
    bool wrapsAroundX = false;
    bool wrapsAroundY = false;

    std::vector<std::pair<int, int>> coordinates;
    std::vector<utils::NodeType> nodeType;
    std::vector<int> ejectionLatency;
    std::vector<std::array<int, 4>> adjacencyList;
    std::vector<std::vector<int>> areConnected;

    std::vector<int> cores, memoryControllers;

    std::string name;

    Graph(const std::string &filepath);

    virtual ~Graph() = default;

    virtual std::string getName() const { return name; }

    // `id` is passed as an argument to keep consistency with the topology file
    // generated
    int addNode(int id, int x, int y, utils::NodeType type);

    void writeToFile(const std::string &resultsDirectory);

    inline void addDirectedLink(int x, utils::Direction dir, int y) {
        adjacencyList[x][dir] = y;
        areConnected[x][y] = 1;
    };

    inline bool canUTurn(int x) const {
        return nodeType[x] == utils::NodeType::UTurnRouter ||
               nodeType[x] == utils::NodeType::MeshCore ||
               nodeType[x] == utils::NodeType::MeshMC;
    }
};

#endif // GRAPH_H
