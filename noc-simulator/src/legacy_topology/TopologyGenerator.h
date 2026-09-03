#ifndef TOPOLOGY_GENERATOR_H
#define TOPOLOGY_GENERATOR_H

#include "Component.h"
#include <memory>
#include <string>
#include <vector>

namespace Topology {

/**
 * @brief Generates a complex topology file with different component types.
 *
 * The topology consists of a main grid of Large Routers (LRs) at integer
 * coordinates. Small Routers (SRs) in .5 coordinates between Large Routers(LRs)
 * are created to connect Processing Elements (Cores and MCs) in .25
 * coordinates. PEs for small routers are chosen randomly.
 *
 * @param filename The name of the output file.
 * @param seed The seed for the random number generator for reproducible
 * topologies.
 * @param lrCycles Cycle cost for decision inside a Large Router.
 * @param srCycles Cycle cost for decision inside a Small Router.
 */
void generateTopology(const std::string &filename, unsigned int seed,
                      int lrCycles, int srCycles, int uTurnCycles,
                      bool withUTurn = true, bool withExtraLinks = false,
                      bool meshLikeFill = false);

/**
 * @brief Generates an 11x11 2D Mesh topology with transparent router shells.
 *
 * Creates a regular 2D mesh grid of 121 LargeRouters (11 rows x 11 cols).
 * PEs (MCs / Cores) are attached as leaf nodes to 114 of the routers.
 * The remaining 7 routers are bare (no PE) — they only forward packets.
 *
 * Cost model ("transparent router shell"):
 *   - Routers have 0 processing cycles (invisible pass-through)
 *   - Router↔Router mesh links carry the hop cost (meshHopCycles)
 *   - PE↔Router links have 0 cost (transparent injection/ejection)
 *   → From the PE's perspective, PEs ARE the 2D mesh nodes.
 *
 * Default PE assignment (by row-major router index):
 *   indices  0..75  → MemoryController (76 MCs)
 *   indices 76..113 → Core             (38 Cores)
 *   indices 114..120 → bare router     (7 LargeRouters, no PE)
 *
 * @param filename The name of the output file.
 * @param meshHopCycles Cost per Router↔Router mesh link (default 1).
 */
void generate2DMeshTopology(const std::string &filename, int meshHopCycles = 1);

/**
 * @brief Generates a Mesh2DEx topology: X rows x Y columns of cores with U
 * UTurn routers between each pair of adjacent cores.
 *
 * Format: Mesh2DEx X Y U 0/1
 *   X = rows of cores
 *   Y = columns of cores
 *   U = UTurn routers between adjacent cores
 *   0/1 = enable/disable
 *
 * Total mesh size: (X + (X-1)*U) rows x (Y + (Y-1)*U) columns.
 * LargeRouters at core positions, each with a Core PE; UTurnRouters in between.
 */
void generateMesh2DExTopology(const std::string &filename, int rows, int cols,
                              int uTurns, int lrCycles = 1, int uTurnCycles = 1,
                              int meshHopCycles = 1);

} // namespace Topology

#endif // TOPOLOGY_GENERATOR_H
