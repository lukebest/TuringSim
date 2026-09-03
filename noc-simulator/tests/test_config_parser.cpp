#include <gtest/gtest.h>
#include "ConfigParser.h"
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

class ConfigParserTest : public ::testing::Test {
protected:
    std::string tmpFile;

    void SetUp() override {
        tmpFile = "test_config_tmp.txt";
    }
    void TearDown() override {
        fs::remove(tmpFile);
    }

    void writeConfig(const std::string& contents) {
        std::ofstream f(tmpFile);
        f << contents;
        f.close();
    }
};

TEST_F(ConfigParserTest, ParsesBasicConfig) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "traffic_pattern 0\n"
        "injection_mode 2\n"
        "enable_rtt 1\n"
        "WithUTurnRouters 1\n"
        "num_repeats 3\n"
        "warmup_cycles 100\n"
        "cooldown_max_cycles 200\n"
        "50000 0.6\n"
    );

    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 1u);
    EXPECT_EQ(cfg.enabledAlgorithms[0], "ShortestPathRouting");
    EXPECT_EQ(cfg.trafficPattern, TrafficPattern::ALL_TO_ALL);
    EXPECT_EQ(cfg.injectionMode, 2);
    EXPECT_TRUE(cfg.rttEnabled);
    EXPECT_TRUE(cfg.withUTurnEnabled);
    EXPECT_EQ(cfg.numRepeats, 3);
    EXPECT_EQ(cfg.warmupCycles, 100);
    EXPECT_EQ(cfg.cooldownMaxCycles, 200);
    EXPECT_EQ(cfg.scenarios.size(), 1u);
    EXPECT_EQ(cfg.scenarios[0].param1, 50000);
    EXPECT_DOUBLE_EQ(cfg.scenarios[0].rate, 0.6);
}

TEST_F(ConfigParserTest, RejectsUnknownAlgorithm) {
    writeConfig(
        "FakeAlgorithm 1\n"
        "50000 0.5\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

TEST_F(ConfigParserTest, RejectsInvalidInjectionMode) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 5\n"
        "50000 0.5\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

TEST_F(ConfigParserTest, RejectsRateOutOfRange) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
        "50000 1.5\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

TEST_F(ConfigParserTest, RejectsNoScenarios) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "injection_mode 1\n"
    );
    EXPECT_THROW(ConfigParser::parse(tmpFile), std::runtime_error);
}

TEST_F(ConfigParserTest, RejectsMissingFile) {
    EXPECT_THROW(ConfigParser::parse("nonexistent_config.txt"), std::runtime_error);
}

TEST_F(ConfigParserTest, CommentsAndBlankLinesIgnored) {
    writeConfig(
        "# This is a comment\n"
        "\n"
        "ShortestPathRouting 1\n"
        "injection_mode 2\n"
        "# Another comment\n"
        "50000 0.5\n"
    );

    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 1u);
    EXPECT_EQ(cfg.scenarios.size(), 1u);
}

TEST_F(ConfigParserTest, MultipleAlgorithms) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "GreedyManhattanRouting 1\n"
        "injection_mode 2\n"
        "50000 0.5\n"
    );

    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 2u);
}

TEST_F(ConfigParserTest, DisablingAlgorithm) {
    writeConfig(
        "ShortestPathRouting 1\n"
        "ShortestPathRouting 0\n"
        "GreedyManhattanRouting 1\n"
        "injection_mode 2\n"
        "50000 0.5\n"
    );

    SimulationConfig cfg = ConfigParser::parse(tmpFile);
    EXPECT_EQ(cfg.enabledAlgorithms.size(), 1u);
    EXPECT_EQ(cfg.enabledAlgorithms[0], "GreedyManhattanRouting");
}
