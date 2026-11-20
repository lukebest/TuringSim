#include "RateWithFixedPacketsReadProbabilityGenerator.h"
#include "Utils.h"
#include <random>

RateWithFixedPacketsReadProbabilityGenerator::
    RateWithFixedPacketsReadProbabilityGenerator(int packets, float rate,
                                                 float rProb, const Graph &g,
                                                 int seed)
    : packets(packets), rate(rate), rProb(rProb) {

    std::mt19937 rng(seed);

    int generatedPackets = 0;

    std::uniform_real_distribution<float> dist(0, 1);
    ASSERT(!g.memoryControllers.empty(),
           "RateWithFixedPacketsReadProbabilityGenerator needs memory controllers; " + g.getName() + " has none");
    std::uniform_int_distribution<int> random_mc(0, g.memoryControllers.size() -
                                                        1);
    for (utils::Cycle cycle = 0;; cycle++) {
        for (int core : g.cores) {

            float random = dist(rng);
            if (random <= rate) {
                int mcIdx = random_mc(rng);
                auto mc = g.memoryControllers[mcIdx];

                ASSERT(core != mc,
                       "Cores are not supposed to send to themselves");

                auto type =
                    dist(rng) < rProb ? RequestType::Read : RequestType::Write;

                loadPacket(mc, core, type, cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
