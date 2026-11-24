#include "Mesh.h"
#include "Utils.h"
#include <string>

Mesh::Mesh(int maxX_, int maxY_, bool striped) : Graph() {
    maxX = maxX_ - 1;
    maxY = maxY_ - 1;
    n = (maxX + 1) * (maxY + 1);

    name = "Mesh" + std::to_string(maxX + 1) + "x" + std::to_string(maxY + 1);

    coordinates.resize(n, {-1, -1});
    nodeType.resize(n);
    ejectionLatency.resize(n);
    injectionPorts.resize(n);
    ejectionPorts.resize(n);
    adjacencyList.resize(n, {-1, -1, -1, -1});
    linkLatency.resize(n, {0, 0, 0, 0});
    areConnected.resize(n);
    for (auto &row : areConnected) {
        row.resize(n);
    }

    auto getId = [&](int x, int y) { return y * (maxX + 1) + x; };

    // Packets are delivered the cycle they reach their destination.
    nodeDefaults.ejectionLatency = 0;

    for (int x = 0; x <= maxX; x++) {
        for (int y = 0; y <= maxY; y++) {

            int id = getId(x, y);

            int diag = (x - y) % 3;
            diag += 3;
            diag %= 3;
            NodeRecord node = nodeDefaults;
            node.id = id;
            node.x = x;
            node.y = y;
            node.role = !striped || diag == 1 ? utils::MeshCore : utils::MeshMC;
            addNode(node);
        }
    }

    LinkRecord link = linkDefaults;
    for (int x = 0; x < maxX; x++) {
        for (int y = 0; y <= maxY; y++) {
            int id = getId(x, y);
            int nid = getId(x + 1, y);
            link.from = id, link.to = nid, link.direction = utils::South;
            addLink(link);
            link.from = nid, link.to = id, link.direction = utils::North;
            addLink(link);
        }
    }

    for (int x = 0; x <= maxX; x++) {
        for (int y = 0; y < maxY; y++) {
            int id = getId(x, y);
            int nid = getId(x, y + 1);
            link.from = id, link.to = nid, link.direction = utils::East;
            addLink(link);
            link.from = nid, link.to = id, link.direction = utils::West;
            addLink(link);
        }
    }
}
