#ifndef UTILS_H
#define UTILS_H

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

#define ASSERT(condition, message)                                             \
    do {                                                                       \
        if (!(condition)) {                                                    \
            std::cerr << "Assertion failed in " << __FILE__ << " at line "     \
                      << __LINE__ << " : " << #condition << ", " << message    \
                      << std::endl;                                            \
            std::abort();                                                      \
        }                                                                      \
    } while (0)

namespace utils {

using Cycle = std::int64_t;
static_assert(sizeof(Cycle) == 8, "Cycle must remain a 64-bit signed integer");

struct PropagationInfo {
    int injectionQueueSize = 0;
    int deflectionValue = 0;
};

const int INF = 1e9;

std::string trim(const std::string &s);

std::ofstream getFileStream(const std::string &file);

// WARNING: We assume that dir and (dir + 2) % 4 are opposite directions
enum Direction {
    East,
    North,
    West,
    South,
    None,
};

const std::vector<Direction> allDirections{
    East,
    North,
    West,
    South,
};

Direction opposite(Direction);

const std::vector<std::pair<const std::string, Direction>> stringDirectionPairs{
    {"East", East},
    {"North", North},
    {"West", West},
    {"South", South},
};

Direction directionFromString(const std::string &s);

std::string stringFromDirection(const Direction &type);

enum NodeType {
    LargeRouter,
    LargeRouterLeft,
    LargeRouterRight,
    Core,
    MemoryController,
    SmallRouter,
    UTurnRouter,
    UB,
    Dummy,
    MeshCore,
    MeshMC,
};

const std::vector<std::pair<const std::string, NodeType>> stringTypePairs{
    {"LargeRouter", LargeRouter},
    {"LargeRouterLeft", LargeRouterLeft},
    {"LargeRouterRight", LargeRouterRight},
    {"Core", Core},
    {"MemoryController", MemoryController},
    {"SmallRouter", SmallRouter},
    {"UTurnRouter", UTurnRouter},
    {"UB", UB},
    {"Dummy", Dummy},
    {"MeshCore", MeshCore},
    {"MeshMC", MeshMC},
};

NodeType nodeTypeFromString(const std::string &s);

std::string stringFromNodeType(const NodeType &type);

} // namespace utils
#endif
