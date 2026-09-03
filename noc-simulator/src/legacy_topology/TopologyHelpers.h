#ifndef TOPOLOGY_HELPERS_H
#define TOPOLOGY_HELPERS_H

#include "Graph.h"
#include "Traffic.h"
#include <memory>
#include <string>
#include <vector>

/// Identifies which topology type to use.
enum class TopologyKind {
    WithUTurn = 0,
    WithoutUTurn = 1,
    Mesh2D = 2,
    UTurnWithExtraLinks = 3,
    Mesh2DLike = 4,
    Mesh2DEx = 5
};

/// Describes a single topology run (kind + label + optional Mesh2DEx params).
class TopologyRun {
  public:
    TopologyKind kind;
    std::string label;
    int rows = 0;
    int cols = 0;
    int uturns = 0;
    std::string filepath;
    Graph graph;

    TopologyRun(TopologyKind, const std::string &);
    TopologyRun(TopologyKind, const std::string &, int, int, int);

    void initialize(const std::string &);

    /// Generate the topology file for a given run (if it doesn't already
    /// exist).
    void generateTopologyFile();
};

#endif // TOPOLOGY_HELPERS_H
