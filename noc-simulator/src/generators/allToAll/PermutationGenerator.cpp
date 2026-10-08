#include "PermutationGenerator.h"
#include "Utils.h"
#include <algorithm>
#include <random>
#include <vector>

PermutationGenerator::PermutationGenerator(int packets, float rate,
                                           const Graph &g, int seed)
    : packets(packets), rate(rate) {

    // All processing elements in one list. The permutation is the cyclic order
    // of a random shuffle: pes[i] always sends to pes[i + 1] (wrapping around).
    // That is a bijection with no fixed point, i.e. a permutation with no
    // self-traffic.
    std::vector<int> pes = g.cores;
    pes.insert(pes.end(), g.memoryControllers.begin(),
               g.memoryControllers.end());
    ASSERT(pes.size() >= 2, "Permutation traffic needs at least two PEs");

    std::mt19937 rng(seed);
    std::shuffle(pes.begin(), pes.end(), rng);

    int m = (int)pes.size();
    int generatedPackets = 0;

    std::uniform_real_distribution<float> dist(0, 1);

    for (utils::Cycle cycle = 0;; cycle++) {
        for (int i = 0; i < m; i++) {

            float random = dist(rng);
            if (random <= rate) {
                loadPacket(pes[(i + 1) % m], pes[i], RequestType::Read, cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
