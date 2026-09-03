#ifndef TEST_MINI_GRAPH_FIXTURE_H
#define TEST_MINI_GRAPH_FIXTURE_H

#include <gtest/gtest.h>
#include "Graph.h"
#include <fstream>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

/**
 * @brief Reusable test fixture providing a small hand-crafted graph.
 *
 * Topology (5 nodes, 8 directed links):
 *
 *       Core(0) at (0,0)
 *          |
 *      LargeRouter(1) at (1,0)
 *        /     \
 *   LargeRouter(2)  LargeRouter(3)
 *    at (2,-1)       at (2,1)
 *        \     /
 *   MemoryController(4) at (3,0)
 *
 * All links are bidirectional (2 directed links per edge), cost=1, no faulty.
 * All routers have 1 cycle processing cost.
 * Core and MC have 0 cycle cost (PEs).
 *
 * This gives a diamond where packets from Core(0)->MC(4) have two equal-cost paths:
 *   0->1->2->4  and  0->1->3->4
 */
class MiniGraphFixture : public ::testing::Test {
protected:
    std::string miniTopoFile = "test_mini_topo_tmp.txt";
    Graph graph;

    void SetUp() override {
        writeMiniTopology();
        graph = Graph::loadFromFile(miniTopoFile);
    }

    void TearDown() override {
        fs::remove(miniTopoFile);
    }

    void writeMiniTopology() {
        std::ofstream f(miniTopoFile);
        f << "# Nodes:\n";
        f << "Core 0 0.0 0.0 0 0\n";
        f << "LargeRouter 1 1.0 0.0 1 0\n";
        f << "LargeRouter 2 2.0 -1.0 1 0\n";
        f << "LargeRouter 3 2.0 1.0 1 0\n";
        f << "MemoryController 4 3.0 0.0 0 0\n";
        f << "# Links:\n";
        // Bidirectional edges: 0<->1, 1<->2, 1<->3, 2<->4, 3<->4
        f << "Link 0 0 1 1 0\n";  // Core->R1
        f << "Link 1 1 0 1 0\n";  // R1->Core
        f << "Link 2 1 2 1 0\n";  // R1->R2
        f << "Link 3 2 1 1 0\n";  // R2->R1
        f << "Link 4 1 3 1 0\n";  // R1->R3
        f << "Link 5 3 1 1 0\n";  // R3->R1
        f << "Link 6 2 4 1 0\n";  // R2->MC
        f << "Link 7 4 2 1 0\n";  // MC->R2
        f << "Link 8 3 4 1 0\n";  // R3->MC
        f << "Link 9 4 3 1 0\n";  // MC->R3
        f.close();
    }

    /**
     * Write a traffic file with specific packets.
     * Format: ID SourceID DestID GenerationTime
     */
    void writeTrafficFile(const std::string& path,
                          const std::vector<std::tuple<int,int,int,long long>>& packets) {
        std::ofstream f(path);
        for (const auto& [id, src, dst, gen] : packets) {
            f << id << " " << src << " " << dst << " " << gen << "\n";
        }
        f.close();
    }
};

/**
 * @brief Linear 3-node fixture for simplest possible tests.
 *
 * Topology:
 *   Core(0) at (0,0) <-> LargeRouter(1) at (1,0) <-> MemoryController(2) at (2,0)
 *
 * 2 bidirectional edges, 4 directed links, cost=1.
 */
class LinearGraphFixture : public ::testing::Test {
protected:
    std::string linearTopoFile = "test_linear_topo_tmp.txt";
    Graph graph;

    void SetUp() override {
        writeLinearTopology();
        graph = Graph::loadFromFile(linearTopoFile);
    }

    void TearDown() override {
        fs::remove(linearTopoFile);
    }

    void writeLinearTopology() {
        std::ofstream f(linearTopoFile);
        f << "# Nodes:\n";
        f << "Core 0 0.0 0.0 0 0\n";
        f << "LargeRouter 1 1.0 0.0 1 0\n";
        f << "MemoryController 2 2.0 0.0 0 0\n";
        f << "# Links:\n";
        f << "Link 0 0 1 1 0\n";
        f << "Link 1 1 0 1 0\n";
        f << "Link 2 1 2 1 0\n";
        f << "Link 3 2 1 1 0\n";
        f.close();
    }

    void writeTrafficFile(const std::string& path,
                          const std::vector<std::tuple<int,int,int,long long>>& packets) {
        std::ofstream f(path);
        for (const auto& [id, src, dst, gen] : packets) {
            f << id << " " << src << " " << dst << " " << gen << "\n";
        }
        f.close();
    }
};

/**
 * @brief Fixture with a UTurnRouter for testing U-turn specific logic.
 *
 * Topology:
 *   Core(0) <-> UTurnRouter(1) <-> LargeRouter(2) <-> MemoryController(3)
 *
 * Linear chain with a UTurnRouter in the middle.
 */
class UTurnGraphFixture : public ::testing::Test {
protected:
    std::string uturnTopoFile = "test_uturn_topo_tmp.txt";
    Graph graph;

    void SetUp() override {
        writeUTurnTopology();
        graph = Graph::loadFromFile(uturnTopoFile);
    }

    void TearDown() override {
        fs::remove(uturnTopoFile);
    }

    void writeUTurnTopology() {
        std::ofstream f(uturnTopoFile);
        f << "# Nodes:\n";
        f << "Core 0 0.0 0.0 0 0\n";
        f << "UTurnRouter 1 1.0 0.0 1 0\n";
        f << "LargeRouter 2 2.0 0.0 1 0\n";
        f << "MemoryController 3 3.0 0.0 0 0\n";
        f << "# Links:\n";
        f << "Link 0 0 1 1 0\n";
        f << "Link 1 1 0 1 0\n";
        f << "Link 2 1 2 1 0\n";
        f << "Link 3 2 1 1 0\n";
        f << "Link 4 2 3 1 0\n";
        f << "Link 5 3 2 1 0\n";
        f.close();
    }

    void writeTrafficFile(const std::string& path,
                          const std::vector<std::tuple<int,int,int,long long>>& packets) {
        std::ofstream f(path);
        for (const auto& [id, src, dst, gen] : packets) {
            f << id << " " << src << " " << dst << " " << gen << "\n";
        }
        f.close();
    }
};

#endif // TEST_MINI_GRAPH_FIXTURE_H
