#ifndef PACKET_SCHEDULER_H
#define PACKET_SCHEDULER_H

#include "RoutingAlgorithm.h"
#include "SimulatorTypes.h"
#include <functional>
#include <random>
#include <utility>
#include <vector>

/**
 * @class PacketScheduler
 * @brief Solves per-node packet-to-link assignment problems.
 *
 * Given a set of packets at a router and the available next-hop options,
 * the scheduler decides which packet gets which output link. Three
 * strategies are supported:
 *   - Global Optimal (brute-force or bounded search)
 *   - Greedy with Backtracking (optionally distance-priority ordered)
 *   - Desirable / Emergency Eviction (with age or distance priority)
 */
class PacketScheduler {
  public:
    PacketScheduler() { rng = std::mt19937(42); }

    /// A candidate next-hop for a single packet.
    struct PacketOption {
        PacketState *pktState;
        Node *nextNode;
        Link *link;
        double cost;
        double distance;
    };

    /// Result of a scheduling decision: per-packet option index (-1 = drop) +
    /// full option lists.
    using AssignmentResult =
        std::pair<std::vector<int>, std::vector<std::vector<PacketOption>>>;

    /// Callback to check whether a link from source to dest is currently free.
    using LinkAvailableFn =
        std::function<bool(Node *source, Node *dest, long long &busyUntil)>;

    /// Callback to get the Link* between two nodes.
    using GetLinkFn = std::function<Link *(Node *source, Node *dest)>;

    /**
     * @brief Build per-packet option lists for the given packets at a node.
     *
     * Queries the routing algorithm for next hops and filters by link/node
     * availability and fault status.
     */
    std::vector<std::vector<PacketOption>>
    buildOptionLists(const std::vector<PacketState *> &packets, Node *node,
                     const Graph &graph, RoutingAlgorithm *algorithm,
                     long long currentCycle, const GetLinkFn &getLink,
                     const LinkAvailableFn &isLinkAvailable);

    /**
     * @brief Solve assignment using GLOBAL_OPTIMAL or GREEDY_BACKTRACK
     * strategies.
     */
    AssignmentResult solveAssignment(const std::vector<PacketState *> &packets,
                                     Node *node, const Graph &graph,
                                     RoutingAlgorithm *algorithm,
                                     long long currentCycle,
                                     const GetLinkFn &getLink,
                                     const LinkAvailableFn &isLinkAvailable);

    /**
     * @brief Solve assignment using DESIRABLE_EMERGENCY_EVICTION strategies
     *        (including age-priority and distance-priority variants).
     */
    AssignmentResult solveDesirableEmergencyEviction(
        const std::vector<PacketState *> &packets, Node *node,
        const Graph &graph, RoutingAlgorithm *algorithm, long long currentCycle,
        const GetLinkFn &getLink, const LinkAvailableFn &isLinkAvailable);

  private:
    // Internal solver: brute-force global optimal (SUM or MAX aggregation).
    std::vector<std::vector<int>> globalOptimalAssignments(
        const std::vector<std::vector<PacketOption>> &allOpts,
        size_t numPackets, RoutingAlgorithm::AggregationType aggType);

    std::mt19937 rng;

    // Calls globalOptimalAssignments. Takes the first option returned
    std::vector<int>
    solveGlobalOptimal(const std::vector<std::vector<PacketOption>> &allOpts,
                       size_t numPackets,
                       RoutingAlgorithm::AggregationType aggType);

    // Internal solver: greedy with backtracking.
    std::vector<int>
    solveGreedyBacktrack(const std::vector<PacketState *> &packets,
                         std::vector<std::vector<PacketOption>> &allOpts,
                         RoutingAlgorithm *algorithm, const Graph &graph,
                         RoutingAlgorithm::SelectionStrategy selectionStrategy);
};

#endif // PACKET_SCHEDULER_H
