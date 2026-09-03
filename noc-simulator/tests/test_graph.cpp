#include <gtest/gtest.h>
#include "Graph.h"
#include "TopologyGenerator.h"
#include <filesystem>

namespace fs = std::filesystem;

class GraphTest : public ::testing::Test {
protected:
    std::string topoFile = "test_topology_tmp.txt";

    void SetUp() override {
        Topology::generateTopology(topoFile, 1234, 1, 1, 1, true);
    }
    void TearDown() override {
        fs::remove(topoFile);
    }
};

TEST_F(GraphTest, LoadFromFile) {
    Graph g = Graph::loadFromFile(topoFile);
    EXPECT_GT(g.nodeCount(), 0u);
    EXPECT_GT(g.linkCount(), 0u);
}

TEST_F(GraphTest, NodeLookupById) {
    Graph g = Graph::loadFromFile(topoFile);
    Node* n = g.getNodeById(0);
    EXPECT_NE(n, nullptr);
    EXPECT_EQ(n->getId(), 0);
}

TEST_F(GraphTest, InvalidNodeReturnsNull) {
    Graph g = Graph::loadFromFile(topoFile);
    EXPECT_EQ(g.getNodeById(999999), nullptr);
}

TEST_F(GraphTest, ShortestPathsSelfZero) {
    Graph g = Graph::loadFromFile(topoFile);
    auto paths = g.computeShortestPaths();
    Node* n = g.getNodeById(0);
    ASSERT_NE(n, nullptr);
    EXPECT_EQ(paths[0][0], 0);
}

TEST_F(GraphTest, ThrowsOnMissingFile) {
    EXPECT_THROW(Graph::loadFromFile("nonexistent_topology.txt"), std::runtime_error);
}

TEST_F(GraphTest, MaxNodeIdConsistent) {
    Graph g = Graph::loadFromFile(topoFile);
    int maxId = g.maxNodeId();
    EXPECT_GE(maxId, 0);
    EXPECT_NE(g.getNodeById(maxId), nullptr);
}
