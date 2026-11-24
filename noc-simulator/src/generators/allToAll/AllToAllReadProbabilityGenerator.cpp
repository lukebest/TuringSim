#include "AllToAllReadProbabilityGenerator.h"
#include "Utils.h"
#include <random>
#include <vector>

AllToAllReadProbabilityGenerator::AllToAllReadProbabilityGenerator(
    int packets, float rate, float rProb, const Graph &g, int seed)
    : packets(packets), rate(rate), rProb(rProb) {

    // Every processing element (Core or MemoryController) is both a source and
    // a possible destination.
    std::vector<int> pes = g.cores;
    pes.insert(pes.end(), g.memoryControllers.begin(),
               g.memoryControllers.end());
    ASSERT(pes.size() >= 2, "All-to-all needs at least two processing elements");

    std::mt19937 rng(seed);

    int generatedPackets = 0;

    for (utils::Cycle cycle = 0;; cycle++) {
        for (int src : pes) {

            if (utils::uniformReal(rng) < rate) {
                int dst;
                do {
                    dst = pes[utils::uniformInt(rng, pes.size())];
                } while (dst == src);

                auto type =
                    utils::uniformReal(rng) < rProb ? RequestType::Read
                                                    : RequestType::Write;

                loadPacket(dst, src, type, cycle);
                generatedPackets++;
            }

            if (generatedPackets == packets)
                return;
        }
    }
}
