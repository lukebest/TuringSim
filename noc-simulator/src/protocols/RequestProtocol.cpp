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
      sim(*_ownerArb), gen(gen), repeat(repeat),
      metrics(1, g, resultsDirectory, getName()) {}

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
            metrics.totalPackets++;
        }

    for (auto pid : sim.deliveredLastCycle) {
        pureDelivered++;
        metrics.deliveredPackets++;

        PacketInfo pinfo;
        pinfo.source = sim.packets[pid].source;
        pinfo.deflections = sim.deflections[pid];
        pinfo.networkLatency = sim.deliveryCycle[pid] - sim.injectionCycle[pid];
        pinfo.packetLatency = sim.deliveryCycle[pid] - sim.generationCycle[pid];
        pinfo.injectionDelay = sim.injectionCycle[pid] - sim.generationCycle[pid];
        metrics.addPacket(pinfo);
    }

    sim.step();

    metrics.totalCycles++;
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

        { // heatmap info
            for (int pid : sim.activePackets) {
                int nid = sim.currentNode[pid];
                int neigh = 0;
                for (auto x : sim.g.adjacencyList[nid])
                    neigh += x != -1;
                metrics.nodeUsage[nid] += ((double)1) / neigh;

                int dir = utils::opposite(sim.packets[pid].previousDirection);
                metrics.edgeUsage[0][nid][dir]++;
            }
        }

        if (metrics.animationBeginning <= currentCycle &&
            currentCycle <= metrics.animationEnd) {
            for (auto pid : sim.activePackets)
                metrics.animationStream
                    << pid << ' ' << sim.packets[pid].source << ' '
                    << sim.packets[pid].destination << ' ' << 0 << ' '
                    << sim.currentNode[pid] << std::endl;
            metrics.animationStream << "!!!" << std::endl;
        }
        if (currentCycle == metrics.animationEnd)
            metrics.animationStream.close();
    }

    ASSERT(pureDelivered == pureGenerated,
           "Packets generated and delivered "
           "mismatch! Some packet was dropped!");
}
