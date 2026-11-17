#ifndef REQUEST_PROTOCOL_H
#define REQUEST_PROTOCOL_H

#include "Metrics.h"
#include <sstream>
#include "Protocol.h"
#include "Simulator.h"
#include <memory>

// Request-only protocol: a single network in which every generated packet is a
// request that is delivered once, with no reply. The Read/Write label from the
// generator is ignored (there is only one kind of packet). This is the simplest
// possible protocol and a stripped-down counterpart of ReqRepProtocol.
class RequestProtocol : public Protocol {
  private:
    // needed because the routing algorihtm needs state now
    std::unique_ptr<RoutingAlgorithm> _ownerAlgo;
    std::unique_ptr<Arbiter> _ownerArb;

  public:
    Simulator sim;

    Generator &gen;

    int repeat;

    int pureGenerated = 0;
    int pureDelivered = 0;

    utils::Cycle currentCycle = 0;

    Metrics &metrics;

    RequestProtocol(const Graph &g, const RoutingAlgorithmCreator &,
                    const ArbiterCreator &, Generator &gen, int repeat,
                    const std::string &resultsDirectory);

    ~RequestProtocol() override = default;

    void writeMetrics() override { metrics.writeToFile(); }

    inline std::string getName() const override {
        std::stringstream filenameStream;
        filenameStream << "RequestProtocol_" << sim.g.getName() << '_'
                       << sim.algo.getName() << '_' << sim.arb.getName() << '_'
                       << gen.getName() << "_Repeat" << repeat;
        return filenameStream.str();
    }

    void generatePacket(int destination, int source);
    void step();
    void run() override;
};

#endif
