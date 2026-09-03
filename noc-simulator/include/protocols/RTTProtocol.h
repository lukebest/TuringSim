#ifndef RTT_PROTOCOL_H
#define RTT_PROTOCOL_H

// #include "Protocol.h"
// #include "Simulator.h"
// 
// class RTTProtocol : public Protocol {
//   private:
//     std::unique_ptr<RoutingAlgorithm> _ownerAlgo;
//     std::unique_ptr<Arbiter> _ownerArb;
// 
//   public:
//     const Graph &g;
//     RoutingAlgorithm &algo;
//     Arbiter &arb;
//     Simulator sim;
// 
//     Generator &gen;
// 
//     int repeat;
// 
//     std::vector<bool> isRTTPacket;
//     std::vector<int> rttCounterpart;
// 
//     int pureGenerated = 0;
//     int pureDelivered = 0;
// 
//     ~RTTProtocol() override = default;
// 
//     RTTProtocol(const Graph &g, const RoutingAlgorithmCreator &algoc,
//                 const ArbiterCreator &arbc, Generator &gen, int repeat);
// 
//     inline std::string getName() const override {
//         std::stringstream filenameStream;
//         filenameStream << "RTTProtocol_" << g.getName() << '_' << algo.getName()
//                        << '_' << arb.getName() << '_' << gen.getName()
//                        << "_Repeat" << repeat;
//         return filenameStream.str();
//     }
// 
//     int generatePacket(int destination, int source);
// 
//     void step();
//     void run() override;
// 
//     void writeStatistics(const std::string &resultsDirectory) const override;
// 
//     void writeHeatmap(const std::string &resultsDirectory) const override;
// 
//     void writeAnimation(const std::string &resultsDirectory,
//                         int animationBeginning,
//                         int animationEnd) const override;
// };

#endif
