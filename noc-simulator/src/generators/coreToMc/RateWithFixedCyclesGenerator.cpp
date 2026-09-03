#include "RateWithFixedCyclesGenerator.h"
#include <random>

RateWithFixedCyclesGenerator::RateWithFixedCyclesGenerator(int cycles,
                                                           float rate,
                                                           const Graph &g,
                                                           int seed)
    : cycles(cycles), rate(rate) {

    std::mt19937 rng(seed);

    std::uniform_real_distribution<float> dist(0, 1);
    std::uniform_int_distribution<int> random_mc(0, g.memoryControllers.size() -
                                                        1);

    for (int cycle = 0; cycle < cycles; cycle++) {
        for (int core : g.cores) {
            float random = dist(rng);
            if (random <= rate) {
                int mc = random_mc(rng);

                loadPacket(g.memoryControllers[mc], core, RequestType::Read,
                           cycle);
            }
        }
    }
}
