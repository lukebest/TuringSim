#include <gtest/gtest.h>
#include "ConfigParser.h"
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

class ConfigParserEdgeTest : public ::testing::Test {
protected:
    std::string tmpFile = "test_config_edge_tmp.txt";

    void TearDown() override {
        fs::remove(tmpFile);
    }

    void writeConfig(const std::string& contents) {
        std::ofstream f(tmpFile);
        f << contents;
        f.close();
    }
};

// =============================================================================
// Injection mode 0 (fractional: num/denom)
// =============================================================================

TEST_F(ConfigParserEdgeTest, InjectionMode0ParsesFractionalScenario) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 0\n"
        "50000 3 2\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.injectionMode, 0);
    ASSERT_EQ(cfg.scenarios.size(), 1u);
    EXPECT_EQ(cfg.scenarios[0].param1, 50000);
    EXPECT_EQ(cfg.scenarios[0].num, 3);
    EXPECT_EQ(cfg.scenarios[0].denom, 2);
}

TEST_F(ConfigParserEdgeTest, InjectionMode0RejectsDenomZero) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 0\n"
        "50000 1 0\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

// =============================================================================
// Injection mode 1 (rate, fixed cycles) vs mode 2 (rate, fixed total)
// =============================================================================

TEST_F(ConfigParserEdgeTest, InjectionMode1ParsesRate) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.injectionMode, 1);
    ASSERT_EQ(cfg.scenarios.size(), 1u);
    EXPECT_DOUBLE_EQ(cfg.scenarios[0].rate, 0.5);
}

TEST_F(ConfigParserEdgeTest, InjectionMode2ParsesRate) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 2\n"
        "10000 0.1\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.injectionMode, 2);
    ASSERT_EQ(cfg.scenarios.size(), 1u);
    EXPECT_DOUBLE_EQ(cfg.scenarios[0].rate, 0.1);
}

TEST_F(ConfigParserEdgeTest, InjectionMode1RejectsRateAboveOne) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 1.5\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

TEST_F(ConfigParserEdgeTest, InjectionMode1RejectsNegativeRate) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 -0.1\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

TEST_F(ConfigParserEdgeTest, BoundaryRateZero) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 0.0\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_DOUBLE_EQ(cfg.scenarios[0].rate, 0.0);
}

TEST_F(ConfigParserEdgeTest, BoundaryRateOne) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 1.0\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_DOUBLE_EQ(cfg.scenarios[0].rate, 1.0);
}

// =============================================================================
// Multiple scenarios
// =============================================================================

TEST_F(ConfigParserEdgeTest, MultipleScenarios) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 0.1\n"
        "50000 0.3\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.scenarios.size(), 3u);
    EXPECT_DOUBLE_EQ(cfg.scenarios[0].rate, 0.1);
    EXPECT_DOUBLE_EQ(cfg.scenarios[1].rate, 0.3);
    EXPECT_DOUBLE_EQ(cfg.scenarios[2].rate, 0.5);
}

// =============================================================================
// Traffic patterns
// =============================================================================

TEST_F(ConfigParserEdgeTest, TrafficPatternAllToAll) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "traffic_pattern 0\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.trafficPattern, TrafficPattern::ALL_TO_ALL);
}

TEST_F(ConfigParserEdgeTest, TrafficPatternCoreToMemory) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "traffic_pattern 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.trafficPattern, TrafficPattern::CORE_TO_MEMORY);
}

// =============================================================================
// RTT, topology toggles, repeats, warmup, cooldown
// =============================================================================

TEST_F(ConfigParserEdgeTest, RTTDisabledByDefault) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_FALSE(cfg.rttEnabled);
}

TEST_F(ConfigParserEdgeTest, RTTEnabled) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "enable_rtt 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_TRUE(cfg.rttEnabled);
}

TEST_F(ConfigParserEdgeTest, TopologyToggles) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "WithUTurnRouters 0\n"
        "WithoutUTurnRouters 1\n"
        "Mesh2D 1\n"
        "Mesh2DLike 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_FALSE(cfg.withUTurnEnabled);
    EXPECT_TRUE(cfg.withoutUTurnEnabled);
    EXPECT_TRUE(cfg.mesh2DEnabled);
    EXPECT_TRUE(cfg.mesh2DLikeEnabled);
}

TEST_F(ConfigParserEdgeTest, UTurnWithExtraLinks) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "UTurnWithExtraLinks 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_TRUE(cfg.uTurnWithExtraLinksEnabled);
}

TEST_F(ConfigParserEdgeTest, NumRepeats) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "num_repeats 5\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.numRepeats, 5);
}

TEST_F(ConfigParserEdgeTest, WarmupAndCooldown) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "warmup_cycles 200\n"
        "cooldown_max_cycles 500\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.warmupCycles, 200);
    EXPECT_EQ(cfg.cooldownMaxCycles, 500);
}

// =============================================================================
// Mesh2DEx configs
// =============================================================================

TEST_F(ConfigParserEdgeTest, Mesh2DExSingleConfig) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "Mesh2DEx 3 4 2 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_TRUE(cfg.mesh2DExEnabled);
    ASSERT_EQ(cfg.mesh2DExConfigs.size(), 1u);
    EXPECT_EQ(cfg.mesh2DExConfigs[0].rows, 3);
    EXPECT_EQ(cfg.mesh2DExConfigs[0].cols, 4);
    EXPECT_EQ(cfg.mesh2DExConfigs[0].uturns, 2);
}

TEST_F(ConfigParserEdgeTest, Mesh2DExMultipleConfigs) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "Mesh2DEx 3 3 1 1\n"
        "Mesh2DEx 5 5 2 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.mesh2DExConfigs.size(), 2u);
}

TEST_F(ConfigParserEdgeTest, Mesh2DExDisabledIfEnableZero) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "Mesh2DEx 3 3 1 0\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    // Mesh2DEx with enable=0 should not add a config
    EXPECT_EQ(cfg.mesh2DExConfigs.size(), 0u);
}

// =============================================================================
// Visualization flags
// =============================================================================

TEST_F(ConfigParserEdgeTest, VizFlagsDefault) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_FALSE(cfg.vizFrames);
    EXPECT_FALSE(cfg.vizHeatmap);
}

TEST_F(ConfigParserEdgeTest, VizFlagsEnabled) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "viz_frames 1\n"
        "viz_heatmap 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_TRUE(cfg.vizFrames);
    EXPECT_TRUE(cfg.vizHeatmap);
}

TEST_F(ConfigParserEdgeTest, UnknownVizKeysIgnored) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "viz_network_latency 1\n"
        "viz_throughput 1\n"
        "injection_mode 1\n"
        "50000 0.5\n"
    );
    // Should not throw — unknown viz_ keys are silently skipped
    EXPECT_NO_THROW(ConfigParser::parse(tmpFile));
}

// =============================================================================
// Commas as delimiters
// =============================================================================

TEST_F(ConfigParserEdgeTest, CommasReplacedWithSpaces) {
    writeConfig(
        "ShortestPathRouting,1\n"
        "injection_mode,1\n"
        "50000,0.5\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 1u);
    EXPECT_EQ(cfg.scenarios.size(), 1u);
}

// =============================================================================
// Inline comments
// =============================================================================

TEST_F(ConfigParserEdgeTest, InlineCommentsStripped) {
    writeConfig(
        "ShortestPathRouting 1 # enable shortest path\n"
        "injection_mode 1 # use rate mode\n"
        "50000 0.5 # scenario 1\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 1u);
    EXPECT_EQ(cfg.scenarios.size(), 1u);
}

// =============================================================================
// All known algorithms can be enabled
// =============================================================================

TEST_F(ConfigParserEdgeTest, AllKnownAlgorithmsRecognized) {
    const auto& algos = ConfigParser::knownAlgorithms();
    EXPECT_GE(algos.size(), 6u);
    
    // Build config enabling all
    std::string content;
    for (const auto& a : algos) {
        content += a + " 1\n";
    }
    content += "injection_mode 1\n50000 0.5\n";
    
    writeConfig(content);
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), algos.size());
}

// =============================================================================
// Scenario param1 must be positive
// =============================================================================

TEST_F(ConfigParserEdgeTest, RejectsZeroParam1) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "0 0.5\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

TEST_F(ConfigParserEdgeTest, RejectsNegativeParam1) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "-100 0.5\n"
    );
    // Negative number starts with '-', not a digit — may or may not parse as scenario
    // The parser uses std::isdigit on first char, so '-' won't match numeric line parsing
    // This means it would be treated as a config key and fail differently
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

// =============================================================================
// Windows-style CRLF line endings
// =============================================================================

TEST_F(ConfigParserEdgeTest, HandlesWindowsCRLF) {
    // Write with explicit \r\n
    std::ofstream f(tmpFile, std::ios::binary);
    f << "ShortestPathRouting 1\r\n"
      << "injection_mode 1\r\n"
      << "50000 0.5\r\n";
    f.close();
    
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 1u);
}

// =============================================================================
// Empty/whitespace-only lines
// =============================================================================

TEST_F(ConfigParserEdgeTest, HandlesExcessiveWhitespace) {
    writeConfig(
        "\n"
        "   \n"
        "\t\n"
        "ShortestPathRouting 1\n"
        "\n"
        "injection_mode 1\n"
        "\n\n\n"
        "50000 0.5\n"
        "\n"
    );
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 1u);
}

// =============================================================================
// Trace mode scenario exemption
// =============================================================================

TEST_F(ConfigParserEdgeTest, TraceModeAllowsNoScenarios) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "trace_mode 1\n"
        "trace_src 0.0 0.0\n"
        "trace_dst 1.0 1.0\n"
    );
    // trace_mode != 0 should allow no scenarios
    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.scenarios.size(), 0u);
}
