#ifndef ARBITER_H
#define ARBITER_H

#include "Packet.h"
#include "RoutingAlgorithm.h"
#include "Utils.h"
#include <string>
#include <vector>

class Arbiter;

using ArbiterCreator =
    std::function<std::unique_ptr<Arbiter>(RoutingAlgorithm &)>;

class Arbiter {
  public:
    RoutingAlgorithm &algo;
    const Graph &g;
    Arbiter(RoutingAlgorithm &algo) : algo(algo), g(algo.g){};
    virtual ~Arbiter() = default;
    virtual std::string getName() const { return "Arbiter"; }
    virtual std::vector<int> arbitrate(const std::vector<Packet> &,
                                       const std::vector<int> &, int) const {
        ASSERT(false, "Calling virtual arbitrate function");
    };
};

#endif
