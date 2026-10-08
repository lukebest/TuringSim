#ifndef REQ_REP_PROTOCOL_H
#define REQ_REP_PROTOCOL_H

#include "Metrics.h"
#include <sstream>
#include "Protocol.h"
#include "Simulator.h"
#include <memory>

class ReqRepProtocol : public Protocol {
  private:
    // needed because the routing algorihtm needs state now
    std::vector<std::unique_ptr<RoutingAlgorithm>> _ownersAlgo;
    std::vector<std::unique_ptr<Arbiter>> _ownersArb;

  public:
    int nSims;
    std::vector<Simulator> sims;

    Generator &gen;

    int repeat;

    enum PacketType {
        READ_REQ,
        READ_REP,
        WRITE_REQ,
        WRITE_REP,
    };

    std::vector<int> targetSim;

    std::vector<PacketType> packetType;

    // Chain is either:
    //     - READ_REQ -> READ_REP
    //     - WRITE_REQ -> WRITE_REP
    std::vector<int> nextInChain;
    std::vector<int> prevInChain;

    std::vector<int> validPacketIds;

    int pureGenerated = 0;
    int pureDelivered = 0;

    utils::Cycle currentCycle = 0;

    Metrics metrics;

    ReqRepProtocol(int nSims, std::vector<int> targetSim, const Graph &g,
                   const RoutingAlgorithmCreator &, const ArbiterCreator &,
                   Generator &gen, int repeat,
                   const std::string &resultsDirectory);

    ~ReqRepProtocol() override = default;

    void writeMetrics() override { metrics.writeToFile(); }

    inline std::string getName() const override {
        std::stringstream filenameStream;
        filenameStream << "ReqRepProtocol";
        filenameStream << nSims;
        filenameStream << targetSim[0];
        filenameStream << targetSim[1];
        filenameStream << targetSim[2];
        filenameStream << targetSim[3];
        filenameStream << "_" << sims[0].g.getName() << '_'
                       << sims[0].algo.getName() << '_' << sims[0].arb.getName()
                       << '_' << gen.getName() << "_Repeat" << repeat;
        return filenameStream.str();
    }

    int generatePacket(int destination, int source, PacketType type);
    void step();
    void run() override;
};

#endif
