#include "CHIProtocol.h"
#include "Arbiter.h"
#include "Metrics.h"
#include "Protocol.h"
#include "RoutingAlgorithm.h"
#include "Simulator.h"
#include "Utils.h"
#include <algorithm>

CHIProtocol::CHIProtocol(const Graph &g, const RoutingAlgorithmCreator &algoc,
                         const ArbiterCreator &arbc, Generator &gen, int repeat,
                         const std::string &resultsDirectory)
    : Protocol(), _ownerREQalgo(algoc(g)), _ownerDATalgo(algoc(g)),
      _ownerRSPalgo(algoc(g)), _ownerREQarb(arbc(*_ownerREQalgo)),
      _ownerDATarb(arbc(*_ownerDATalgo)), _ownerRSParb(arbc(*_ownerRSPalgo)),
      REQ(*_ownerREQarb), DAT(*_ownerDATarb), RSP(*_ownerRSParb), gen(gen),
      repeat(repeat), metrics(3, g, resultsDirectory, getName()) {}

int CHIProtocol::generatePacket(int destination, int source, PacketType type) {
    // WARNING: assumes Cs/MCs are channels with two neighbors
    // WARNING: assumes no faults
    metrics.nodeUsage[source] += 1.0 / 2;

    int pid;
    if (type == MEM_READ_REQ || type == MEM_WRITE_REQ) {
        pid = REQ.generatePacket(destination, source);
        pid = 3 * pid;
    } else if (type == MEM_WRITE_DAT || type == MEM_READ_RSP) {
        pid = DAT.generatePacket(destination, source);
        pid = 3 * pid + 1;
    } else if (type == MEM_WRITE_BID) {
        pid = RSP.generatePacket(destination, source);
        pid = 3 * pid + 2;
    } else {
        ASSERT(false, "Invalid PacketType in CHIProtocol");
    }

    validPacketIds.push_back(pid);
    while (pid >= (int)nextInChain.size()) {
        nextInChain.push_back(-1);
        prevInChain.push_back(-1);
        packetType.push_back(MEM_READ_REQ);
    }

    packetType[pid] = type;

    return pid;
}

void CHIProtocol::step() {

    if (currentCycle < gen.generationLimit) {
        for (auto [destination, node, type] :
             gen.toGenerateAtCycle[REQ.currentCycle]) {

            if (type == Generator::Read) {
                generatePacket(destination, node, MEM_READ_REQ);
            } else if (type == Generator::Write) {
                generatePacket(destination, node, MEM_WRITE_REQ);
            } else {
                ASSERT(false, "Invalid Generator::Type in CHIProtocol");
            }
            pureGenerated++;
            metrics.totalPackets++;
        }
    }

    for (auto simPid : REQ.deliveredLastCycle) {

        int pid = 3 * simPid;
        if (packetType[pid] == MEM_READ_REQ) {

            int newPid =
                generatePacket(REQ.packets[simPid].source,
                               REQ.packets[simPid].destination, MEM_READ_RSP);
            nextInChain[pid] = newPid;
            prevInChain[newPid] = pid;

        } else if (packetType[pid] == MEM_WRITE_REQ) {

            int newPid =
                generatePacket(REQ.packets[simPid].source,
                               REQ.packets[simPid].destination, MEM_WRITE_BID);
            nextInChain[pid] = newPid;
            prevInChain[newPid] = pid;

        } else {
            ASSERT(false, "Unexpected Packet Type in REQ simulator");
        }
    }

    for (auto simDatPid : DAT.deliveredLastCycle) {
        pureDelivered++;

        metrics.deliveredPackets++;

        int pid = 3 * simDatPid + 1;

        PacketInfo pinfo;
        if (packetType[pid] == MEM_READ_RSP) {

            int reqPid = prevInChain[pid];
            ASSERT(reqPid != -1, "Error writing statistics, "
                                 "unexpected end of chain");
            int simReqPid = reqPid / 3;

            pinfo.source = REQ.packets[simReqPid].source;

            pinfo.deflections =
                REQ.deflections[simReqPid] + DAT.deflections[simDatPid];

            pinfo.networkLatency =
                REQ.deliveryCycle[simReqPid] - REQ.injectionCycle[simReqPid] +
                DAT.deliveryCycle[simDatPid] - DAT.injectionCycle[simDatPid];

            pinfo.packetLatency =
                DAT.deliveryCycle[simDatPid] - REQ.generationCycle[simReqPid];

            pinfo.injectionDelay =
                REQ.injectionCycle[simReqPid] - REQ.generationCycle[simReqPid];

        } else if (packetType[pid] == MEM_WRITE_DAT) {
            int rspPid = prevInChain[pid];
            ASSERT(rspPid != -1, "Error writing statistics, "
                                 "unexpected end of chain");

            int simRspPid = rspPid / 3;

            int reqPid = prevInChain[rspPid];
            ASSERT(reqPid != -1, "Error writing statistics, "
                                 "unexpected end of chain");
            int simReqPid = reqPid / 3;

            pinfo.source = REQ.packets[simReqPid].source;

            pinfo.deflections = REQ.deflections[simReqPid] +
                                RSP.deflections[simRspPid] +
                                DAT.deflections[simDatPid];

            pinfo.networkLatency =
                REQ.deliveryCycle[simReqPid] - REQ.injectionCycle[simReqPid] +
                RSP.deliveryCycle[simRspPid] - RSP.injectionCycle[simRspPid] +
                DAT.deliveryCycle[simDatPid] - DAT.injectionCycle[simDatPid];

            pinfo.packetLatency =
                DAT.deliveryCycle[simDatPid] - REQ.generationCycle[simReqPid];

            pinfo.injectionDelay =
                REQ.injectionCycle[simReqPid] - REQ.generationCycle[simReqPid];

        } else {
            ASSERT(false, "Unexpected Packet Type in DAT simulator");
        }

        metrics.addPacket(pinfo);
    }

    for (auto simPid : RSP.deliveredLastCycle) {

        int pid = 3 * simPid + 2;
        if (packetType[pid] == MEM_WRITE_BID) {

            int newPid =
                generatePacket(RSP.packets[simPid].source,
                               RSP.packets[simPid].destination, MEM_WRITE_DAT);
            nextInChain[pid] = newPid;
            prevInChain[newPid] = pid;

        } else {
            ASSERT(false, "Unexpected Packet Type in RSP simulator");
        }
    };

    REQ.step();
    DAT.step();
    RSP.step();

    metrics.totalCycles++;
    currentCycle++;
}

void CHIProtocol::run() {

    while (currentCycle < gen.generationLimit ||
           pureDelivered != pureGenerated) {

        if (currentCycle && currentCycle % 10000 == 0) {
            std::cerr << "AT CYCLE " << currentCycle << " : generated "

                      << (REQ.generatedPackets + DAT.generatedPackets +
                          RSP.generatedPackets)
                      << ", injected "
                      << (REQ.injectedPackets + DAT.injectedPackets +
                          RSP.injectedPackets)
                      << ", delivered "
                      << (REQ.deliveredPacketsCount +
                          DAT.deliveredPacketsCount + RSP.deliveredPacketsCount)
                      << " ("
                      << (REQ.generatedPackets - REQ.injectedPackets) +
                             (DAT.generatedPackets - DAT.injectedPackets) +
                             (RSP.generatedPackets - RSP.injectedPackets)
                      << " in queue, "
                      << REQ.activePackets.size() + DAT.activePackets.size() +
                             RSP.activePackets.size()
                      << " in the network)" << std::endl;
        }

        step();

        std::vector<const Simulator *> sims{&REQ, &DAT, &RSP};

        { // heatmap info

            for (auto &simPtr : sims) {
                const auto &sim = *simPtr;
                for (int pid : sim.activePackets) {
                    int nid = sim.currentNode[pid];
                    int neigh = 0;
                    for (auto x : sim.g.adjacencyList[nid])
                        neigh += x != -1;
                    metrics.nodeUsage[nid] += ((double)1) / neigh;
                }
            }
            int layer = 0;
            for (auto &simPtr : sims) {
                const auto &sim = *simPtr;
                for (int pid : sim.activePackets) {
                    int x = sim.currentNode[pid];
                    int dir =
                        utils::opposite(sim.packets[pid].previousDirection);
                    metrics.edgeUsage[layer][x][dir]++;
                }
                layer++;
            }
        }

        if (metrics.animationBeginning <= currentCycle &&
            currentCycle <= metrics.animationEnd) {

            int simDelta = 0;
            for (auto &simPtr : sims) {
                const auto &sim = *simPtr;
                for (auto pid : sim.activePackets) {
                    int rep = 3 * pid + simDelta;
                    while (prevInChain[rep] != -1) {
                        rep = prevInChain[rep];
                    }

                    metrics.animationStream
                        << rep << ' ' << sim.packets[pid].source << ' '
                        << sim.packets[pid].destination << ' ' << simDelta
                        << ' ' << sim.currentNode[pid] << std::endl;
                }
                simDelta++;
            }
            metrics.animationStream << "!!!" << std::endl;
        }
        if (currentCycle == metrics.animationEnd) {
            metrics.animationStream.close();
        }
    }

    ASSERT(REQ.generatedPackets == DAT.deliveredPacketsCount,
           "Packets generated and delivered "
           "mismatch! Some packet was dropped!");
}
