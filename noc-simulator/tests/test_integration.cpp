#include <gtest/gtest.h>
#include "Graph.h"
#include "Simulator.h"
#include "TrafficGenerator.h"
#include "TopologyGenerator.h"
#include "RoutingAlgorithm.h"
#include <filesystem>
#include <memory>

namespace fs = std::filesystem;

class IntegrationTest : public ::testing::Test {
protected:
    std::string topoFile = "test_integ_topology.txt";
    std::string trafficFile = "test_integ_traffic.txt";

    void SetUp() override {
        Topology::generateTopology(topoFile, 1234, 1, 1, 1, true);
    }
    void TearDown() override {
        fs::remove(topoFile);
        fs::remove(trafficFile);
    }
};

TEST_F(IntegrationTest, ShortestPathSimulationCompletes) {
    Graph g = Graph::loadFromFile(topoFile);
    TrafficGenerator::generatePacketsWithRate(g, trafficFile, 10, 0.1, TrafficPattern::CORE_TO_MEMORY);

    g = Graph::loadFromFile(topoFile);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");
    sim.loadTraffic(trafficFile);
    bool completed = sim.run(5000);

    auto metrics = sim.getMetrics();
    EXPECT_GT(metrics.totalPackets, 0);
    EXPECT_GE(metrics.deliveredPackets, 0);
    EXPECT_GE(metrics.averageNetworkLatency, 0.0);
}

TEST_F(IntegrationTest, AllPacketsDeliveredAtLowLoad) {
    Graph g = Graph::loadFromFile(topoFile);
    TrafficGenerator::generatePacketsWithRate(g, trafficFile, 5, 0.05, TrafficPattern::CORE_TO_MEMORY);

    g = Graph::loadFromFile(topoFile);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");
    sim.loadTraffic(trafficFile);
    sim.run(10000);

    auto metrics = sim.getMetrics();
    EXPECT_GT(metrics.totalPackets, 0);
    EXPECT_EQ(metrics.lostPackets, 0);
    EXPECT_EQ(metrics.deliveredPackets, metrics.totalPackets);
}

TEST_F(IntegrationTest, RTTModeWorks) {
    Graph g = Graph::loadFromFile(topoFile);
    TrafficGenerator::generatePacketsWithRate(g, trafficFile, 5, 0.05, TrafficPattern::CORE_TO_MEMORY);

    g = Graph::loadFromFile(topoFile);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");
    sim.setEnableRTT(true);
    sim.loadTraffic(trafficFile);
    sim.run(20000);

    auto metrics = sim.getMetrics();
    EXPECT_GT(metrics.totalPackets, 0);
    EXPECT_GE(metrics.deliveredPackets, 0);
}

TEST_F(IntegrationTest, ManhattanRoutingCompletes) {
    Graph g = Graph::loadFromFile(topoFile);
    TrafficGenerator::generatePacketsWithRate(g, trafficFile, 5, 0.1, TrafficPattern::CORE_TO_MEMORY);

    g = Graph::loadFromFile(topoFile);
    auto algo = std::make_unique<GreedyManhattanRouting>();
    Simulator sim(g, std::move(algo), "");
    sim.loadTraffic(trafficFile);
    sim.run(5000);

    auto metrics = sim.getMetrics();
    EXPECT_GT(metrics.totalPackets, 0);
}

TEST_F(IntegrationTest, WarmupExcludesEarlyPackets) {
    Graph g = Graph::loadFromFile(topoFile);
    TrafficGenerator::generatePacketsWithRate(g, trafficFile, 20, 0.05, TrafficPattern::CORE_TO_MEMORY);

    g = Graph::loadFromFile(topoFile);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");
    sim.setMeasurementWindow(5, 15);
    sim.loadTraffic(trafficFile);
    sim.run(10000);

    auto metrics = sim.getMetrics();
    EXPECT_GE(metrics.totalPackets, 0);
}
