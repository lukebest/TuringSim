#include "TopologyHelpers.h"
#include "TopologyGenerator.h"
#include "Utils.h"

TopologyRun::TopologyRun(TopologyKind kind, const std::string &label)
    : kind(kind), label(label) {}
TopologyRun::TopologyRun(TopologyKind kind, const std::string &label, int rows,
                         int cols, int uturns)
    : kind(kind), label(label), rows(rows), cols(cols), uturns(uturns) {}

void TopologyRun::initialize(const std::string &outputDir) {
    filepath = utils::joinOutputPath(outputDir,
                                     "Generated_Topology_" + label + ".txt");
    generateTopologyFile();

    graph = Graph::loadFromFile(filepath);
}

void TopologyRun::generateTopologyFile() {
    switch (kind) {
    case TopologyKind::Mesh2D:
        Topology::generate2DMeshTopology(filepath, 1);
        break;
    case TopologyKind::UTurnWithExtraLinks:
        Topology::generateTopology(filepath, 1234, 1, 1, 1, true, true);
        break;
    case TopologyKind::Mesh2DLike:
        Topology::generateTopology(filepath, 1234, 1, 1, 1, true, false, true);
        break;
    case TopologyKind::Mesh2DEx:
        Topology::generateMesh2DExTopology(filepath, rows, cols, uturns);
        break;
    case TopologyKind::WithUTurn:
        Topology::generateTopology(filepath, 1234, 1, 1, 1, true);
        break;
    case TopologyKind::WithoutUTurn:
        Topology::generateTopology(filepath, 1234, 1, 1, 1, false);
        break;
    }
}
