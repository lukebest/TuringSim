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

    std::uniform_real_distribution<float> dist(0, 1);
    ASSERT(!g.memoryControllers.empty(),
           "RateWithFixedPacketsGenerator needs memory controllers; " + g.getName() + " has none");
    std::uniform_int_distribution<int> random_mc(0, g.memoryControllers.size() -
                                                        1);

    for (utils::Cycle cycle = 0;; cycle++) {
        for (int core : g.cores) {

            float random = dist(rng);
            if (random <= rate) {
                int mc = random_mc(rng);

                loadPacket(g.memoryControllers[mc], core, RequestType::Read,
                           cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
