#include <algorithm>
#include "MinimumAverageArbiter.h"
#include "Utils.h"

MinimumAverageArbiter::MinimumAverageArbiter(RoutingAlgorithm &algo)
    : Arbiter(algo) {

    std::array<int, 4> visited{0, 0, 0, 0};
    std::array<int, 4> possibility;
    int broken_derangement = 0;

    auto compute = [&](auto &&self, int x) -> void {
        if (x == 4) {
            permutations.push_back(possibility);
            if (broken_derangement == 0) {
                derangements.push_back(possibility);
            }
            return;
        }
        for (auto dir : utils::allDirections) {
            if (visited[dir])
                continue;
            visited[dir] = 1;
            possibility[x] = dir;
            broken_derangement += x == dir;
            self(self, x + 1);
            broken_derangement -= x == dir;
            visited[dir] = 0;
        }
    };
    compute(compute, 0);

    std::array<int, 4> allUTurn;
    allUTurn[utils::South] = utils::South;
    allUTurn[utils::North] = utils::North;
    allUTurn[utils::East] = utils::East;
    allUTurn[utils::West] = utils::West;

    std::array<int, 4> allForward;
    allForward[utils::South] = utils::North;
    allForward[utils::North] = utils::South;
    allForward[utils::East] = utils::West;
    allForward[utils::West] = utils::East;

    uTurnPossibilities.push_back(allForward);
    uTurnPossibilities.push_back(allUTurn);

    const auto val = [&](std::array<int, 4> poss) {
        int counter = 0;
        for (auto dir : utils::allDirections) {
            counter += poss[dir] == utils::opposite(dir);
        }
        return -counter;
    };

    std::sort(permutations.begin(), permutations.end(),
              [&](std::array<int, 4> &p1, std::array<int, 4> p2) {
                  return val(p1) < val(p2);
              });
    std::sort(derangements.begin(), derangements.end(),
              [&](std::array<int, 4> &p1, std::array<int, 4> p2) {
                  return val(p1) < val(p2);
              });
};

std::vector<int>
MinimumAverageArbiter::arbitrate(const std::vector<Packet> &packetStorage,
                                 const std::vector<int> &indices,
                                 int node) const {

    int nPackets = (int)indices.size();

    std::vector<std::array<int, 4>> options(nPackets);
    for (int i = 0; i < nPackets; i++) {
        int pid = indices[i];
        const auto &packet = packetStorage[pid];
        options[i] = algo.getPreferences(packet, node);
    }

    std::array<int, 4> visited{0, 0, 0, 0};

    for (int i = 0; i < nPackets; i++) {
        int pid = indices[i];
        const auto &packet = packetStorage[pid];
        ASSERT(!visited[utils::opposite(packet.previousDirection)],
               "Multiple packets coming from the same place at node " +
                   std::to_string(node));
        visited[utils::opposite(packet.previousDirection)] = 1;
    }

    int solutionCost = utils::INF;
    std::vector<int> solution(nPackets);
    std::vector<int> tmpSolution(nPackets);

    const auto *usefulPossibilities = &derangements;
    if (g.nodeType[node] == utils::MeshCore ||
        g.nodeType[node] == utils::MeshMC || nPackets == 3) {
        usefulPossibilities = &permutations;
    } else if (g.canUTurn(node)) {
        usefulPossibilities = &uTurnPossibilities;
    }

    for (const auto &possibility : *usefulPossibilities) {

        int cost = 0;
        bool impossible = false;

        for (int i = 0; i < nPackets; i++) {
            int pid = indices[i];
            const auto &packet = packetStorage[pid];

            int exitIdx =
                possibility[utils::opposite(packet.previousDirection)];

            if (options[i][exitIdx] == utils::INF) {
                impossible = true;
                break;
            }

            tmpSolution[i] = exitIdx;
            cost += options[i][exitIdx];
        }

        if (impossible)
            continue;

        if (cost < solutionCost) {
            solutionCost = cost;
            solution = tmpSolution;
        }
    }

    ASSERT(solutionCost != utils::INF,
           "Error in MinimumAverageArbiter arbiter : "
           "solution not found ! ");

    return solution;
};
