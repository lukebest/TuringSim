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

    ASSERT(!g.memoryControllers.empty(),
           "RateWithFixedPacketsReadProbabilityGenerator needs memory controllers; " + g.getName() + " has none");
    for (utils::Cycle cycle = 0;; cycle++) {
        for (int core : g.cores) {

            if (utils::uniformReal(rng) < rate) {
                int mcIdx = utils::uniformInt(rng, g.memoryControllers.size());
                auto mc = g.memoryControllers[mcIdx];

                ASSERT(core != mc,
                       "Cores are not supposed to send to themselves");

                auto type =
                    utils::uniformReal(rng) < rProb ? RequestType::Read
                                                    : RequestType::Write;

                loadPacket(mc, core, type, cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
