#include "BitReversalGenerator.h"
#include "Utils.h"
#include <random>
#include <vector>

BitReversalGenerator::BitReversalGenerator(int packets, float rate,
                                           const Graph &g, int seed)
    : packets(packets), rate(rate) {

    // Only meaningful on a regular grid of PEs, i.e. a Mesh or Torus (every node
    // is a MeshCore/MeshMC). This deliberately aborts on the other topologies.
    for (int i = 0; i < g.n; i++)
        ASSERT(g.nodeType[i] == utils::MeshCore ||
                   g.nodeType[i] == utils::MeshMC,
               "Bit-reversal traffic is only defined for Mesh / Torus "
               "topologies");

    int bits = 0;
    while ((1 << bits) < g.n)
        bits++; // smallest width that holds every id

    // Destination of each PE: its id with the `bits` address bits reversed.
    // Palindromic ids map to themselves, and (when the node count is not a power
    // of two) ids whose reversal falls outside [0, n) have no partner; both
    // carry no traffic (-1).
    std::vector<int> dst(g.n, -1);
    for (int i = 0; i < g.n; i++) {
        int r = 0;
        for (int k = 0; k < bits; k++)
            if (i & (1 << k))
                r |= 1 << (bits - 1 - k);
        if (r != i && r < g.n)
            dst[i] = r;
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
