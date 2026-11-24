#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "Arbiter.h"
#include "Graph.h"
#include "Metrics.h"
#include "Packet.h"
#include "RoutingAlgorithm.h"
#include "Utils.h"
#include <unordered_set>

class Simulator {
  public:
    Arbiter &arb;
    RoutingAlgorithm &algo;
    const Graph &g;

    // Deflection statistics
    std::vector<int> deflections;
    std::vector<int> deflectionsAtNode;

    // Router Logistics
    std::vector<std::vector<int>> entering;
    std::vector<std::vector<int>> exiting;

    int deliveredPacketsCount = 0;
    std::vector<int> deliveredLastCycle;

    // Packets taken out of the network, waiting for their destination's
    // g.ejectionLatency before delivery (reported in deliveredLastCycle):
    // one bucket per delivery cycle, used as a ring indexed by cycle.
    std::vector<std::vector<int>> ejecting;

    // Packets taken out at each node this cycle, against g.ejectionPorts.
    std::vector<int> ejectedAtNode;

    // Packets crossing a link longer than one cycle (marked in onLink and
    // skipped by the routing phases) until they reach the next router: one
    // bucket per arrival cycle, used as a ring indexed by cycle.
    std::vector<std::vector<int>> onLinks;
    std::vector<char> onLink;

    Metrics metrics;

    Simulator(Arbiter &arb);
    virtual ~Simulator() = default;

    // Packet Logistics
    int packetsInSimulation = 0;
    std::vector<Packet> packets;

    std::vector<int> currentNode;
    std::unordered_set<int> activePackets;

    std::vector<utils::Cycle> generationCycle;
    std::vector<utils::Cycle> injectionCycle;
    std::vector<utils::Cycle> deliveryCycle;

    // Generation Logistics
    std::vector<std::vector<int>> injectionQueue;
    std::vector<int> injectionQueueIdx;
    int injectedPackets = 0;
    int generatedPackets = 0;

    std::unordered_set<int> activeQueues;
    std::vector<int> deactivatedQueues;

    utils::Cycle currentCycle = 0;

    inline bool canInject(int node) const {
        int validNeighbors = 0;
        for (auto dir : utils::allDirections) {
            validNeighbors += g.adjacencyList[node][dir] != -1;
        }
        return ((int)entering[node].size() < validNeighbors);
    }

    int generatePacket(int destination, int source);

    PacketInfo packetInfo(int pid) const;

    void injectPacket(int pid, int node);

    std::vector<int> tmpPackets_;
    void step();
};

#endif // SIMULATOR_H
