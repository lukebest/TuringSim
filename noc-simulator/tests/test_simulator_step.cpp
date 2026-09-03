#include <gtest/gtest.h>
#include "Graph.h"
#include "Simulator.h"
#include "RoutingAlgorithm.h"
#include "AlgorithmFactory.h"
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

// Minimal linear topology: Core(0) <-> SmallRouter(1) <-> MemoryController(2)
static const char* LINEAR_TOPO = R"(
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

// Diamond topology with 2 paths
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

class SimulatorStepTest : public ::testing::Test {
protected:
    std::string topoFile_ = "test_sim_step_topo.txt";
    std::string trafficFile_ = "test_sim_step_traffic.txt";

    void TearDown() override {
        fs::remove(topoFile_);
        fs::remove(trafficFile_);
    }

    Graph loadTopo(const char* topo) {
        std::ofstream f(topoFile_);
        f << topo;
        f.close();
        return Graph::loadFromFile(topoFile_);
    }

    // Write traffic: ID SourceID DestID GenerationTime
    void writeTraffic(const std::vector<std::tuple<int,int,int,int>>& packets) {
        std::ofstream f(trafficFile_);
        for (auto& [id, src, dst, gen] : packets) {
            f << id << " " << src << " " << dst << " " << gen << "\n";
        }
        f.close();
    }
};

// ==== Basic step() tests ====

TEST_F(SimulatorStepTest, StepAdvancesCycle) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    // With no traffic, step() returns false (complete) immediately without advancing.
    // Use a packet to actually test cycle advancement.
    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);

    EXPECT_EQ(sim.getCurrentCycle(), 0);
    bool cont = sim.step();
    // Packet is still in transit, should continue
    EXPECT_TRUE(cont);
    EXPECT_EQ(sim.getCurrentCycle(), 1);
    cont = sim.step();
    EXPECT_EQ(sim.getCurrentCycle(), 2);
}

TEST_F(SimulatorStepTest, SinglePacketDelivery) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    // One packet: Core(0) -> MC(2), generated at cycle 0
    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);

    // Run enough cycles for packet to traverse: inject + link + router + link + arrive
    bool completed = sim.run(100);
    EXPECT_TRUE(completed);

    auto metrics = sim.getMetrics();
    EXPECT_EQ(metrics.totalPackets, 1);
    EXPECT_EQ(metrics.deliveredPackets, 1);
    EXPECT_EQ(metrics.lostPackets, 0);
    EXPECT_GT(metrics.averageNetworkLatency, 0.0);
}

TEST_F(SimulatorStepTest, SinglePacketReverseDirection) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    // MC(2) -> Core(0)
    writeTraffic({{0, 2, 0, 0}});
    sim.loadTraffic(trafficFile_);

    bool completed = sim.run(100);
    EXPECT_TRUE(completed);

    auto metrics = sim.getMetrics();
    EXPECT_EQ(metrics.deliveredPackets, 1);
}

TEST_F(SimulatorStepTest, MultiplePacketsSameTime) {
    Graph g = loadTopo(DIAMOND_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    // Two packets from Core(0) -> MC(3), both at cycle 0
    writeTraffic({{0, 0, 3, 0}, {1, 0, 3, 0}});
    sim.loadTraffic(trafficFile_);

    bool completed = sim.run(100);
    EXPECT_TRUE(completed);

    auto metrics = sim.getMetrics();
    EXPECT_EQ(metrics.totalPackets, 2);
    EXPECT_EQ(metrics.deliveredPackets, 2);
}

TEST_F(SimulatorStepTest, PacketsAtDifferentTimes) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    // Packets generated at different cycles
    writeTraffic({{0, 0, 2, 0}, {1, 0, 2, 5}, {2, 0, 2, 10}});
    sim.loadTraffic(trafficFile_);

    bool completed = sim.run(200);
    EXPECT_TRUE(completed);

    auto metrics = sim.getMetrics();
    EXPECT_EQ(metrics.totalPackets, 3);
    EXPECT_EQ(metrics.deliveredPackets, 3);
}

TEST_F(SimulatorStepTest, BidirectionalTraffic) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    // Packet from both directions
    writeTraffic({{0, 0, 2, 0}, {1, 2, 0, 0}});
    sim.loadTraffic(trafficFile_);

    bool completed = sim.run(100);
    EXPECT_TRUE(completed);

    auto metrics = sim.getMetrics();
    EXPECT_EQ(metrics.totalPackets, 2);
    EXPECT_EQ(metrics.deliveredPackets, 2);
}

// ==== RTT Mode ====

TEST_F(SimulatorStepTest, RTTModeReturnsPacket) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");
    sim.setEnableRTT(true);

    // One packet Core(0)->MC(2), will come back as MC(2)->Core(0)
    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);

    bool completed = sim.run(500);
    EXPECT_TRUE(completed);

    auto metrics = sim.getMetrics();
    // With RTT, the return packet should also be delivered
    EXPECT_GE(metrics.deliveredPackets, 1);
}

// ==== Measurement Window ====

TEST_F(SimulatorStepTest, MeasurementWindowExcludesWarmup) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    // Warmup packets at cycle 0, measurement packets at cycle 10
    writeTraffic({{0, 0, 2, 0}, {1, 0, 2, 10}});
    sim.loadTraffic(trafficFile_);

    sim.setMeasurementWindow(5, 20); // warmup=5, measurement=20 cycles
    EXPECT_EQ(sim.getWarmupCycles(), 5);
    EXPECT_EQ(sim.getMeasurementCycles(), 20);

    bool completed = sim.run(200);
    EXPECT_TRUE(completed);

    auto metrics = sim.getMetrics();
    // Packet at cycle 0 is warmup, only packet at cycle 10 is measured
    EXPECT_EQ(metrics.totalPackets, 1);
    EXPECT_EQ(metrics.deliveredPackets, 1);
}

// ==== Metrics correctness ====

TEST_F(SimulatorStepTest, MetricsAreReasonable) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    auto m = sim.getMetrics();
    EXPECT_GT(m.totalCycles, 0);
    EXPECT_EQ(m.lostPackets, 0);
    EXPECT_GE(m.minNetworkLatency, 1);
    EXPECT_GE(m.maxNetworkLatency, m.minNetworkLatency);
    EXPECT_LE(m.averageNetworkLatency, static_cast<double>(m.maxNetworkLatency));
    EXPECT_GE(m.averageNetworkLatency, static_cast<double>(m.minNetworkLatency));
    EXPECT_GE(m.averageBaselineLatency, 0.0);
}

// ==== Different algorithms on same topology ====

TEST_F(SimulatorStepTest, ManhattanDelivers) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<GreedyManhattanRouting>();
    Simulator sim(g, std::move(algo), "");

    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    EXPECT_EQ(sim.getMetrics().deliveredPackets, 1);
}

TEST_F(SimulatorStepTest, LifetimeDelivers) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<GreedyLifetimeRouting>();
    Simulator sim(g, std::move(algo), "");

    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    EXPECT_EQ(sim.getMetrics().deliveredPackets, 1);
}

TEST_F(SimulatorStepTest, StaticSPDelivers) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<StaticShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    EXPECT_EQ(sim.getMetrics().deliveredPackets, 1);
}

TEST_F(SimulatorStepTest, GreedyBacktrackDelivers) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<GreedyBacktrackDistancePriorityRouting>();
    Simulator sim(g, std::move(algo), "");

    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    EXPECT_EQ(sim.getMetrics().deliveredPackets, 1);
}

// ==== Contention on diamond (2 packets, 2 paths) ====

TEST_F(SimulatorStepTest, DiamondContentionAllAlgorithms) {
    // 2 packets competing for paths on diamond topology
    const std::vector<std::string> algoNames = {
        "ShortestPathRouting",
        "GreedyManhattanRouting",
        "StaticShortestPathRouting",
        "StaticAgePriorityRouting",
        "DistanceToDestPriorityRouting",
        "GreedyBacktrackDistancePriorityRouting"
    };

    for (const auto& name : algoNames) {
        Graph g = loadTopo(DIAMOND_TOPO);
        auto algo = AlgorithmFactory::instance().create(name);
        Simulator sim(g, std::move(algo), "");

        writeTraffic({{0, 0, 3, 0}, {1, 0, 3, 0}});
        sim.loadTraffic(trafficFile_);
        bool completed = sim.run(200);

        EXPECT_TRUE(completed) << "Algorithm " << name << " did not complete";
        auto m = sim.getMetrics();
        EXPECT_EQ(m.deliveredPackets, 2) << "Algorithm " << name << " did not deliver all packets";
        EXPECT_EQ(m.lostPackets, 0) << "Algorithm " << name << " lost packets";
    }
}

// ==== Trace Mode ====

TEST_F(SimulatorStepTest, TraceModeInjectAndRun) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    sim.enableTraceMode(0.0, 0.0, 2.0, 0.0);
    EXPECT_TRUE(sim.isTraceModeEnabled());

    bool injected = sim.injectTracedPacket();
    EXPECT_TRUE(injected);

    bool completed = sim.run(100);
    EXPECT_TRUE(completed);
}

// ==== Export functions don't crash ====

TEST_F(SimulatorStepTest, ExportResultsDoesNotCrash) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    std::string resFile = "test_export_results_tmp.txt";
    EXPECT_NO_THROW(sim.exportResults(resFile));
    EXPECT_NO_THROW(sim.exportResults(resFile, 10, 5));
    EXPECT_NO_THROW(sim.exportResults(resFile, 10, 1, 2));
    EXPECT_NO_THROW(sim.exportResults(resFile, 10, 0.5));
    fs::remove(resFile);
}

TEST_F(SimulatorStepTest, ExportHeatmapDoesNotCrash) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");

    writeTraffic({{0, 0, 2, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    std::string heatmapFile = "test_heatmap_tmp.json";
    EXPECT_NO_THROW(sim.exportHeatmapData(heatmapFile));
    fs::remove(heatmapFile);
}

// ==== Trace Mode 2 ====

TEST_F(SimulatorStepTest, TraceMode2ExportsWork) {
    Graph g = loadTopo(LINEAR_TOPO);
    auto algo = std::make_unique<ShortestPathRouting>();
    Simulator sim(g, std::move(algo), "");
    sim.enableTraceMode2();

    writeTraffic({{0, 0, 2, 0}, {1, 2, 0, 0}});
    sim.loadTraffic(trafficFile_);
    sim.run(100);

    std::string pathsFile = "test_paths_tmp.txt";
    std::string congFile = "test_cong_tmp.txt";
    EXPECT_NO_THROW(sim.exportPacketPaths(pathsFile));
    EXPECT_NO_THROW(sim.exportCongestionLog(congFile));
    fs::remove(pathsFile);
    fs::remove(congFile);
}
