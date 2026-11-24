#include "RateWithFixedPacketsGenerator.h"
#include "Utils.h"
#include <random>

RateWithFixedPacketsGenerator::RateWithFixedPacketsGenerator(int packets,
                                                             float rate,
                                                             const Graph &g,
                                                             int seed)
    : packets(packets), rate(rate) {

    std::mt19937 rng(seed);

    int generatedPackets = 0;

    ASSERT(!g.memoryControllers.empty(),
           "RateWithFixedPacketsGenerator needs memory controllers; " + g.getName() + " has none");

    for (utils::Cycle cycle = 0;; cycle++) {
        for (int core : g.cores) {

            if (utils::uniformReal(rng) < rate) {
                int mc = utils::uniformInt(rng, g.memoryControllers.size());

                loadPacket(g.memoryControllers[mc], core, RequestType::Read,
                           cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
