#include <algorithm>
#include "DirectionalArbiter.h"

DirectionalArbiter::DirectionalArbiter(RoutingAlgorithm &algo,
                                       const std::string &orderS)
    : Arbiter(algo), orderS(orderS) {

    std::string reference = "ESWN";

    order = std::vector<int>(4, -1);
    for (int i = 0; i < 4; i++) {
        int idx = -1;
        for (int j = 0; j < 4; j++) {
            if (reference[j] == orderS[i]) {
                idx = j;
                break;
            }
        }
        ASSERT(idx != -1, "Character not in DirectionalArbiter string");
        order[idx] = i;
    }

    preference = std::vector<std::vector<int>>(4, std::vector<int>(4));
    preference[0][2] = 0;
    preference[0][3] = 1;
    preference[0][1] = 2;
    preference[1][3] = 0;
    preference[1][2] = 1;
    preference[1][0] = 2;
    preference[2][0] = 0;
    preference[2][1] = 1;
    preference[2][3] = 2;
    preference[3][1] = 0;
    preference[3][0] = 1;
    preference[3][2] = 2;
}

std::vector<int>
DirectionalArbiter::arbitrate(const std::vector<Packet> &packetStorage,
                              const std::vector<int> &wrongIndices,
                              int node) const {

    int nPackets = wrongIndices.size();

    std::vector<int> eswnIndices = wrongIndices;
    std::sort(eswnIndices.begin(), eswnIndices.end(), [&](int i, int j) {
        return order[(packetStorage[i].previousDirection + 2) % 4] <
               order[(packetStorage[j].previousDirection + 2) % 4];
    });

    std::vector<int> hasBeenChosen(4);

    std::vector<std::vector<std::array<int, 3>>> packetOptions(
        eswnIndices.size());

    for (int i = 0; i < nPackets; i++) {

        int pid = eswnIndices[i];
        auto tmp = algo.getPreferences(packetStorage[pid], node);

        for (int j = 0; j < 4; j++) {
            packetOptions[i].push_back(
                {tmp[j],
                 preference[(packetStorage[pid].previousDirection + 2) % 4][j],
                 j});
        }

        std::sort(packetOptions[i].begin(), packetOptions[i].end());
    }

    int solutionCost = utils::INF;
    std::vector<int> solution;

    int tieCounter = 0;
    int cost = 0;
    std::vector<int> currentCandidate(nPackets);

    auto rec = [&](auto &&self, int i) -> void {
        if (i == nPackets) {

            if (cost < solutionCost) {
                solutionCost = cost;
                solution = currentCandidate;
                tieCounter = 1;
            } else if (cost == solutionCost) {
                tieCounter++;
            }
            return;
        }

        int actualIdx = -1;
        for (int k = 0; k < nPackets; k++) {
            if (eswnIndices[i] == wrongIndices[k]) {
                actualIdx = k;
                break;
            }
        }
        ASSERT(actualIdx != -1, "Packet index not found");

        for (int optIdx = 0; optIdx < 4; optIdx++) {

            if (packetOptions[i][optIdx][0] == utils::INF)
                continue;

            auto [optionCost, prefValue, dir] = packetOptions[i][optIdx];

            if (hasBeenChosen[dir])
                continue;

            cost += optionCost;

            currentCandidate[actualIdx] = dir;
            hasBeenChosen[dir] = 1;

            self(self, i + 1);

            hasBeenChosen[dir] = 0;
            cost -= optionCost;
        }
    };

    rec(rec, 0);
    ASSERT(solutionCost != utils::INF, "Solution not found in " + getName());

    return solution;
}
