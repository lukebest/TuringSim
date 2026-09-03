#ifndef SIMULATOR_TYPES_H
#define SIMULATOR_TYPES_H

#include "Graph.h"
#include "Packet.h"
#include <deque>
#include <memory>
#include <queue>
#include <vector>

/**
 * @brief Shared type definitions used across Simulator, TrafficLoader,
 *        PacketScheduler, and SimulationReporter.
 */

/// Per-packet simulation state.
struct PacketState {
    Packet::Ptr packet = nullptr;
    Node *currentNode = nullptr;
    Node *destinationNode = nullptr;
    Node *previousNode = nullptr;

    long long injectionCycle = -1;
    long long networkEntryCycle = -1;
    long long deliveryCycle = -1;
    bool isInjected = false;
    bool skippedUTurn = false;
    bool tookNonMinimalPath = false;
    bool inInjectionBuffer = false;
    int deflections = 0;

    enum class Location { AT_NODE, IN_LINK } location = Location::AT_NODE;
    long long arrivalCycle = 0;
    Link *currentLink = nullptr;

    // Lost packet tracking
    int dropNodeId = -1;
    std::vector<int> blockingPacketSources;
    int numRoutingOptions = 0;
    int numTotalOutLinks = 0;

    // Packet tracing - stores (nodeId, cycle) pairs for visited nodes
    std::vector<std::pair<int, long long>> visitedNodes;
};

/// Per-link simulation state.
struct LinkState {
    Link *link = nullptr;
    Node *source = nullptr;
    Node *destination = nullptr;
    long long busyUntilCycle = 0;
    int currentOccupancy = 0;
    long long totalBusyCycles = 0;
    Packet::Ptr currentPacket;
    bool valid = false;
};

/// Per-router simulation state.
struct RouterState {
    Node *router = nullptr;
    long long busyUntilCycle = 0;
    Packet::Ptr currentPacket;
    long long totalBusyCycles = 0;
    std::deque<PacketState *> injectionBuffer;
    bool valid = false;
};

/// Info about a single packet involved in a congestion event.
struct CongestionPacketInfo {
    int packetId;
    int sourceId;
    int destId;
    int assignedNextNodeId; // -1 = dropped/stalled
    int assignedLinkId;     // -1 = none
    bool isReturnPacket;
    bool fromBuffer;
};

/// A congestion event: multiple packets competing at the same router.
struct CongestionEvent {
    long long cycle;
    int routerId;
    std::vector<CongestionPacketInfo> packets;
};

/// Priority queue type for pending packets (earliest generation time first).
using PendingPacketQueue =
    std::priority_queue<std::pair<long long, int>,
                        std::vector<std::pair<long long, int>>,
                        std::greater<std::pair<long long, int>>>;

#endif // SIMULATOR_TYPES_H
