#include "Mesh.h"
#include "Utils.h"
#include <string>

Mesh::Mesh(int maxX_, int maxY_) : Graph() {
    maxX = maxX_ - 1;
    maxY = maxY_ - 1;
    n = (maxX + 1) * (maxY + 1);

    name = "Mesh" + std::to_string(maxX + 1) + "x" + std::to_string(maxY + 1);

    coordinates.resize(n);
    nodeType.resize(n);
    ejectionLatency.assign(n, 1);
    adjacencyList.resize(n, {-1, -1, -1, -1});
    areConnected.resize(n);
    for (auto &row : areConnected) {
        row.resize(n);
    }

    auto getId = [&](int x, int y) { return y * (maxX + 1) + x; };

    for (int x = 0; x <= maxX; x++) {
        for (int y = 0; y <= maxY; y++) {

            int id = getId(x, y);

            int diag = (x - y) % 3;
            diag += 3;
            diag %= 3;
            utils::NodeType type = diag == 1 ? utils::MeshCore : utils::MeshMC;

            addNode(id, x, y, type);
        }
    }

    for (int x = 0; x < maxX; x++) {
        for (int y = 0; y <= maxY; y++) {
            int id = getId(x, y);
            int nid = getId(x + 1, y);
            addDirectedLink(id, utils::South, nid);
            addDirectedLink(nid, utils::North, id);
        }
    }

    for (int x = 0; x <= maxX; x++) {
        for (int y = 0; y < maxY; y++) {
            int id = getId(x, y);
            int nid = getId(x, y + 1);
            addDirectedLink(id, utils::East, nid);
            addDirectedLink(nid, utils::West, id);
        }
    }
}
