#ifndef GRAPH_FABRIC_H
#define GRAPH_FABRIC_H

#include "Arbiter.h"
#include "Graph.h"
#include "RoutingAlgorithm.h"
#include "Simulator.h"
#include "fabric/Fabric.h"
#include <array>
#include <deque>
#include <memory>
#include <unordered_map>
#include <vector>

// fabric::Fabric adapter for the existing grid topologies (Graph, Mesh,
// StripedMesh, TileGraph) on the existing bufferless deflection engine. The engine
// (Simulator / RoutingAlgorithm / Arbiter) is used unmodified: one Simulator
// instance per (channel, sub-channel), stepped once per fabric cycle.
//
// Mapping:
//  * ports: every `cores` node (role requester, type "Core") and every
//    `memoryControllers` node (role memory, type "MC"), die 0, port = node id
//  * a transaction becomes ceil(size / flitBytes) packets (DAT) or 1 packet
//  * credits: at most `injectionLimit` packets queued per node and channel
//  * delivery: the transaction is handed to the sink when its last packet
//    arrives; the deflection engine has no ejection back-pressure, so a sink
//    that refuses delivery is buffered inside the adapter
class GraphFabric : public fabric::Fabric {
  public:
    struct Params {
        double ghz = 1.0;
        int flitBytes = 64;
        int injectionLimit = 4;
        std::array<int, fabric::kChannelCount> subChannels{{1, 1, 1, 1}};
    };
    GraphFabric(const Graph &g, const RoutingAlgorithmCreator &algoc, const ArbiterCreator &arbc, Params p);
    ~GraphFabric() override;

    std::string name() const override { return "Graph_" + g_.getName(); }
    void elaborate(fabric::SimKernel &k) override;
    std::vector<fabric::NocPort *> ports() override;
    std::int64_t inFlight() const override { return inFlight_; }
    void collectStats(fabric::Stats &s) const override;

    class Port;
    class Engine;

  private:
    const Graph &g_;
    Params p_;
    std::vector<std::unique_ptr<RoutingAlgorithm>> algos_;
    std::vector<std::unique_ptr<Arbiter>> arbs_;
    // sims_[ch][sub]
    std::array<std::vector<std::unique_ptr<Simulator>>, fabric::kChannelCount> sims_;
    std::vector<std::unique_ptr<Port>> ports_;
    std::unordered_map<int, Port *> portByNode_;
    std::unique_ptr<Engine> engine_;
    fabric::SimKernel *kernel_ = nullptr;
    fabric::ClockDomain domain_;
    std::int64_t inFlight_ = 0;
    // per Simulator: packet id -> (transaction, remaining packets)
    struct Pending {
        fabric::TxnPtr txn;
        std::uint32_t remaining;
    };
    std::array<std::vector<std::unordered_map<int, std::shared_ptr<Pending>>>, fabric::kChannelCount> pidMap_;
    fabric::Accum netLatency_, deflections_;
    std::int64_t packets_ = 0;
    void step(fabric::Cycle c);
    friend class Port;
    friend class Engine;
};

#endif
