#include "ReqRepProtocol.h"
#include "Arbiter.h"
#include "Metrics.h"
#include "Protocol.h"
#include "RoutingAlgorithm.h"
#include "Simulator.h"
#include "Utils.h"
#include <iostream>

ReqRepProtocol::ReqRepProtocol(int nSims, std::vector<int> targetSim,
                               const Graph &g,
                               const RoutingAlgorithmCreator &algoc,
                               const ArbiterCreator &arbc, Generator &gen,
                               int repeat, const std::string &resultsDirectory)
    : Protocol(), nSims(nSims), gen(gen), repeat(repeat), targetSim(targetSim),
      metrics(nSims, g, resultsDirectory) {

    for (int i = 0; i < nSims; i++) {
        _ownersAlgo.push_back(algoc(g));
        _ownersArb.push_back(arbc(*_ownersAlgo[i]));
        sims.emplace_back(*_ownersArb[i]);
    }
    metrics.protName = getName();
}

int ReqRepProtocol::generatePacket(int destination, int source,
                                   PacketType type) {
    // WARNING: assumes no faults
    int nNeighbors = 0;
    for (auto dir : utils::allDirections) {
        nNeighbors += sims[0].g.adjacencyList[source][dir] != -1;
    }
    metrics.nodeUsage[source] += 1.0 / nNeighbors;

    int pid;
    int simId = targetSim[type];
    pid = sims[simId].generatePacket(destination, source);
    pid = pid * nSims + simId;

    validPacketIds.push_back(pid);
    while (pid >= (int)nextInChain.size()) {
        nextInChain.push_back(-1);
        prevInChain.push_back(-1);
        packetType.push_back(READ_REQ);
    }

    packetType[pid] = type;

    return pid;
}

void ReqRepProtocol::step() {

    if (currentCycle < gen.generationLimit) {
        for (auto [destination, node, type] :
             gen.toGenerateAtCycle[sims[0].currentCycle]) {

            if (type == Generator::Read) {
                generatePacket(destination, node, READ_REQ);
            } else if (type == Generator::Write) {
                generatePacket(destination, node, WRITE_REQ);
            } else {
                ASSERT(false, "Invalid Generator::Type in ReqRepProtocol");
            }
            pureGenerated++;
            metrics.totalPackets++;
        }
    }

    for (int simId = 0; simId < nSims; simId++) {
        auto &sim = sims[simId];
        for (auto simPid : sim.deliveredLastCycle) {
            int pid = nSims * simPid + simId;

            if (packetType[pid] == READ_REQ || packetType[pid] == WRITE_REQ) {

                auto repType =
                    packetType[pid] == READ_REQ ? READ_REP : WRITE_REP;

                int newPid =
                    generatePacket(sim.packets[simPid].source,
                                   sim.packets[simPid].destination, repType);

                nextInChain[pid] = newPid;
                prevInChain[newPid] = pid;
            } else {
                pureDelivered++;
            }
        }
    }

    for (auto &sim : sims) {
        sim.step();
    }

    metrics.totalCycles++;
    currentCycle++;
}

void ReqRepProtocol::run() {

    while (currentCycle < gen.generationLimit ||
           pureDelivered != pureGenerated) {

        if (currentCycle && currentCycle % 10000 == 0) {
            int generated = 0, injected = 0, delivered = 0, inQueue = 0,
                inNetwork = 0;
            for (auto &sim : sims) {
                generated += sim.generatedPackets;
                injected += sim.injectedPackets;
                delivered += sim.deliveredPacketsCount;
                inQueue += sim.generatedPackets - sim.injectedPackets;
                inNetwork += sim.activePackets.size();
            }

            std::cerr << "AT CYCLE " << currentCycle << " : generated "

                      << generated << ", injected " << injected
                      << ", delivered " << delivered << " (" << inQueue
                      << " in queue, " << inNetwork << " in the network)"
                      << std::endl;
        }

        step();
    }

    ASSERT(pureDelivered == pureGenerated,
           "Packets generated and delivered "
           "mismatch! Some packet was dropped!");
}

void ReqRepProtocol::writeMetrics() {
    for (int pid : validPacketIds) {
        if (packetType[pid] != READ_REP && packetType[pid] != WRITE_REP)
            continue;

        metrics.deliveredPackets++;

        int simId = pid % nSims;
        int simPid = pid / nSims;
        auto &sim = sims[simId];

        int reqPid = prevInChain[pid];
        ASSERT(reqPid != -1, "Error writing statistics, "
                             "unexpected end of chain");
        int simReqPid = reqPid / nSims;

        auto &firstSim = sims[targetSim[packetType[reqPid]]];

        PacketInfo pinfo;

        pinfo.deflections =
            firstSim.deflections[simReqPid] + sim.deflections[simPid];

        pinfo.source = firstSim.packets[simReqPid].source;

        pinfo.networkLatency = firstSim.deliveryCycle[simReqPid] -
                               firstSim.injectionCycle[simReqPid] +
                               sim.deliveryCycle[simPid] -
                               sim.injectionCycle[simPid];

        pinfo.packetLatency =
            sim.deliveryCycle[simPid] - firstSim.generationCycle[simReqPid];

        pinfo.injectionDelay = firstSim.injectionCycle[simReqPid] -
                               firstSim.generationCycle[simReqPid];

        metrics.addPacket(pinfo);
    }

    for (int layer = 0; layer < nSims; layer++) {
        auto &layerMetrics = sims[layer].metrics;
        metrics.edgeUsage[layer] = layerMetrics.edgeUsage[0];
        for (int nid = 0; nid < (int)metrics.nodeUsage.size(); nid++)
            metrics.nodeUsage[nid] += layerMetrics.nodeUsage[nid];
    }

    metrics.writeToFile();
}
