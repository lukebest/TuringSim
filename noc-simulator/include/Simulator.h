#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "Arbiter.h"
#include "Graph.h"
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

    Simulator(Arbiter &arb);
    virtual ~Simulator() = default;

    // Packet Logistics
    int packetsInSimulation = 0;
    std::vector<Packet> packets;

    std::vector<int> currentNode;
    std::unordered_set<int> activePackets;

    std::vector<int> generationCycle;
    std::vector<int> injectionCycle;
    std::vector<int> deliveryCycle;

    // Generation Logistics
    std::vector<std::vector<int>> injectionQueue;
    std::vector<int> injectionQueueIdx;
    int injectedPackets = 0;
    int generatedPackets = 0;

    std::unordered_set<int> activeQueues;
    std::vector<int> deactivatedQueues;

    int currentCycle = 0;

    inline bool canInject(int node) const {
        int validNeighbors = 0;
        for (auto dir : utils::allDirections) {
            validNeighbors += g.adjacencyList[node][dir] != -1;
        }
        return ((int)entering[node].size() < validNeighbors);
    }

    int generatePacket(int destination, int source);

    void injectPacket(int pid, int node);

    std::vector<int> tmpPackets_;
    void step();
};

#endif // SIMULATOR_H
