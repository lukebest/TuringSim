#ifndef GRAPH_H
#define GRAPH_H

#include "Utils.h"
#include <array>
#include <cassert>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Graph;

// A node or link as a topology record describes it; fields left unset by a
// record keep the defaults.
struct NodeRecord {
    int id = -1, x = -1, y = -1;
    std::optional<utils::NodeType> role;
    int ejectionLatency = 1;
    // Packets that can enter / leave the network here per cycle; 0: unlimited.
    int injectionPorts = 0;
    int ejectionPorts = 0;
};

struct LinkRecord {
    int from = -1, to = -1;
    utils::Direction direction = utils::None;
    int latency = 1;
};

using GraphCreator = std::function<std::unique_ptr<Graph>()>;

class Graph {
  public:
    Graph() = default;

    // number of nodes
    int n;
    int maxX, maxY;

    std::vector<std::pair<int, int>> coordinates;
    std::vector<utils::NodeType> nodeType;
    std::vector<int> ejectionLatency;
    std::vector<int> injectionPorts, ejectionPorts;
    std::vector<std::array<int, 4>> adjacencyList;
    std::vector<std::array<int, 4>> linkLatency;
    std::vector<std::vector<int>> areConnected;

    // The topology file's default lines applied to the built-in defaults.
    NodeRecord nodeDefaults;
    LinkRecord linkDefaults;

    std::vector<int> cores, memoryControllers;

    std::string name;

    Graph(const std::string &filepath);

    virtual ~Graph() = default;

    virtual std::string getName() const { return name; }

    // Add a node or link to the sized vectors; throw if it does not fit.
    int addNode(const NodeRecord &node);
    void addLink(const LinkRecord &link);

    void writeToFile(const std::string &resultsDirectory);

    inline bool canUTurn(int x) const {
        return nodeType[x] == utils::NodeType::UTurnRouter ||
               nodeType[x] == utils::NodeType::MeshCore ||
               nodeType[x] == utils::NodeType::MeshMC;
    }
};

#endif // GRAPH_H
