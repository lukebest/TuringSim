#include "TopologyGenerator.h"
#include "Component.h"
#include "Link.h"
#include "ProcessingElement.h"
#include "Router.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <vector>
/*
xy 2d mesh for Large Routers
1...y
.
.
.
x
*/
namespace Topology {

// Helper function to determine quadrant based on (x, y) coordinates
// Q1: Top-Left: x ∈ {1, 3, 4, 6, 7, 9, 10, 12}, y ∈ {1, 3, 4, 6, 7, 9}
// Q2: Top-Right: x ∈ {15, 17, 18, 20, 21, 23}, y ∈ {1, 3, 4, 6, 7, 9}
// Q3: Bottom-Left: x ∈ {1, 3, 4, 6, 7, 9, 10, 12}, y ∈ {12, 14, 15, 17, 18, 20}
// Q4: Bottom-Right: x ∈ {15, 17, 18, 20, 21, 23}, y ∈ {12, 14, 15, 17, 18, 20}
// Returns 0 for boundary/gap nodes
int determineQuadrant(double x, double y) {
    bool isLeftX = (x >= 1 && x <= 12);
    bool isRightX = (x >= 15 && x <= 23);
    bool isTopY = (y >= 1 && y <= 9);
    bool isBottomY = (y >= 12 && y <= 20);

    if (isLeftX && isTopY)
        return 1; // Q1: Top-Left
    if (isRightX && isTopY)
        return 2; // Q2: Top-Right
    if (isLeftX && isBottomY)
        return 3; // Q3: Bottom-Left
    if (isRightX && isBottomY)
        return 4; // Q4: Bottom-Right

    return 0; // Boundary or gap (y=0, y=10, y=11, y=21, x=0, x=13, x=14, x=24)
}

void removeNodeByCoordinates( // may only remove pe-s right now
    std::vector<std::shared_ptr<Component>> &components, double x, double y) {
    Node *nodeToRemove = nullptr;

    for (const auto &comp : components) {
        if (auto node = dynamic_cast<Node *>(comp.get())) {
            if (node->getX() == x && node->getY() == y) {
                nodeToRemove = node;
                break;
            }
        }
    }

    if (!nodeToRemove) {
        std::cerr << "Warning: No node found at coordinates (" << x << ", " << y
                  << "). Nothing removed." << std::endl;
        return;
    }

    // Update neighbors via helper
    for (auto &adj : nodeToRemove->getAdjacencyList()) {
        Node *neighbor = adj.first;
        neighbor->removeAdjacency(nodeToRemove);
    }

    components.erase(
        std::remove_if(components.begin(), components.end(),
                       [nodeToRemove](const std::shared_ptr<Component> &comp) {
                           if (auto link = dynamic_cast<Link *>(comp.get())) {
                               return link->getSource() == nodeToRemove ||
                                      link->getDestination() == nodeToRemove;
                           }
                           return false;
                       }),
        components.end());

    components.erase(
        std::remove_if(components.begin(), components.end(),
                       [nodeToRemove](const std::shared_ptr<Component> &comp) {
                           return comp.get() == nodeToRemove;
                       }),
        components.end());
}

void generateTopology(const std::string &filename, unsigned int /*seed*/,
                      int lrCycles, int srCycles, int uTurnCycles,
                      bool withUTurn, bool withExtraLinks, bool meshLikeFill) {
    std::ofstream outFile(filename);
    if (!outFile.is_open()) {
        std::cerr << "Error: Could not open file " << filename
                  << " for writing." << std::endl;
        return;
    }

    // Use a vector of smart pointers to hold polymorphic objects
    std::vector<std::shared_ptr<Component>> components;
    int currentId = 0;
    std::map<std::pair<double, double>, LargeRouter *>
        lrGrid; // Map (x,y) to LR node pointer
    std::map<std::pair<double, double>, UTurnRouter *>
        utGrid; // Map (x,y) to UTurnRouter node pointer

    auto createAndConnect = [&](Node *node1, Node *node2) {
        bool alreadyConnected = false;
        for (const auto &adj : node1->getAdjacencyList()) {
            if (adj.first == node2) {
                alreadyConnected = true;
                break;
            }
        }
        if (!alreadyConnected) {
            components.emplace_back(
                std::make_shared<Link>(currentId++, node1, node2, 0, false));
            node1->addAdjacency(node2,
                                dynamic_cast<Link *>(components.back().get()));
            components.emplace_back(
                std::make_shared<Link>(currentId++, node2, node1, 0, false));
            node2->addAdjacency(node1,
                                dynamic_cast<Link *>(components.back().get()));
        } else {
            // std::cerr << "Warning: Nodes " << node1->getId() << " and " <<
            // node2->getId() << " are already connected. Skipping link
            // creation." << std::endl;
        }
    };

    // --- 1. Generate Large Routers (LRs) on a grid from (1,1) ---

    for (double x : {1, 3, 4, 6, 7, 9, 10, 12}) {
        for (double y : {1, 3, 4, 6, 7, 9}) {
            int quadrant = determineQuadrant(x, y);
            components.emplace_back(std::make_shared<LargeRouter>(
                currentId++, x, y, lrCycles, false, quadrant));
            lrGrid[{x, y}] =
                dynamic_cast<LargeRouter *>(components.back().get());
        }
    }
    for (double x : {1, 3, 4, 6, 7, 9, 10, 12}) {
        for (double y : {12, 14, 15, 17, 18, 20}) {
            int quadrant = determineQuadrant(x, y);
            components.emplace_back(std::make_shared<LargeRouter>(
                currentId++, x, y, lrCycles, false, quadrant));
            lrGrid[{x, y}] =
                dynamic_cast<LargeRouter *>(components.back().get());
        }
    }
    for (double x : {15, 17, 18, 20, 21, 23}) {
        for (double y : {1, 3, 4, 6, 7, 9}) {
            int quadrant = determineQuadrant(x, y);
            components.emplace_back(std::make_shared<LargeRouter>(
                currentId++, x, y, lrCycles, false, quadrant));
            lrGrid[{x, y}] =
                dynamic_cast<LargeRouter *>(components.back().get());
        }
    }
    for (double x : {15, 17, 18, 20, 21, 23}) {
        for (double y : {12, 14, 15, 17, 18, 20}) {
            int quadrant = determineQuadrant(x, y);
            components.emplace_back(std::make_shared<LargeRouter>(
                currentId++, x, y, lrCycles, false, quadrant));
            lrGrid[{x, y}] =
                dynamic_cast<LargeRouter *>(components.back().get());
        }
    }
    // Connect LRs
    for (auto [key, value] : lrGrid) {
        double x = key.first;
        double y = key.second;
        std::vector<Node *> adjacents;
        if (lrGrid.count({x + 1, y}))
            adjacents.push_back(lrGrid.at({x + 1, y}));
        if (lrGrid.count({x - 1, y}))
            adjacents.push_back(lrGrid.at({x - 1, y}));
        if (lrGrid.count({x, y + 1}))
            adjacents.push_back(lrGrid.at({x, y + 1}));
        if (lrGrid.count({x, y - 1}))
            adjacents.push_back(lrGrid.at({x, y - 1}));
        for (auto a : adjacents)
            createAndConnect(lrGrid.at({x, y}), a);
    }

    // --- 2. Generate U-Turn Routers ---
    for (double x : {1, 3, 4, 6, 7, 9, 10, 12, 15, 17, 18, 20, 21, 23}) {
        for (double y : {0, 10, 11, 21}) {
            if (!withUTurn && (y == 10 || y == 11)) {
                // If U-Turn disabled:
                // For boundary routers (0, 21), just skip (they don't connect
                // two disconnected parts). For middle routers (10, 11), we must
                // bridge the gap between LR(9) and LR(12). We handle the
                // bridging only once (e.g. at y=10).
                if (y == 10) {
                    // Check if LRs exist at y=9 and y=12
                    if (lrGrid.count({x, 9}) && lrGrid.count({x, 12})) {
                        createAndConnect(lrGrid.at({x, 9}), lrGrid.at({x, 12}));
                    }
                }
                continue;
            }
            int quadrant = determineQuadrant(x, y);
            components.emplace_back(std::make_shared<UTurnRouter>(
                currentId++, x, y, uTurnCycles, false, quadrant));
            utGrid[{x, y}] =
                dynamic_cast<UTurnRouter *>(components.back().get());
            std::vector<Node *> adjacents;
            if (lrGrid.count({x, y + 1}))
                adjacents.push_back(lrGrid.at({x, y + 1}));
            if (utGrid.count({x, y - 1}))
                adjacents.push_back(utGrid.at({x, y - 1}));
            if (lrGrid.count({x, y - 1}))
                adjacents.push_back(lrGrid.at({x, y - 1}));

            for (auto a : adjacents)
                createAndConnect(utGrid.at({x, y}), a);
        }
    }
    for (double y : {1, 3, 4, 6, 7, 9, 12, 14, 15, 17, 18, 20}) {
        for (double x : {0, 13, 14, 24}) {
            if (!withUTurn && (x == 13 || x == 14)) {
                // Similar logic for horizontal
                // Boundary (0, 24) -> Skip
                // Middle (13, 14) -> Bridge LR(12) and LR(15)
                if (x == 13) {
                    if (lrGrid.count({12, y}) && lrGrid.count({15, y})) {
                        createAndConnect(lrGrid.at({12, y}),
                                         lrGrid.at({15, y}));
                    }
                }
                continue;
            }
            int quadrant = determineQuadrant(x, y);
            components.emplace_back(std::make_shared<UTurnRouter>(
                currentId++, x, y, uTurnCycles, false, quadrant));
            utGrid[{x, y}] =
                dynamic_cast<UTurnRouter *>(components.back().get());
            std::vector<Node *> adjacents;
            if (lrGrid.count({x + 1, y}))
                adjacents.push_back(lrGrid.at({x + 1, y}));
            if (utGrid.count({x - 1, y}))
                adjacents.push_back(utGrid.at({x - 1, y}));
            if (lrGrid.count({x - 1, y}))
                adjacents.push_back(lrGrid.at({x - 1, y}));

            for (auto a : adjacents)
                createAndConnect(utGrid.at({x, y}), a);
        }
    }

    if (withUTurn && withExtraLinks) {
        for (double x : {1, 3, 4, 6, 7, 9, 10, 12, 15, 17, 18, 20, 21, 23}) {
            for (double y : {0, 10, 11, 21}) {
                if (utGrid.count({x, y}) && utGrid.count({x - 1, y})) {
                    createAndConnect(utGrid.at({x, y}), utGrid.at({x - 1, y}));
                }
                if (utGrid.count({x, y}) && utGrid.count({x - 2, y})) {
                    createAndConnect(utGrid.at({x, y}), utGrid.at({x - 2, y}));
                }
                if (x == 15) {
                    if (utGrid.count({x, y}) && utGrid.count({x - 3, y})) {
                        createAndConnect(utGrid.at({x, y}),
                                         utGrid.at({x - 3, y}));
                    }
                }
            }
        }

        for (double x : {0, 13, 14, 24}) {
            for (double y : {1, 3, 4, 6, 7, 9, 12, 14, 15, 17, 18, 20}) {
                if (utGrid.count({x, y}) && utGrid.count({x, y - 1})) {
                    createAndConnect(utGrid.at({x, y}), utGrid.at({x, y - 1}));
                }
                if (utGrid.count({x, y}) && utGrid.count({x, y - 2})) {
                    createAndConnect(utGrid.at({x, y}), utGrid.at({x, y - 2}));
                }
                if (y == 12) {
                    if (utGrid.count({x, y}) && utGrid.count({x, y - 3})) {
                        createAndConnect(utGrid.at({x, y}),
                                         utGrid.at({x, y - 3}));
                    }
                }
            }
        }
    }

    // --- 3. Generate all SRs between LRs && generation of PEs---
    enum class EdgePos { Left, Top, Right, Bottom };
    auto placeCoreBlock = [&](double x, double y, bool isTopBlock) {
        Node *a = lrGrid.at({x, y});
        Node *b = lrGrid.at({x, y + 2});
        Node *c = lrGrid.at({x + 2, y + 2});
        Node *d = lrGrid.at({x + 2, y});

        // Determine quadrant for this block (use center coordinates)
        int blockQuadrant = determineQuadrant(x + 1, y + 1);

        // Small routers at mid-edges of the 2x2 LR square
        std::shared_ptr<SmallRouter> srT = std::make_shared<SmallRouter>(
            currentId++, x, y + 1, srCycles, false, blockQuadrant);
        std::shared_ptr<SmallRouter> srR = std::make_shared<SmallRouter>(
            currentId++, x + 1, y + 2, srCycles, false, blockQuadrant);
        std::shared_ptr<SmallRouter> srB = std::make_shared<SmallRouter>(
            currentId++, x + 2, y + 1, srCycles, false, blockQuadrant);
        std::shared_ptr<SmallRouter> srL = std::make_shared<SmallRouter>(
            currentId++, x + 1, y, srCycles, false, blockQuadrant);

        // Ring connections between LRs and SRs
        createAndConnect(a, srT.get());
        createAndConnect(srT.get(), b);
        createAndConnect(b, srR.get());
        createAndConnect(srR.get(), c);
        createAndConnect(c, srB.get());
        createAndConnect(srB.get(), d);
        createAndConnect(d, srL.get());
        createAndConnect(srL.get(), a);

        // Exception blocks where UB+Dummy are used and PEs are faulty
        auto isExceptionBlock = [&](double ex, double ey) {
            return (ex == 10 && ey == 7) || (ex == 10 && ey == 12) ||
                   (ex == 15 && ey == 7) || (ex == 15 && ey == 12);
        };

        const bool exception = isExceptionBlock(x, y);

        // Helper to create a PE with correct type, position, and faulty flag
        auto makePEForEdge =
            [&](EdgePos pos) -> std::shared_ptr<ProcessingElement> {
            bool faulty = exception; // only exception blocks have faulty PEs
            switch (pos) {
            case EdgePos::Top:
                if (exception)
                    return std::make_shared<Dummy>(currentId++, x + 0.5,
                                                   y + 1.0, 0, faulty,
                                                   blockQuadrant);
                return std::make_shared<Core>(currentId++, x + 0.5, y + 1.0, 0,
                                              faulty, blockQuadrant);
            case EdgePos::Bottom:
                if (exception)
                    return std::make_shared<Dummy>(currentId++, x + 1.5,
                                                   y + 1.0, 0, faulty,
                                                   blockQuadrant);
                return std::make_shared<Core>(currentId++, x + 1.5, y + 1.0, 0,
                                              faulty, blockQuadrant);
            case EdgePos::Right:
                if (exception)
                    return std::make_shared<UB>(currentId++, x + 1.0, y + 1.5,
                                                0, faulty, blockQuadrant);
                return std::make_shared<MemoryController>(
                    currentId++, x + 1.0, y + 1.5, 0, faulty, blockQuadrant);
            case EdgePos::Left:
                if (exception)
                    return std::make_shared<UB>(currentId++, x + 1.0, y + 0.5,
                                                0, faulty, blockQuadrant);
                return std::make_shared<MemoryController>(
                    currentId++, x + 1.0, y + 0.5, 0, faulty, blockQuadrant);
            }
            return nullptr;
        };

        // Determine which edges get PEs:
        // - Always Left and Right (MemoryControllers or UBs in exception)
        // - Top if top-block, Bottom if bottom-block (Core or Dummy in
        // exception)
        std::vector<EdgePos> peEdges = {EdgePos::Left, EdgePos::Right,
                                        isTopBlock ? EdgePos::Top
                                                   : EdgePos::Bottom};

        std::vector<std::shared_ptr<ProcessingElement>> pes;
        pes.reserve(peEdges.size());
        for (auto pos : peEdges) {
            auto pe = makePEForEdge(pos);
            switch (pos) {
            case EdgePos::Left:
                createAndConnect(srL.get(), pe.get());
                break;
            case EdgePos::Top:
                createAndConnect(srT.get(), pe.get());
                break;
            case EdgePos::Right:
                createAndConnect(srR.get(), pe.get());
                break;
            case EdgePos::Bottom:
                createAndConnect(srB.get(), pe.get());
                break;
            }
            pes.push_back(std::move(pe));
        }

        // Commit SRs and PEs to components
        components.push_back(std::move(srL));
        components.push_back(std::move(srT));
        components.push_back(std::move(srR));
        components.push_back(std::move(srB));
        for (auto &pe : pes)
            components.push_back(std::move(pe));
    };

    // Top blocks: place Core at Top; Left/Right are MemoryControllers (or UBs
    // in exceptions)
    for (double x : {1, 4, 7, 10, 15, 18, 21}) {
        for (double y : {1, 7, 15}) {
            placeCoreBlock(x, y, /*isTopBlock=*/true);
        }
    }

    // Bottom blocks: place Core at Bottom; Left/Right are MemoryControllers (or
    // UBs in exceptions)
    for (double x : {1, 4, 7, 10, 15, 18, 21}) {
        for (double y : {4, 12, 18}) {
            placeCoreBlock(x, y, /*isTopBlock=*/false);
        }
    }
    // --- 2D. Fill empty integer coordinates with UTurn routers (2D Mesh-Like)
    // ---
    if (meshLikeFill) {
        // Collect ALL occupied integer coordinates (to avoid placing on top of
        // anything)
        std::map<std::pair<int, int>, Node *> intGrid;
        for (auto &[key, val] : lrGrid)
            intGrid[{(int)key.first, (int)key.second}] = val;
        for (auto &[key, val] : utGrid)
            intGrid[{(int)key.first, (int)key.second}] = val;

        // Collect only UTurn router positions (the neighbor condition)
        std::map<std::pair<int, int>, UTurnRouter *> utIntGrid;
        for (auto &[key, val] : utGrid)
            utIntGrid[{(int)key.first, (int)key.second}] = val;

        // Pass 1: place a UTurn router at every empty integer coord
        //         that has at least one existing UTurn router neighbor at
        //         distance 1
        std::map<std::pair<int, int>, UTurnRouter *> newUtGrid;
        const std::pair<int, int> dirs[] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

        for (int ix = 0; ix <= 24; ++ix) {
            for (int iy = 0; iy <= 21; ++iy) {
                if (intGrid.count({ix, iy}))
                    continue; // already occupied by any node

                bool hasUtNeighbor = false;
                for (auto [dx, dy] : dirs) {
                    if (utIntGrid.count({ix + dx, iy + dy})) {
                        hasUtNeighbor = true;
                        break;
                    }
                }
                if (!hasUtNeighbor)
                    continue;

                int quadrant = determineQuadrant((double)ix, (double)iy);
                components.emplace_back(std::make_shared<UTurnRouter>(
                    currentId++, (double)ix, (double)iy, uTurnCycles, false,
                    quadrant));
                auto *newUt =
                    dynamic_cast<UTurnRouter *>(components.back().get());
                newUtGrid[{ix, iy}] = newUt;
                intGrid[{ix, iy}] = newUt;
            }
        }

        // Pass 2: create links between every pair of UTurn routers
        //         (old + new) that are exactly 1 apart
        std::map<std::pair<int, int>, Node *> allUt;
        for (auto &[key, val] : utGrid)
            allUt[{(int)key.first, (int)key.second}] = val;
        for (auto &[key, val] : newUtGrid)
            allUt[{key.first, key.second}] = val;

        for (auto &[pos, node] : allUt) {
            for (auto [dx, dy] : dirs) {
                auto it = allUt.find({pos.first + dx, pos.second + dy});
                if (it != allUt.end()) {
                    createAndConnect(node, it->second);
                }
            }
        }
    }

    std::unordered_map<int, int> idTranslation;

    int curTranslationId = 0;
    for (const auto &comp : components) {
        if (auto node = dynamic_cast<Node *>(comp.get())) {
            idTranslation[comp->getId()] = curTranslationId++;
        }
    }
    int numberOfNodes = curTranslationId;
    for (const auto &comp : components) {
        if (auto link = dynamic_cast<Link *>(comp.get())) {
            idTranslation[comp->getId()] = curTranslationId++;
        }
    }

    double maxX, maxY;
    for (const auto &comp : components) {
        if (auto node = dynamic_cast<Node *>(comp.get())) {
            maxX = std::max(maxX, node->getX());
            maxY = std::max(maxY, node->getY());
        }
    }

    // --- 3. Write everything to the file ---
    // First line of the file should have the number of nodes, maxX coordinate,
    // maxY coordinate
    outFile << numberOfNodes << ' ' << maxX << ' ' << maxY << std::endl;

    outFile << "# Nodes: type id x y cycles faulty quadrant" << std::endl;
    for (const auto &comp : components) {
        if (auto node = dynamic_cast<Node *>(comp.get())) {
            outFile << node->getType() << " " << idTranslation[node->getId()]
                    << " " << node->getX() << " " << node->getY() << " "
                    << node->getCycles() << " " << node->isFaulty() << " "
                    << node->getQuadrant() << std::endl;
        }
    }

    outFile << std::endl;
    outFile << "# Links: type id source_id destination_id cycles faulty"
            << std::endl;
    for (const auto &comp : components) {
        if (auto link = dynamic_cast<Link *>(comp.get())) {
            outFile << link->getType() << " " << idTranslation[link->getId()]
                    << " " << idTranslation[link->getSource()->getId()] << " "
                    << idTranslation[link->getDestination()->getId()] << " "
                    << link->getCycles() << " " << link->isFaulty()
                    << std::endl;
        }
    }

    outFile.close();
    std::cout << "Topology file '" << filename << "' generated successfully."
              << std::endl;
}

// ============================================================================
// 2D Mesh Topology Generator (11x11)
// ============================================================================
//
// Architecture:
//   - 121 LargeRouter nodes arranged in an 11x11 grid (the mesh fabric)
//   - Each router is connected to its right and bottom neighbor
//   - PEs (MCs / Cores) are attached as leaf nodes via 0-cost links
//
// Cost model ("transparent router shell"):
//   - Routers have 0 processing cycles (invisible pass-through)
//   - Router↔Router mesh links carry the hop cost (meshHopCycles, default 1)
//   - PE↔Router links have 0 cost (transparent injection/ejection)
//   → From the PE's perspective it's as if PEs ARE the 2D mesh nodes.
//     Path PE→R→R→R→PE costs exactly 2 mesh hops (the PE↔R hops are free).
//
// PE assignment (row-major node index = row * 11 + col):
//   nodes  0..75  → router + MemoryController PE  (76 MCs)
//   nodes 76..113 → router + Core PE              (38 Cores)
//   nodes 114..120 → bare router, no PE            (7 LargeRouters)
//
// The simulator requires Router nodes for transit routing — PEs cannot
// be intermediate hops.  Each PE has a dedicated transparent Router shell.
// ============================================================================

void generate2DMeshTopology(const std::string &filename, int meshHopCycles) {
    std::ofstream outFile(filename);
    if (!outFile.is_open()) {
        std::cerr << "Error: Could not open file " << filename
                  << " for writing." << std::endl;
        return;
    }

    const int ROWS = 11;
    const int COLS = 11;
    const int TOTAL_NODES = ROWS * COLS; // 121

    // ---------------------------------------------------------------
    // PE Type Assignment Table  (EASY TO CHANGE)
    //  0 = MemoryController,  1 = Core,  -1 = no PE (bare router)
    //
    // Pattern: MC, MC, Core repeating across 114 PE slots (row-major order)
    //   → 76 MCs + 38 Cores, then last 7 = bare router (no PE)
    // ---------------------------------------------------------------
    std::vector<int> peTypes(TOTAL_NODES, -1); // default no PE
    {
        int peSlot = 0;
        for (int i = 0; i < TOTAL_NODES && peSlot < 114; ++i, ++peSlot) {
            // Pattern: MC(0), MC(0), Core(1), MC, MC, Core, ...
            peTypes[i] = (peSlot % 3 == 2) ? 1 : 0;
        }
        // Remaining indices (114..120) stay -1 (bare router)
    }

    std::vector<std::shared_ptr<Component>> components;
    int currentId = 0;

    // Map (row, col) → LargeRouter pointer
    std::vector<std::vector<LargeRouter *>> routerGrid(
        ROWS, std::vector<LargeRouter *>(COLS, nullptr));

    // Helper: create bidirectional links with a given cycle cost
    auto createAndConnectWithCost = [&](Node *node1, Node *node2,
                                        int linkCycles) {
        // Directed link: node1 → node2
        components.emplace_back(std::make_shared<Link>(
            currentId++, node1, node2, linkCycles, false));
        node1->addAdjacency(node2,
                            dynamic_cast<Link *>(components.back().get()));
        // Directed link: node2 → node1
        components.emplace_back(std::make_shared<Link>(
            currentId++, node2, node1, linkCycles, false));
        node2->addAdjacency(node1,
                            dynamic_cast<Link *>(components.back().get()));
    };

    // --- 1. Create 121 LargeRouters in the grid (0-cycle transparent shells)
    // ---
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            double x = static_cast<double>(r);
            double y = static_cast<double>(c);
            // Router cycles = 0: the router is transparent, cost is on the mesh
            // links
            components.emplace_back(std::make_shared<LargeRouter>(
                currentId++, x, y, /*cycles=*/0, false, 0));
            routerGrid[r][c] =
                dynamic_cast<LargeRouter *>(components.back().get());
        }
    }

    // --- 2. Connect adjacent routers (mesh links carry the hop cost) ---
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            // Right neighbor
            if (c + 1 < COLS) {
                createAndConnectWithCost(routerGrid[r][c], routerGrid[r][c + 1],
                                         meshHopCycles);
            }
            // Down neighbor
            if (r + 1 < ROWS) {
                createAndConnectWithCost(routerGrid[r][c], routerGrid[r + 1][c],
                                         meshHopCycles);
            }
        }
    }

    // --- 3. Attach one PE to each router via 0-cost link (transparent
    // injection/ejection) ---
    int mcCount = 0, coreCount = 0, bareCount = 0;
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            int nodeIndex = r * COLS + c;
            if (peTypes[nodeIndex] == -1) {
                bareCount++;
                continue; // No PE for this router
            }

            // Place PE offset diagonally so it doesn't sit on Router↔Router
            // links
            double peX = static_cast<double>(r) + 0.3;
            double peY = static_cast<double>(c) + 0.3;

            std::shared_ptr<ProcessingElement> pe;
            switch (peTypes[nodeIndex]) {
            case 1: // Core
                pe = std::make_shared<Core>(currentId++, peX, peY, 0, false, 0);
                coreCount++;
                break;
            default: // 0 = MemoryController
                pe = std::make_shared<MemoryController>(currentId++, peX, peY,
                                                        0, false, 0);
                mcCount++;
                break;
            }

            // 0-cost link: PE↔Router hop is free (transparent)
            createAndConnectWithCost(routerGrid[r][c], pe.get(),
                                     /*linkCycles=*/0);
            components.push_back(std::move(pe));
        }
    }

    // --- 4. Write topology file ---
    outFile << "# Nodes: type id x y cycles faulty quadrant" << std::endl;
    for (const auto &comp : components) {
        if (auto node = dynamic_cast<Node *>(comp.get())) {
            outFile << node->getType() << " " << node->getId() << " "
                    << node->getX() << " " << node->getY() << " "
                    << node->getCycles() << " " << node->isFaulty() << " "
                    << node->getQuadrant() << std::endl;
        }
    }

    outFile << std::endl;
    outFile << "# Links: type id source_id destination_id cycles faulty"
            << std::endl;
    for (const auto &comp : components) {
        if (auto link = dynamic_cast<Link *>(comp.get())) {
            outFile << link->getType() << " " << link->getId() << " "
                    << link->getSource()->getId() << " "
                    << link->getDestination()->getId() << " "
                    << link->getCycles() << " " << link->isFaulty()
                    << std::endl;
        }
    }

    outFile.close();
    std::cout << "2D Mesh topology file '" << filename
              << "' generated successfully." << std::endl;
    std::cout << "  Grid: " << ROWS << "x" << COLS << " = " << TOTAL_NODES
              << " routers" << std::endl;
    std::cout << "  MCs: " << mcCount << ", Cores: " << coreCount
              << ", Bare routers: " << bareCount << std::endl;
    std::cout << "  Mesh hop cost: " << meshHopCycles
              << " cycles, PE<->Router: 0 cycles (transparent)" << std::endl;
}

// ============================================================================
// Mesh2DEx Topology Generator
// ============================================================================
//
// X rows x Y columns of cores, with U UTurn routers between adjacent cores.
// Total mesh: (X + (X-1)*U) rows x (Y + (Y-1)*U) columns.
// LargeRouters at core positions (each with Core PE), UTurnRouters in between.
// All nodes connected as a 2D mesh.
// ============================================================================

void generateMesh2DExTopology(const std::string &filename, int rows, int cols,
                              int uTurns, int lrCycles, int uTurnCycles,
                              int meshHopCycles) {
    std::ofstream outFile(filename);
    if (!outFile.is_open()) {
        std::cerr << "Error: Could not open file " << filename
                  << " for writing." << std::endl;
        return;
    }

    const int ROWS = rows + (rows - 1) * uTurns;
    const int COLS = cols + (cols - 1) * uTurns;
    const int STEP = uTurns + 1; // Step between core positions

    std::vector<std::shared_ptr<Component>> components;
    int currentId = 0;

    // Grid: [row][col] -> Node* (LargeRouter or UTurnRouter)
    std::vector<std::vector<Node *>> nodeGrid(
        ROWS, std::vector<Node *>(COLS, nullptr));

    auto createAndConnectWithCost = [&](Node *node1, Node *node2,
                                        int linkCycles) {
        bool alreadyConnected = false;
        for (const auto &adj : node1->getAdjacencyList()) {
            if (adj.first == node2) {
                alreadyConnected = true;
                break;
            }
        }
        if (!alreadyConnected) {
            components.emplace_back(std::make_shared<Link>(
                currentId++, node1, node2, linkCycles, false));
            node1->addAdjacency(node2,
                                dynamic_cast<Link *>(components.back().get()));
            components.emplace_back(std::make_shared<Link>(
                currentId++, node2, node1, linkCycles, false));
            node2->addAdjacency(node1,
                                dynamic_cast<Link *>(components.back().get()));
        }
    };

    // --- 1. Create routers at each grid position ---
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            double x = static_cast<double>(r);
            double y = static_cast<double>(c);
            bool isCorePos = (r % STEP == 0) && (c % STEP == 0);

            if (isCorePos) {
                components.emplace_back(std::make_shared<LargeRouter>(
                    currentId++, x, y, lrCycles, false, 0));
                nodeGrid[r][c] =
                    dynamic_cast<LargeRouter *>(components.back().get());
            } else {
                components.emplace_back(std::make_shared<UTurnRouter>(
                    currentId++, x, y, uTurnCycles, false, 0));
                nodeGrid[r][c] =
                    dynamic_cast<UTurnRouter *>(components.back().get());
            }
        }
    }

    // --- 2. Connect adjacent routers (2D mesh) ---
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (c + 1 < COLS) {
                createAndConnectWithCost(nodeGrid[r][c], nodeGrid[r][c + 1],
                                         meshHopCycles);
            }
            if (r + 1 < ROWS) {
                createAndConnectWithCost(nodeGrid[r][c], nodeGrid[r + 1][c],
                                         meshHopCycles);
            }
        }
    }

    // --- 3. Attach Core PE to each LargeRouter ---
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if ((r % STEP != 0) || (c % STEP != 0))
                continue;

            double peX = static_cast<double>(r) + 0.3;
            double peY = static_cast<double>(c) + 0.3;
            auto pe =
                std::make_shared<Core>(currentId++, peX, peY, 0, false, 0);
            createAndConnectWithCost(nodeGrid[r][c], pe.get(), 0);
            components.push_back(std::move(pe));
        }
    }

    // --- 4. Write topology file ---
    outFile << "# Nodes: type id x y cycles faulty quadrant" << std::endl;
    for (const auto &comp : components) {
        if (auto node = dynamic_cast<Node *>(comp.get())) {
            outFile << node->getType() << " " << node->getId() << " "
                    << node->getX() << " " << node->getY() << " "
                    << node->getCycles() << " " << node->isFaulty() << " "
                    << node->getQuadrant() << std::endl;
        }
    }
    outFile << std::endl;
    outFile << "# Links: type id source_id destination_id cycles faulty"
            << std::endl;
    for (const auto &comp : components) {
        if (auto link = dynamic_cast<Link *>(comp.get())) {
            outFile << link->getType() << " " << link->getId() << " "
                    << link->getSource()->getId() << " "
                    << link->getDestination()->getId() << " "
                    << link->getCycles() << " " << link->isFaulty()
                    << std::endl;
        }
    }
    outFile.close();

    std::cout << "Mesh2DEx topology file '" << filename
              << "' generated successfully." << std::endl;
    std::cout << "  Core grid: " << rows << "x" << cols << " with " << uTurns
              << " UTurn routers between cores" << std::endl;
    std::cout << "  Total mesh: " << ROWS << "x" << COLS << " routers"
              << std::endl;
}

} // namespace Topology
