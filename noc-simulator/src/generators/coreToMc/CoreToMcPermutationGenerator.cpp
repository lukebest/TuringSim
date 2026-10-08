#include "CoreToMcPermutationGenerator.h"
#include "Utils.h"
#include <algorithm>
#include <random>
#include <vector>

CoreToMcPermutationGenerator::CoreToMcPermutationGenerator(int packets,
                                                           float rate,
                                                           const Graph &g,
                                                           int seed)
    : packets(packets), rate(rate) {

    int nCores = (int)g.cores.size();

    // Shuffle all MCs and hand two to each core: core c owns mcs[2c] and
    // mcs[2c+1], so no MC is shared between cores.
    std::vector<int> mcs = g.memoryControllers;
    ASSERT((int)mcs.size() >= 2 * nCores,
           "CoreToMc permutation needs at least two MCs per core");

    std::mt19937 rng(seed);
    std::shuffle(mcs.begin(), mcs.end(), rng);

    int generatedPackets = 0;
    std::vector<bool> useSecond(nCores, false); // which of the two MCs is next

    std::uniform_real_distribution<float> dist(0, 1);

    for (utils::Cycle cycle = 0;; cycle++) {
        for (int c = 0; c < nCores; c++) {

            float random = dist(rng);
            if (random <= rate) {
                int mc = mcs[2 * c + (useSecond[c] ? 1 : 0)];
                useSecond[c] = !useSecond[c];
                loadPacket(mc, g.cores[c], RequestType::Read, cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
