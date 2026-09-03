#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "Arbiter.h"
#include "Generator.h"
#include "Graph.h"
#include "RoutingAlgorithm.h"

class Protocol;

using ProtocolCreator = std::function<std::unique_ptr<Protocol>(
    const Graph &, const RoutingAlgorithmCreator &, const ArbiterCreator &,
    Generator &, int, const std::string &)>;

class Protocol {
  public:
    Protocol() = default;
    virtual ~Protocol() = default;
    Protocol(const Graph &, const RoutingAlgorithmCreator &,
             const ArbiterCreator &, Generator &, int, const std::string &);
    virtual std::string getName() const {
        ASSERT(false, "Calling virtual getName function of Protocol");
    }
    virtual void run() {
        ASSERT(false, "Calling virtual run() function of Protocol");
    }
    virtual void writeMetrics() {
        ASSERT(false, "Calling virtual writeMetrics() function of Protocol");
    };
};

#endif
