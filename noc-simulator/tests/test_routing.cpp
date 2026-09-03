#include <gtest/gtest.h>
#include "Graph.h"
#include "RoutingAlgorithm.h"
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

// -----------------------------------------------------------------------
// Helper: Build a minimal topology file for a simple linear graph
//   Core(0) --Link0--> SmallRouter(1) --Link1--> MemoryController(2)
//   Core(0) <--Link2-- SmallRouter(1) <--Link3-- MemoryController(2)
//
// All links cost 1 cycle, all nodes cost 1 cycle.
// Coordinates: Core(0,0), Router(1,0), MC(2,0)
// -----------------------------------------------------------------------
static const char* LINEAR_3NODE_TOPO = R"(
# Nodes:
Core 0 0.0 0.0 1 0
SmallRouter 1 1.0 0.0 1 0
MemoryController 2 2.0 0.0 1 0
# Links:
Link 0 0 1 1 0
Link 1 1 2 1 0
Link 2 1 0 1 0
Link 3 2 1 1 0
)";

// -----------------------------------------------------------------------
// Helper: Diamond topology (4 nodes, 2 paths from Core to MC)
//
//          SmallRouter(1) at (1,1)
//         /                     \
//  Core(0) at (0,0)          MC(3) at (2,0)
//         \                     /
//          SmallRouter(2) at (1,-1)
//
// Links: 0->1, 1->3, 0->2, 2->3 (and reverse)
// All links cost 1 cycle, all nodes cost 1 cycle.
// -----------------------------------------------------------------------
static const char* DIAMOND_TOPO = R"(
# Nodes:
Core 0 0.0 0.0 1 0
SmallRouter 1 1.0 1.0 1 0
SmallRouter 2 1.0 -1.0 1 0
MemoryController 3 2.0 0.0 1 0
# Links:
Link 0 0 1 1 0
Link 1 1 3 1 0
Link 2 0 2 1 0
Link 3 2 3 1 0
Link 4 1 0 1 0
Link 5 3 1 1 0
Link 6 2 0 1 0
Link 7 3 2 1 0
)";

class RoutingTestFixture : public ::testing::Test {
protected:
    std::string topoFile_ = "test_routing_topo_tmp.txt";

    void TearDown() override {
        fs::remove(topoFile_);
    }

    Graph loadFromString(const char* topoStr) {
        std::ofstream f(topoFile_);
        f << topoStr;
        f.close();
        return Graph::loadFromFile(topoFile_);
    }
};

// ==== DijkstraRouting (ShortestPathRouting) ====

TEST_F(RoutingTestFixture, DijkstraInitializesOnLinearGraph) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    DijkstraRouting algo;
    EXPECT_NO_THROW(algo.initialize(g));
}

TEST_F(RoutingTestFixture, DijkstraNextHopsLinearForward) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    DijkstraRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(2);
    ASSERT_NE(core, nullptr);
    ASSERT_NE(mc, nullptr);

    // From Core(0), destination MC(2), should route to Router(1)
    auto hops = algo.getNextHops(g, core, nullptr, false, mc);
    ASSERT_FALSE(hops.empty());
    EXPECT_EQ(hops[0].first->getId(), 1);
}

TEST_F(RoutingTestFixture, DijkstraNextHopsLinearSecondHop) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    DijkstraRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* router = g.getNodeById(1);
    Node* mc = g.getNodeById(2);

    // From Router(1), previous=Core(0), destination MC(2), should route to MC(2)
    auto hops = algo.getNextHops(g, router, core, false, mc);
    ASSERT_FALSE(hops.empty());
    EXPECT_EQ(hops[0].first->getId(), 2);
}

TEST_F(RoutingTestFixture, DijkstraNextHopsReverse) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    DijkstraRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(2);

    // From MC(2), destination Core(0), should go to Router(1)
    auto hops = algo.getNextHops(g, mc, nullptr, false, core);
    ASSERT_FALSE(hops.empty());
    EXPECT_EQ(hops[0].first->getId(), 1);
}

TEST_F(RoutingTestFixture, DijkstraShortestDistanceLinear) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    DijkstraRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(2);

    // Core(0) -> Router(1) -> MC(2): link(1) + router(1) + link(1) + mc(1) = 4 cycles
    double dist = algo.getShortestDistance(g, core, nullptr, false, mc);
    EXPECT_GT(dist, 0.0);
}

TEST_F(RoutingTestFixture, DijkstraDistanceSameNode) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    DijkstraRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    double dist = algo.getShortestDistance(g, core, nullptr, false, core);
    EXPECT_EQ(dist, 0.0);
}

TEST_F(RoutingTestFixture, DijkstraDiamondHasTwoPaths) {
    Graph g = loadFromString(DIAMOND_TOPO);
    DijkstraRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(3);

    // From Core(0), both Router(1) and Router(2) are valid next hops
    auto hops = algo.getNextHops(g, core, nullptr, false, mc);
    ASSERT_GE(hops.size(), 2u);
    // Both should be equally good (same cost paths)
    std::set<int> hopIds;
    for (auto& h : hops) hopIds.insert(h.first->getId());
    EXPECT_TRUE(hopIds.count(1) || hopIds.count(2));
}

TEST_F(RoutingTestFixture, DijkstraGetAllValidNextHops) {
    Graph g = loadFromString(DIAMOND_TOPO);
    DijkstraRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(3);

    auto allHops = algo.getAllValidNextHops(g, core, nullptr, false, mc);
    ASSERT_GE(allHops.size(), 2u);
}

// ==== GreedyManhattanRouting ====

TEST_F(RoutingTestFixture, ManhattanInitializes) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    GreedyManhattanRouting algo;
    EXPECT_NO_THROW(algo.initialize(g));
}

TEST_F(RoutingTestFixture, ManhattanRoutesTowardsDestination) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    GreedyManhattanRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(2);

    auto hops = algo.getNextHops(g, core, nullptr, false, mc);
    ASSERT_FALSE(hops.empty());
    // Should pick Router(1) which is closer to MC(2) by Manhattan distance
    EXPECT_EQ(hops[0].first->getId(), 1);
}

TEST_F(RoutingTestFixture, ManhattanShortestDistance) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    GreedyManhattanRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(2);

    double dist = algo.getShortestDistance(g, core, nullptr, false, mc);
    // Manhattan distance from (0,0) to (2,0) = 2.0
    EXPECT_DOUBLE_EQ(dist, 2.0);
}

// ==== Algorithm properties ====

TEST_F(RoutingTestFixture, AlgorithmNames) {
    DijkstraRouting dijkstra;
    GreedyManhattanRouting manhattan;
    GreedyLifetimeRouting lifetime;
    GreedyAgeRouting age;
    StaticShortestPathRouting staticSP;
    StaticAgePriorityRouting staticAge;
    DistanceToDestPriorityRouting distDest;
    GreedyBacktrackDistancePriorityRouting backtrackDist;

    EXPECT_FALSE(dijkstra.getName().empty());
    EXPECT_FALSE(manhattan.getName().empty());
    EXPECT_FALSE(lifetime.getName().empty());
    EXPECT_FALSE(age.getName().empty());
    EXPECT_FALSE(staticSP.getName().empty());
    EXPECT_FALSE(staticAge.getName().empty());
    EXPECT_FALSE(distDest.getName().empty());
    EXPECT_FALSE(backtrackDist.getName().empty());
}

TEST_F(RoutingTestFixture, SelectionStrategies) {
    DijkstraRouting dijkstra;
    GreedyRouting greedy;
    StaticShortestPathRouting staticSP;
    StaticAgePriorityRouting staticAge;
    DistanceToDestPriorityRouting distDest;
    GreedyBacktrackDistancePriorityRouting backtrackDist;

    EXPECT_EQ(dijkstra.getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::GLOBAL_OPTIMAL);
    EXPECT_EQ(greedy.getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::GREEDY_BACKTRACK);
    EXPECT_EQ(staticSP.getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::DESIRABLE_EMERGENCY_EVICTION);
    EXPECT_EQ(staticAge.getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::DESIRABLE_EMERGENCY_EVICTION_AGE_PRIORITY);
    EXPECT_EQ(distDest.getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::DISTANCE_TO_DEST_PRIORITY);
    EXPECT_EQ(backtrackDist.getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::GREEDY_BACKTRACK_DISTANCE_PRIORITY);
}

TEST_F(RoutingTestFixture, AggregationTypes) {
    DijkstraRouting dijkstra;
    GreedyManhattanRouting manhattan;
    GreedyLifetimeRouting lifetime;

    EXPECT_EQ(dijkstra.getAggregationType(), RoutingAlgorithm::AggregationType::SUM);
    EXPECT_EQ(manhattan.getAggregationType(), RoutingAlgorithm::AggregationType::MAX);
    EXPECT_EQ(lifetime.getAggregationType(), RoutingAlgorithm::AggregationType::MAX);
}

// ==== GreedyLifetimeRouting ====

TEST_F(RoutingTestFixture, LifetimeRoutingConsidersAge) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    GreedyLifetimeRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(2);

    // Create a packet that's been alive for many cycles
    Packet pkt(0, 0, 2, 0);
    auto hops = algo.getNextHops(g, core, nullptr, false, mc, &pkt, 100);
    ASSERT_FALSE(hops.empty());
    // Should still route towards destination
    EXPECT_EQ(hops[0].first->getId(), 1);

    // Costs should include age component (age = 100 - 0 = 100)
    // The cost should be higher for an older packet
    Packet youngPkt(1, 0, 2, 99);
    auto youngHops = algo.getNextHops(g, core, nullptr, false, mc, &youngPkt, 100);
    ASSERT_FALSE(youngHops.empty());
    EXPECT_GT(hops[0].second, youngHops[0].second);
}

// ==== GreedyAgeRouting ====

TEST_F(RoutingTestFixture, AgeRoutingConsidersAge) {
    Graph g = loadFromString(LINEAR_3NODE_TOPO);
    GreedyAgeRouting algo;
    algo.initialize(g);

    Node* core = g.getNodeById(0);
    Node* mc = g.getNodeById(2);

    Packet oldPkt(0, 0, 2, 0);
    Packet newPkt(1, 0, 2, 90);

    auto oldHops = algo.getNextHops(g, core, nullptr, false, mc, &oldPkt, 100);
    auto newHops = algo.getNextHops(g, core, nullptr, false, mc, &newPkt, 100);

    ASSERT_FALSE(oldHops.empty());
    ASSERT_FALSE(newHops.empty());
    // Old packet should have higher cost (age=100 vs age=10)
    EXPECT_GT(oldHops[0].second, newHops[0].second);
}
