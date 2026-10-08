#include "TornadoGenerator.h"
#include "Utils.h"
#include <random>
#include <vector>

TornadoGenerator::TornadoGenerator(int packets, float rate, const Graph &g,
                                   int seed)
    : packets(packets), rate(rate) {

    // Only meaningful on a regular grid of PEs, i.e. a Mesh or Torus (every node
    // is a MeshCore/MeshMC). This deliberately aborts on the other topologies.
    for (int i = 0; i < g.n; i++)
        ASSERT(g.nodeType[i] == utils::MeshCore ||
                   g.nodeType[i] == utils::MeshMC,
               "Tornado traffic is only defined for Mesh / Torus topologies");

    int sizeX = g.maxX + 1, sizeY = g.maxY + 1;
    int shiftX = (sizeX + 1) / 2 - 1, shiftY = (sizeY + 1) / 2 - 1;

    // With both shifts 0 (each axis has size <= 2) every PE maps to itself, so
    // there is no traffic at all and the generation loop below would never end.
    ASSERT(shiftX > 0 || shiftY > 0,
           "Tornado traffic needs a grid with at least one axis of size >= 3");

    // Coordinate -> id lookup over the full grid.
    std::vector<std::vector<int>> idAt(sizeX, std::vector<int>(sizeY, -1));
    for (int i = 0; i < g.n; i++) {
        auto [x, y] = g.coordinates[i];
        idAt[x][y] = i;
    }

    // Destination of each PE: shifted almost half-way around each ring. A PE
    // mapping to itself (only on a 1-/2-wide axis) carries no traffic (-1).
    std::vector<int> dst(g.n, -1);
    for (int i = 0; i < g.n; i++) {
        auto [x, y] = g.coordinates[i];
        int d = idAt[(x + shiftX) % sizeX][(y + shiftY) % sizeY];
        if (d != i)
            dst[i] = d;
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
