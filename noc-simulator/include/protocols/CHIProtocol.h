#ifndef CHI_PROTOCOL_H
#define CHI_PROTOCOL_H

#include "Metrics.h"
#include <sstream>
#include "Protocol.h"
#include "Simulator.h"
#include <memory>

class CHIProtocol : public Protocol {
  private:
    // needed because the routing algorihtm needs state now
    std::unique_ptr<RoutingAlgorithm> _ownerREQalgo, _ownerDATalgo,
        _ownerRSPalgo;
    std::unique_ptr<Arbiter> _ownerREQarb, _ownerDATarb, _ownerRSParb;

  public:
    Simulator REQ, DAT, RSP;

    Generator &gen;

    int repeat;

    enum PacketType {
        MEM_READ_REQ,
        MEM_WRITE_REQ,
        MEM_WRITE_DAT,
        MEM_READ_RSP,
        MEM_WRITE_BID
    };

    std::vector<PacketType> packetType;

    // Chain is either:
    //     - MEM_READ_REQ -> MEM_READ_RSP
    //     - MEM_WRITE_REQ -> MEM_WRITE_BID -> MEM_WRITE_DAT
    std::vector<int> nextInChain;
    std::vector<int> prevInChain;

    std::vector<int> validPacketIds;

    int pureGenerated = 0;
    int pureDelivered = 0;

    utils::Cycle currentCycle = 0;

    Metrics metrics;

    CHIProtocol(const Graph &g, const RoutingAlgorithmCreator &,
                const ArbiterCreator &, Generator &gen, int repeat,
                const std::string &resultsDirectory);

    ~CHIProtocol() override { std::cerr << "Deleted CHIProtocol" << std::endl; }

    void writeMetrics() override { metrics.writeToFile(); }

    inline std::string getName() const override {
        std::stringstream filenameStream;
        filenameStream << "CHIProtocol_" << REQ.g.getName() << '_'
                       << REQ.algo.getName() << '_' << REQ.arb.getName() << '_'
                       << gen.getName() << "_Repeat" << repeat;
        return filenameStream.str();
    }

    int generatePacket(int destination, int source, PacketType type);
    void step();
    void run() override;
};

#endif
