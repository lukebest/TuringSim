#include "TransposeGenerator.h"
#include "Utils.h"
#include <random>
#include <vector>

TransposeGenerator::TransposeGenerator(int packets, float rate, const Graph &g,
                                       int seed)
    : packets(packets), rate(rate) {

    // Only meaningful on a regular grid of PEs, i.e. a Mesh or Torus (every node
    // is a MeshCore/MeshMC). This deliberately aborts on the other topologies.
    for (int i = 0; i < g.n; i++)
        ASSERT(g.nodeType[i] == utils::MeshCore ||
                   g.nodeType[i] == utils::MeshMC,
               "Transpose traffic is only defined for Mesh / Torus topologies");
    ASSERT(g.maxX == g.maxY, "Transpose traffic needs a square grid");

    // Coordinate -> id lookup over the full grid.
    std::vector<std::vector<int>> idAt(g.maxX + 1,
                                       std::vector<int>(g.maxY + 1, -1));
    for (int i = 0; i < g.n; i++) {
        auto [x, y] = g.coordinates[i];
        idAt[x][y] = i;
    }

    // Destination of each PE: the node at (y, x). The diagonal (x == y) maps to
    // itself, so it carries no traffic (-1).
    std::vector<int> dst(g.n, -1);
    for (int i = 0; i < g.n; i++) {
        auto [x, y] = g.coordinates[i];
        if (x != y)
            dst[i] = idAt[y][x];
    }

    std::mt19937 rng(seed);
    int generatedPackets = 0;
    std::uniform_real_distribution<float> dist(0, 1);

    for (utils::Cycle cycle = 0;; cycle++) {
        for (int i = 0; i < g.n; i++) {
            if (dst[i] == -1)
                continue;

            float random = dist(rng);
            if (random <= rate) {
                loadPacket(dst[i], i, RequestType::Read, cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
