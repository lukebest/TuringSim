#include "RateWithFixedCyclesGenerator.h"
#include "Utils.h"
#include <random>

RateWithFixedCyclesGenerator::RateWithFixedCyclesGenerator(
    utils::Cycle cycles, float rate, const Graph &g, int seed)
    : cycles(cycles), rate(rate) {

    std::mt19937 rng(seed);

    ASSERT(!g.memoryControllers.empty(),
           "RateWithFixedCyclesGenerator needs memory controllers; " + g.getName() + " has none");

    for (utils::Cycle cycle = 0; cycle < cycles; cycle++) {
        for (int core : g.cores) {
            if (utils::uniformReal(rng) < rate) {
                int mc = utils::uniformInt(rng, g.memoryControllers.size());

                loadPacket(g.memoryControllers[mc], core, RequestType::Read,
                           cycle);
            }
        }
    }
}
