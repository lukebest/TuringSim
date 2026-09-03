#ifndef GENERATOR_H
#define GENERATOR_H

#include "Graph.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Generator;

using GeneratorCreator =
    std::function<std::unique_ptr<Generator>(const Graph &, int)>;

class Generator {
  public:
    enum RequestType { Read, Write };

    // Used to obtain the packets and nodes that need to be injected at a given
    // cycle
    std::vector<std::vector<std::tuple<int, int, RequestType>>>
        toGenerateAtCycle;

    virtual std::string getName() const { return "Generator"; }

    virtual ~Generator() = default;

    int generationLimit = 0;

    int totalGeneratedPackets = 0;

    void loadPacket(int destination, int node, RequestType type, int cycle) {
        if (cycle >= generationLimit) {
            toGenerateAtCycle.resize(cycle + 1);
            generationLimit = cycle + 1;
        }
        toGenerateAtCycle[cycle].push_back({destination, node, type});
        totalGeneratedPackets++;
    }
};

#endif
