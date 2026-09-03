#include <gtest/gtest.h>
#include "test_mini_graph_fixture.h"
#include "RoutingAlgorithm.h"
#include "AlgorithmFactory.h"
#include "Graph.h"
#include <memory>
#include <algorithm>
#include <set>

// =============================================================================
// DijkstraRouting (ShortestPathRouting) — Diamond graph
// =============================================================================

class DijkstraRoutingTest : public MiniGraphFixture {
protected:
    std::shared_ptr<RoutingAlgorithm> algo;

    void SetUp() override {
        MiniGraphFixture::SetUp();
        algo = std::make_shared<ShortestPathRouting>();
        algo->initialize(graph);
    }
};

TEST_F(DijkstraRoutingTest, InitializeDoesNotThrow) {
    // Already initialized in SetUp — just verify it didn't crash
    SUCCEED();
}

TEST_F(DijkstraRoutingTest, NextHopsFromCoreToMC) {
    // From Core(0), previous=nullptr → next hops toward MC(4)
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);
    ASSERT_NE(core, nullptr);
    ASSERT_NE(mc, nullptr);

    auto hops = algo->getNextHops(graph, core, nullptr, false, mc);
    ASSERT_FALSE(hops.empty());
    // From Core(0), the only neighbor is Router(1)
    EXPECT_EQ(hops[0].first->getId(), 1);
}

TEST_F(DijkstraRoutingTest, NextHopsFromR1HasTwoPaths) {
    // From Router(1), previous=Core(0) → toward MC(4)
    // Two equal-cost paths: via R2(2) and R3(3)
    Node* r1   = graph.getNodeById(1);
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);

    auto hops = algo->getNextHops(graph, r1, core, false, mc);
    ASSERT_GE(hops.size(), 2u);

    std::set<int> hopIds;
    for (const auto& [node, cost] : hops) {
        hopIds.insert(node->getId());
    }
    EXPECT_TRUE(hopIds.count(2)); // R2
    EXPECT_TRUE(hopIds.count(3)); // R3
}

TEST_F(DijkstraRoutingTest, NextHopsFromR2ToMC) {
    // From R2(2), previous=R1(1) → toward MC(4)
    Node* r2 = graph.getNodeById(2);
    Node* r1 = graph.getNodeById(1);
    Node* mc = graph.getNodeById(4);

    auto hops = algo->getNextHops(graph, r2, r1, false, mc);
    ASSERT_FALSE(hops.empty());
    EXPECT_EQ(hops[0].first->getId(), 4); // MC is directly reachable
}

TEST_F(DijkstraRoutingTest, ShortestDistanceCoreToMC) {
    // Core(0)->R1(1): link=1, router=1 | R1->R2(2): link=1, router=1 | R2->MC(4): link=1, mc=0
    // Total: 1+1 + 1+1 + 1+0 = 5
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);

    double dist = algo->getShortestDistance(graph, core, nullptr, false, mc);
    EXPECT_GT(dist, 0.0);
    EXPECT_EQ(static_cast<int>(dist), 5); // link+router+link+router+link
}

TEST_F(DijkstraRoutingTest, ShortestDistanceSelfIsZero) {
    Node* r1 = graph.getNodeById(1);
    double dist = algo->getShortestDistance(graph, r1, nullptr, false, r1);
    EXPECT_DOUBLE_EQ(dist, 0.0);
}

TEST_F(DijkstraRoutingTest, ShortestDistanceSymmetric) {
    // Distance from Core(0)->MC(4) and MC(4)->Core(0) should be equal
    // (symmetric topology, both PEs have 0 processing cost)
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);

    double d1 = algo->getShortestDistance(graph, core, nullptr, false, mc);
    double d2 = algo->getShortestDistance(graph, mc, nullptr, false, core);
    EXPECT_DOUBLE_EQ(d1, d2);
}

TEST_F(DijkstraRoutingTest, GetAllValidNextHops) {
    // From R1(1), previous=Core(0) → all valid neighbors (not going back to Core)
    Node* r1   = graph.getNodeById(1);
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);

    auto hops = algo->getAllValidNextHops(graph, r1, core, false, mc);
    // R1 has neighbors: Core(0), R2(2), R3(3)
    // Core(0) is previous, so if R1 is a LargeRouter (no U-turn), it should not go back
    // Valid: R2(2) and R3(3)
    std::set<int> hopIds;
    for (Node* n : hops) hopIds.insert(n->getId());
    EXPECT_TRUE(hopIds.count(2));
    EXPECT_TRUE(hopIds.count(3));
    EXPECT_FALSE(hopIds.count(0)); // Should not go back to Core
}

TEST_F(DijkstraRoutingTest, AlgorithmName) {
    EXPECT_EQ(algo->getName(), "Dijkstra Shortest Path Routing");
}

TEST_F(DijkstraRoutingTest, AggregationTypeIsSum) {
    EXPECT_EQ(algo->getAggregationType(), RoutingAlgorithm::AggregationType::SUM);
}

TEST_F(DijkstraRoutingTest, SelectionStrategyIsGlobalOptimal) {
    EXPECT_EQ(algo->getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::GLOBAL_OPTIMAL);
}

// =============================================================================
// DijkstraRouting — Linear graph (simplest case)
// =============================================================================

class DijkstraLinearTest : public LinearGraphFixture {
protected:
    std::shared_ptr<RoutingAlgorithm> algo;

    void SetUp() override {
        LinearGraphFixture::SetUp();
        algo = std::make_shared<ShortestPathRouting>();
        algo->initialize(graph);
    }
};

TEST_F(DijkstraLinearTest, SinglePathForward) {
    // Core(0) -> R1(1) -> MC(2)
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(2);

    auto hops = algo->getNextHops(graph, core, nullptr, false, mc);
    ASSERT_EQ(hops.size(), 1u);
    EXPECT_EQ(hops[0].first->getId(), 1);
}

TEST_F(DijkstraLinearTest, SinglePathFromRouter) {
    Node* r1   = graph.getNodeById(1);
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(2);

    auto hops = algo->getNextHops(graph, r1, core, false, mc);
    ASSERT_GE(hops.size(), 1u);
    EXPECT_EQ(hops[0].first->getId(), 2);
}

TEST_F(DijkstraLinearTest, ReversePathWorks) {
    // MC(2) -> R1(1) -> Core(0)
    Node* mc   = graph.getNodeById(2);
    Node* core = graph.getNodeById(0);

    auto hops = algo->getNextHops(graph, mc, nullptr, false, core);
    ASSERT_EQ(hops.size(), 1u);
    EXPECT_EQ(hops[0].first->getId(), 1);
}

TEST_F(DijkstraLinearTest, ShortestDistanceLinear) {
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(2);
    // Core(0)->R1(1): link=1, router=1 | R1(1)->MC(2): link=1, mc=0
    // Total: 1+1+1+0 = 3
    double dist = algo->getShortestDistance(graph, core, nullptr, false, mc);
    EXPECT_EQ(static_cast<int>(dist), 3);
}

// =============================================================================
// GreedyManhattanRouting — Diamond graph
// =============================================================================

class ManhattanRoutingTest : public MiniGraphFixture {
protected:
    std::shared_ptr<RoutingAlgorithm> algo;

    void SetUp() override {
        MiniGraphFixture::SetUp();
        algo = std::make_shared<GreedyManhattanRouting>();
        algo->initialize(graph);
    }
};

TEST_F(ManhattanRoutingTest, InitializeDoesNotThrow) {
    SUCCEED();
}

TEST_F(ManhattanRoutingTest, NextHopsFromCoreToMC) {
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);

    auto hops = algo->getNextHops(graph, core, nullptr, false, mc);
    ASSERT_FALSE(hops.empty());
    EXPECT_EQ(hops[0].first->getId(), 1);
}

TEST_F(ManhattanRoutingTest, HopsAreOrderedByManhattan) {
    // From R1(1,0) toward MC(4) at (3,0):
    // R2 at (2,-1): manhattan to MC = |3-2|+|0-(-1)| = 2
    // R3 at (2,1): manhattan to MC = |3-2|+|0-1| = 2
    // Both are equidistant by Manhattan, so both should appear
    Node* r1   = graph.getNodeById(1);
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);

    auto hops = algo->getNextHops(graph, r1, core, false, mc);
    ASSERT_GE(hops.size(), 2u);
    // Both should have the same Manhattan cost
    EXPECT_DOUBLE_EQ(hops[0].second, hops[1].second);
}

TEST_F(ManhattanRoutingTest, AggregationTypeIsMax) {
    EXPECT_EQ(algo->getAggregationType(), RoutingAlgorithm::AggregationType::MAX);
}

TEST_F(ManhattanRoutingTest, NameIsCorrect) {
    EXPECT_EQ(algo->getName(), "Greedy Manhattan Routing");
}

// =============================================================================
// GreedyLifetimeRouting — packet age influences cost
// =============================================================================

class LifetimeRoutingTest : public MiniGraphFixture {
protected:
    std::shared_ptr<RoutingAlgorithm> algo;

    void SetUp() override {
        MiniGraphFixture::SetUp();
        algo = std::make_shared<GreedyLifetimeRouting>();
        algo->initialize(graph);
    }
};

TEST_F(LifetimeRoutingTest, CostIncludesAge) {
    Node* r1   = graph.getNodeById(1);
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);

    // Create a packet with generation time 0, query at cycle 100
    Packet pkt(0, 0, 4, 0);
    auto hops_old = algo->getNextHops(graph, r1, core, false, mc, &pkt, 100);

    // Same query at cycle 10 (younger packet)
    auto hops_young = algo->getNextHops(graph, r1, core, false, mc, &pkt, 10);

    // Older packet should have higher costs (age component is larger)
    ASSERT_FALSE(hops_old.empty());
    ASSERT_FALSE(hops_young.empty());
    EXPECT_GT(hops_old[0].second, hops_young[0].second);
}

TEST_F(LifetimeRoutingTest, AggregationTypeIsMax) {
    EXPECT_EQ(algo->getAggregationType(), RoutingAlgorithm::AggregationType::MAX);
}

TEST_F(LifetimeRoutingTest, NameIsCorrect) {
    EXPECT_EQ(algo->getName(), "Greedy Lifetime Routing");
}

// =============================================================================
// GreedyRouting (backtrack strategy)
// =============================================================================

class GreedyBacktrackTest : public MiniGraphFixture {
protected:
    std::shared_ptr<RoutingAlgorithm> algo;

    void SetUp() override {
        MiniGraphFixture::SetUp();
        algo = std::make_shared<GreedyRouting>();
        algo->initialize(graph);
    }
};

TEST_F(GreedyBacktrackTest, SelectionStrategyIsGreedyBacktrack) {
    EXPECT_EQ(algo->getSelectionStrategy(), RoutingAlgorithm::SelectionStrategy::GREEDY_BACKTRACK);
}

TEST_F(GreedyBacktrackTest, NextHopsStillWork) {
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);
    auto hops = algo->getNextHops(graph, core, nullptr, false, mc);
    ASSERT_FALSE(hops.empty());
}

// =============================================================================
// StaticShortestPathRouting (desirable/emergency eviction)
// =============================================================================

class StaticSPRoutingTest : public MiniGraphFixture {
protected:
    std::shared_ptr<RoutingAlgorithm> algo;

    void SetUp() override {
        MiniGraphFixture::SetUp();
        algo = std::make_shared<StaticShortestPathRouting>();
        algo->initialize(graph);
    }
};

TEST_F(StaticSPRoutingTest, SelectionStrategy) {
    EXPECT_EQ(algo->getSelectionStrategy(),
              RoutingAlgorithm::SelectionStrategy::DESIRABLE_EMERGENCY_EVICTION);
}

TEST_F(StaticSPRoutingTest, NextHopsWork) {
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(4);
    auto hops = algo->getNextHops(graph, core, nullptr, false, mc);
    ASSERT_FALSE(hops.empty());
}

// =============================================================================
// StaticAgePriorityRouting
// =============================================================================

TEST_F(MiniGraphFixture, StaticAgePriorityStrategy) {
    auto algo = std::make_shared<StaticAgePriorityRouting>();
    algo->initialize(graph);
    EXPECT_EQ(algo->getSelectionStrategy(),
              RoutingAlgorithm::SelectionStrategy::DESIRABLE_EMERGENCY_EVICTION_AGE_PRIORITY);
    EXPECT_EQ(algo->getAggregationType(), RoutingAlgorithm::AggregationType::MAX);
}

// =============================================================================
// DistanceToDestPriorityRouting
// =============================================================================

TEST_F(MiniGraphFixture, DistanceToDestStrategy) {
    auto algo = std::make_shared<DistanceToDestPriorityRouting>();
    algo->initialize(graph);
    EXPECT_EQ(algo->getSelectionStrategy(),
              RoutingAlgorithm::SelectionStrategy::DISTANCE_TO_DEST_PRIORITY);
}

// =============================================================================
// GreedyBacktrackDistancePriorityRouting
// =============================================================================

TEST_F(MiniGraphFixture, GreedyBacktrackDistancePriorityStrategy) {
    auto algo = std::make_shared<GreedyBacktrackDistancePriorityRouting>();
    algo->initialize(graph);
    EXPECT_EQ(algo->getSelectionStrategy(),
              RoutingAlgorithm::SelectionStrategy::GREEDY_BACKTRACK_DISTANCE_PRIORITY);
}

// =============================================================================
// UTurn constraints
// =============================================================================

class UTurnRoutingTest : public UTurnGraphFixture {
protected:
    std::shared_ptr<RoutingAlgorithm> algo;

    void SetUp() override {
        UTurnGraphFixture::SetUp();
        algo = std::make_shared<ShortestPathRouting>();
        algo->initialize(graph);
    }
};

TEST_F(UTurnRoutingTest, UTurnRouterCanPerformUTurn) {
    Node* uturn = graph.getNodeById(1);
    ASSERT_NE(uturn, nullptr);
    EXPECT_TRUE(uturn->canPerformUTurn());
    EXPECT_TRUE(uturn->countsAsSkippedUTurn());
}

TEST_F(UTurnRoutingTest, LargeRouterCannotUTurn) {
    Node* lr = graph.getNodeById(2);
    ASSERT_NE(lr, nullptr);
    EXPECT_FALSE(lr->canPerformUTurn());
    EXPECT_FALSE(lr->countsAsSkippedUTurn());
}

TEST_F(UTurnRoutingTest, RoutingWorksWithUTurnRouter) {
    Node* core = graph.getNodeById(0);
    Node* mc   = graph.getNodeById(3);
    auto hops = algo->getNextHops(graph, core, nullptr, false, mc);
    ASSERT_FALSE(hops.empty());
    EXPECT_EQ(hops[0].first->getId(), 1); // UTurnRouter
}

TEST_F(UTurnRoutingTest, RoutingFromUTurnRouterForward) {
    Node* uturn = graph.getNodeById(1);
    Node* core  = graph.getNodeById(0);
    Node* mc    = graph.getNodeById(3);

    auto hops = algo->getNextHops(graph, uturn, core, false, mc);
    ASSERT_FALSE(hops.empty());
    // Should route forward to R2(2), not back to Core(0)
    EXPECT_EQ(hops[0].first->getId(), 2);
}

// =============================================================================
// AlgorithmFactory creates all known algorithms and they initialize correctly
// =============================================================================

class FactoryInitTest : public MiniGraphFixture {};

TEST_F(FactoryInitTest, AllAlgorithmsInitializeOnMiniGraph) {
    const auto& factory = AlgorithmFactory::instance();
    // Test all algorithms from the factory that we know of
    std::vector<std::string> algoNames = {
        "ShortestPathRouting",
        "GreedyManhattanRouting",
        "GreedyLifetimeRouting",
        "GreedyAgeRouting",
        "GreedyRouting",
        "StaticShortestPathRouting",
        "StaticAgePriorityRouting",
        "DistanceToDestPriorityRouting",
        "GreedyBacktrackDistancePriorityRouting",
    };
    for (const auto& name : algoNames) {
        if (!factory.exists(name)) continue;
        auto algo = factory.create(name);
        ASSERT_NE(algo, nullptr) << "Factory returned null for: " << name;
        EXPECT_NO_THROW(algo->initialize(graph)) << "initialize() threw for: " << name;
        
        // Every algorithm should produce next hops from Core(0) to MC(4)
        Node* core = graph.getNodeById(0);
        Node* mc   = graph.getNodeById(4);
        auto hops = algo->getNextHops(graph, core, nullptr, false, mc);
        EXPECT_FALSE(hops.empty()) << "No next hops for: " << name;
    }
}
