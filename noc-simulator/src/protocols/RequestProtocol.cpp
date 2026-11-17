#include "RequestProtocol.h"
#include "Arbiter.h"
#include "Metrics.h"
#include "Protocol.h"
#include "RoutingAlgorithm.h"
#include "Simulator.h"
#include "Utils.h"
#include <iostream>

RequestProtocol::RequestProtocol(const Graph &g,
                                 const RoutingAlgorithmCreator &algoc,
                                 const ArbiterCreator &arbc, Generator &gen,
                                 int repeat,
                                 const std::string &resultsDirectory)
    : Protocol(), _ownerAlgo(algoc(g)), _ownerArb(arbc(*_ownerAlgo)),
      sim(*_ownerArb), gen(gen), repeat(repeat), metrics(sim.metrics) {
    metrics.resultsDirectory = resultsDirectory;
    metrics.protName = getName();
}

void RequestProtocol::generatePacket(int destination, int source) {
    // WARNING: assumes no faults
    int nNeighbors = 0;
    for (auto dir : utils::allDirections)
        nNeighbors += sim.g.adjacencyList[source][dir] != -1;
    metrics.nodeUsage[source] += 1.0 / nNeighbors;

    sim.generatePacket(destination, source);
}

void RequestProtocol::step() {

    if (currentCycle < gen.generationLimit)
        for (auto [destination, node, type] :
             gen.toGenerateAtCycle[sim.currentCycle]) {
            // type is ignored: every packet is a plain request.
            generatePacket(destination, node);
            pureGenerated++;
        }

    pureDelivered += sim.deliveredLastCycle.size();

    sim.step();

    currentCycle++;
}

void RequestProtocol::run() {

    while (currentCycle < gen.generationLimit ||
           pureDelivered != pureGenerated) {

        if (currentCycle && currentCycle % 10000 == 0) {
            std::cerr << "AT CYCLE " << currentCycle << " : generated "
                      << sim.generatedPackets << ", injected "
                      << sim.injectedPackets << ", delivered "
                      << sim.deliveredPacketsCount << " ("
                      << sim.generatedPackets - sim.injectedPackets
                      << " in queue, " << sim.activePackets.size()
                      << " in the network)" << std::endl;
        }

        step();
    }

    ASSERT(pureDelivered == pureGenerated,
           "Packets generated and delivered "
           "mismatch! Some packet was dropped!");
}
