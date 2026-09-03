#include <gtest/gtest.h>
#include "test_mini_graph_fixture.h"
#include "TrafficGenerator.h"
#include "Graph.h"
#include "Packet.h"
#include <filesystem>
#include <fstream>
#include <set>
#include <algorithm>

namespace fs = std::filesystem;

// =============================================================================
// Test fixture using the mini diamond graph (5 nodes: Core, 2 Routers, MC + extra Core maybe)
// =============================================================================

class TrafficGenTest : public MiniGraphFixture {
protected:
    std::string trafficFile = "test_trafgen_tmp.txt";

    void TearDown() override {
        MiniGraphFixture::TearDown();
        fs::remove(trafficFile);
    }
};

// Also test with the linear graph for simpler cases
class TrafficGenLinearTest : public LinearGraphFixture {
protected:
    std::string trafficFile = "test_trafgen_linear_tmp.txt";

    void TearDown() override {
        LinearGraphFixture::TearDown();
        fs::remove(trafficFile);
    }
};

// =============================================================================
// loadPackets tests
// =============================================================================

TEST(TrafficGenLoadTest, LoadPacketsFromFile) {
    std::string tmpFile = "test_load_packets_tmp.txt";
    {
        std::ofstream f(tmpFile);
        f << "# comment line\n";
        f << "0 1 2 0\n";
        f << "1 2 3 5\n";
        f << "2 3 1 10\n";
    }

    auto packets = TrafficGenerator::loadPackets(tmpFile);
    EXPECT_EQ(packets.size(), 3u);
    EXPECT_EQ(packets[0].getId(), 0);
    EXPECT_EQ(packets[0].getSourceId(), 1);
    EXPECT_EQ(packets[0].getDestId(), 2);
    EXPECT_EQ(packets[0].getGenerationTime(), 0);

    EXPECT_EQ(packets[2].getId(), 2);
    EXPECT_EQ(packets[2].getGenerationTime(), 10);

    fs::remove(tmpFile);
}

TEST(TrafficGenLoadTest, LoadPacketsSkipsComments) {
    std::string tmpFile = "test_load_pkt_comments_tmp.txt";
    {
        std::ofstream f(tmpFile);
        f << "# Packets: packetId sourceId destId generationTime\n";
        f << "# more comments\n";
        f << "\n";
        f << "0 10 20 0\n";
    }
    auto packets = TrafficGenerator::loadPackets(tmpFile);
    EXPECT_EQ(packets.size(), 1u);
    fs::remove(tmpFile);
}

TEST(TrafficGenLoadTest, LoadPacketsThrowsOnMissingFile) {
    EXPECT_THROW(TrafficGenerator::loadPackets("nonexistent_traffic.txt"), std::runtime_error);
}

TEST(TrafficGenLoadTest, LoadPacketsEmptyFileReturnsEmpty) {
    std::string tmpFile = "test_load_empty_tmp.txt";
    {
        std::ofstream f(tmpFile);
        f << "# Only comments\n";
    }
    auto packets = TrafficGenerator::loadPackets(tmpFile);
    EXPECT_EQ(packets.size(), 0u);
    fs::remove(tmpFile);
}

// =============================================================================
// generatePackets (basic: numCycles, packetsPerPEPerCycle)
// =============================================================================

TEST_F(TrafficGenLinearTest, GeneratePacketsCreatesFile) {
    // Linear graph: Core(0) and MC(2) are PEs
    // CORE_TO_MEMORY: sources=Core, dests=MC
    TrafficGenerator::generatePackets(graph, trafficFile, 3, 1, TrafficPattern::CORE_TO_MEMORY);
    
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    // 1 source (Core), 3 cycles, 1 packet/PE/cycle = 3 packets
    EXPECT_EQ(packets.size(), 3u);
}

TEST_F(TrafficGenLinearTest, GeneratePacketsIdsAreSequential) {
    TrafficGenerator::generatePackets(graph, trafficFile, 2, 2, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    
    for (size_t i = 0; i < packets.size(); i++) {
        EXPECT_EQ(packets[i].getId(), static_cast<int>(i));
    }
}

TEST_F(TrafficGenLinearTest, GeneratePacketsCoreToMemorySourcesAreCores) {
    TrafficGenerator::generatePackets(graph, trafficFile, 5, 1, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    
    for (const auto& pkt : packets) {
        // Source should be Core(0) only
        EXPECT_EQ(pkt.getSourceId(), 0);
        // Dest should be MC(2) only
        EXPECT_EQ(pkt.getDestId(), 2);
    }
}

TEST_F(TrafficGenLinearTest, GeneratePacketsGenTimeMatchesCycle) {
    TrafficGenerator::generatePackets(graph, trafficFile, 5, 1, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    
    // Each cycle should produce 1 packet, gen times 0..4
    ASSERT_EQ(packets.size(), 5u);
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ(packets[i].getGenerationTime(), i);
    }
}

TEST_F(TrafficGenLinearTest, GeneratePacketsZeroCyclesNoPackets) {
    TrafficGenerator::generatePackets(graph, trafficFile, 0, 5, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    EXPECT_EQ(packets.size(), 0u);
}

// =============================================================================
// generatePackets (fractional: numerator/denominator)
// =============================================================================

TEST_F(TrafficGenLinearTest, FractionalRate1Over2InjectsEveryOtherCycle) {
    // 1 packet every 2 cycles, running for 10 cycles
    TrafficGenerator::generatePackets(graph, trafficFile, 10, 1, 2, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    
    // Should inject at cycles 0, 2, 4, 6, 8 = 5 cycles, 1 source, 1 packet = 5
    EXPECT_EQ(packets.size(), 5u);
    
    // Verify gen times are 0, 2, 4, 6, 8
    std::set<long long> genTimes;
    for (const auto& pkt : packets) genTimes.insert(pkt.getGenerationTime());
    EXPECT_TRUE(genTimes.count(0));
    EXPECT_TRUE(genTimes.count(2));
    EXPECT_TRUE(genTimes.count(4));
    EXPECT_FALSE(genTimes.count(1));
    EXPECT_FALSE(genTimes.count(3));
}

TEST_F(TrafficGenLinearTest, FractionalRate3Over1InjectsMultiplePerCycle) {
    // 3 packets per cycle per source
    TrafficGenerator::generatePackets(graph, trafficFile, 3, 3, 1, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    // 1 source, 3 cycles, 3 packets/source/cycle = 9
    EXPECT_EQ(packets.size(), 9u);
}

TEST_F(TrafficGenLinearTest, FractionalRateZeroDenominatorThrows) {
    EXPECT_THROW(
        TrafficGenerator::generatePackets(graph, trafficFile, 10, 1, 0, TrafficPattern::CORE_TO_MEMORY),
        std::runtime_error
    );
}

// =============================================================================
// generatePacketsWithRate
// =============================================================================

TEST_F(TrafficGenLinearTest, WithRateGeneratesPackets) {
    TrafficGenerator::generatePacketsWithRate(graph, trafficFile, 5, 1.0, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    // rate=1.0 means all sources inject every cycle
    // 1 source (Core), 5 cycles = 5 packets
    EXPECT_EQ(packets.size(), 5u);
}

TEST_F(TrafficGenLinearTest, WithRateZeroGeneratesNothing) {
    TrafficGenerator::generatePacketsWithRate(graph, trafficFile, 10, 0.0, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    // Rate 0 rounds to 0 injections
    EXPECT_EQ(packets.size(), 0u);
}

TEST_F(TrafficGenLinearTest, WithRateClampedAboveOne) {
    // Rate > 1.0 should be clamped to 1.0
    TrafficGenerator::generatePacketsWithRate(graph, trafficFile, 3, 2.0, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    // Clamped to 1.0: 1 source, 3 cycles = 3
    EXPECT_EQ(packets.size(), 3u);
}

// =============================================================================
// generatePacketsFixedTotal
// =============================================================================

TEST_F(TrafficGenLinearTest, FixedTotalGeneratesExactCount) {
    int cycles = TrafficGenerator::generatePacketsFixedTotal(
        graph, trafficFile, 5, 1.0, TrafficPattern::CORE_TO_MEMORY);
    
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    EXPECT_EQ(static_cast<int>(packets.size()), 5);
    EXPECT_GE(cycles, 1);
}

TEST_F(TrafficGenLinearTest, FixedTotalReturnsCorrectCycleCount) {
    // 1 source, rate=1.0 → 1 packet/cycle → need 10 cycles for 10 packets
    int cycles = TrafficGenerator::generatePacketsFixedTotal(
        graph, trafficFile, 10, 1.0, TrafficPattern::CORE_TO_MEMORY);
    
    EXPECT_EQ(cycles, 10);
}

TEST_F(TrafficGenLinearTest, FixedTotalZeroPacketsProducesEmpty) {
    int cycles = TrafficGenerator::generatePacketsFixedTotal(
        graph, trafficFile, 0, 1.0, TrafficPattern::CORE_TO_MEMORY);
    
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    EXPECT_EQ(packets.size(), 0u);
    EXPECT_EQ(cycles, 0);
}

// =============================================================================
// computePacketsPerCycle
// =============================================================================

TEST_F(TrafficGenLinearTest, ComputePacketsPerCycleRateOne) {
    // 1 source (Core), rate=1.0 → 1 packet/cycle
    int ppc = TrafficGenerator::computePacketsPerCycle(graph, 1.0, TrafficPattern::CORE_TO_MEMORY);
    EXPECT_EQ(ppc, 1);
}

TEST_F(TrafficGenLinearTest, ComputePacketsPerCycleRateZero) {
    int ppc = TrafficGenerator::computePacketsPerCycle(graph, 0.0, TrafficPattern::CORE_TO_MEMORY);
    EXPECT_EQ(ppc, 0);
}

TEST_F(TrafficGenLinearTest, ComputePacketsPerCycleClamps) {
    // Negative rate → clamped to 0
    int ppc = TrafficGenerator::computePacketsPerCycle(graph, -0.5, TrafficPattern::CORE_TO_MEMORY);
    EXPECT_EQ(ppc, 0);
}

// =============================================================================
// ALL_TO_ALL pattern
// =============================================================================

TEST_F(TrafficGenLinearTest, AllToAllPatternUsesAllPEs) {
    // Linear graph: Core(0) and MC(2) are PEs → both source and dest
    TrafficGenerator::generatePackets(graph, trafficFile, 10, 1, TrafficPattern::ALL_TO_ALL);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    
    // 2 sources, 10 cycles, 1 pkt/PE/cycle = 20 packets
    EXPECT_EQ(packets.size(), 20u);
    
    // No self-sends
    for (const auto& pkt : packets) {
        EXPECT_NE(pkt.getSourceId(), pkt.getDestId());
    }
}

TEST_F(TrafficGenLinearTest, AllToAllNoSelfSend) {
    TrafficGenerator::generatePacketsWithRate(graph, trafficFile, 50, 1.0, TrafficPattern::ALL_TO_ALL);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    
    for (const auto& pkt : packets) {
        EXPECT_NE(pkt.getSourceId(), pkt.getDestId())
            << "Self-send detected: packet " << pkt.getId()
            << " src=" << pkt.getSourceId() << " dst=" << pkt.getDestId();
    }
}

// =============================================================================
// Reproducibility (seed)
// =============================================================================

TEST_F(TrafficGenLinearTest, SameSeedProducesSameTraffic) {
    std::string file2 = "test_trafgen_seed2_tmp.txt";
    
    TrafficGenerator::generatePacketsWithRate(graph, trafficFile, 5, 0.5, TrafficPattern::ALL_TO_ALL, 123);
    TrafficGenerator::generatePacketsWithRate(graph, file2, 5, 0.5, TrafficPattern::ALL_TO_ALL, 123);
    
    auto p1 = TrafficGenerator::loadPackets(trafficFile);
    auto p2 = TrafficGenerator::loadPackets(file2);
    
    ASSERT_EQ(p1.size(), p2.size());
    for (size_t i = 0; i < p1.size(); i++) {
        EXPECT_EQ(p1[i].getSourceId(), p2[i].getSourceId());
        EXPECT_EQ(p1[i].getDestId(), p2[i].getDestId());
        EXPECT_EQ(p1[i].getGenerationTime(), p2[i].getGenerationTime());
    }
    
    fs::remove(file2);
}

TEST_F(TrafficGenLinearTest, DifferentSeedsProduceDifferentTraffic) {
    std::string file2 = "test_trafgen_diffseed_tmp.txt";
    
    TrafficGenerator::generatePacketsWithRate(graph, trafficFile, 20, 1.0, TrafficPattern::ALL_TO_ALL, 42);
    TrafficGenerator::generatePacketsWithRate(graph, file2, 20, 1.0, TrafficPattern::ALL_TO_ALL, 999);
    
    auto p1 = TrafficGenerator::loadPackets(trafficFile);
    auto p2 = TrafficGenerator::loadPackets(file2);
    
    ASSERT_EQ(p1.size(), p2.size());
    // With different seeds, at least some destinations should differ
    bool anyDiff = false;
    for (size_t i = 0; i < p1.size(); i++) {
        if (p1[i].getDestId() != p2[i].getDestId()) {
            anyDiff = true;
            break;
        }
    }
    EXPECT_TRUE(anyDiff);
    
    fs::remove(file2);
}

// =============================================================================
// Diamond graph has more PEs — test with Core(0) and MC(4)
// =============================================================================

TEST_F(TrafficGenTest, DiamondGraphCoreToMemory) {
    // Diamond: Core(0), Routers(1,2,3), MC(4)
    // CORE_TO_MEMORY: source=Core(0), dest=MC(4)
    TrafficGenerator::generatePackets(graph, trafficFile, 5, 2, TrafficPattern::CORE_TO_MEMORY);
    auto packets = TrafficGenerator::loadPackets(trafficFile);
    
    // 1 source × 5 cycles × 2 pkt/PE/cycle = 10
    EXPECT_EQ(packets.size(), 10u);
    
    for (const auto& pkt : packets) {
        EXPECT_EQ(pkt.getSourceId(), 0);
        EXPECT_EQ(pkt.getDestId(), 4);
    }
}
