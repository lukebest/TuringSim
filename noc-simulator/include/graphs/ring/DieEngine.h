#ifndef RING_DIE_ENGINE_H
#define RING_DIE_ENGINE_H

#include "fabric/Kernel.h"
#include "fabric/Stats.h"
#include "graphs/ring/Bridge.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/RingNet.h"
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace ring {

class MultiRingFabric;
class LinkGateway;

// In-flight bookkeeping shared by all dies of a fabric: flits only carry a
// raw Transaction*, the owning pointer and the arrival count live here.
struct InFlight {
    fabric::TxnPtr txn;
    std::uint32_t arrived = 0;
    std::uint32_t total = 0;
};

// Timing engine of one die: all ring networks (ring x channel x sub-channel),
// ring bridges (RBRG NI pairs) and device bridges, clocked in the die's NoC
// clock domain.
class DieEngine : public fabric::Clocked {
  public:
    DieEngine(MultiRingFabric &fab, const DieDef &def, const Mechanisms &mech, FlitPool &pool);

    MultiRingFabric &fabric;
    const DieDef &def;
    const MultiRing &mr;
    const Mechanisms &mech;
    FlitPool &pool;
    fabric::ClockDomain domain;

    void evaluate(fabric::Cycle cycle) override;
    void commit(fabric::Cycle cycle) override;

    RingNet &net(int ring, int ch, int sub) { return *nets_[ring][ch][sub]; }
    const std::vector<std::unique_ptr<Bridge>> &bridges() const { return bridges_; }
    Bridge *bridge(std::uint32_t port) const;
    // Link gateways on this die (owned by the fabric), driven in commit().
    void addGateway(LinkGateway *g) { gateways_.push_back(g); }

    // Local target for a transaction that has to reach `dst` from `srcPort`
    // on this die (the port itself or a gateway towards dst.die). `addr` is
    // the PA; 0 keeps the port-hash gateway choice.
    std::uint32_t localTarget(std::uint32_t srcPort, const fabric::GlobalPortId &dst, int ch,
                              int &rrCounter, std::uint64_t addr = 0) const;
    InFlight &inflight(const fabric::Transaction *t);
    void retire(const fabric::Transaction *t);
    fabric::Tick now() const;

    bool idle() const;
    std::int64_t staticSlots() const;
    bool isDisabledD2d(int ring, int cs) const {
        return ring >= 0 && ring < static_cast<int>(disabledD2dMask_.size()) &&
               ((disabledD2dMask_[ring] >> cs) & 1ull) != 0;
    }
    bool hasPgPartner(std::uint32_t port) const;
    std::uint32_t detourD2dPort(std::uint32_t srcPort, std::uint32_t origD2dPort, int nextDie, int ch) const;
    std::uint32_t detour3dioPort(std::uint32_t srcPort, std::uint32_t orig3dioPort, const fabric::GlobalPortId &dst,
                                 int nextDie, int ch) const;
    void collect(fabric::Stats &s, const std::string &prefix) const;
    void resetStats();
    void setFlitTrace(fabric::FlitTrace *t);
    fabric::FlitTrace *flitTrace() const { return flitTrace_; }
    void writeLinkLoad(std::ostream &out, std::int64_t cycles) const;
    std::int64_t cycles = 0;

  private:
    fabric::FlitTrace *flitTrace_ = nullptr;
    // nets_[ring][ch][sub]
    std::vector<std::array<std::vector<std::unique_ptr<RingNet>>, fabric::kChannelCount>> nets_;
    std::vector<std::unique_ptr<Bridge>> bridges_;
    std::vector<LinkGateway *> gateways_;
    std::map<std::uint32_t, Bridge *> bridgeByPort_;
    // aic3dioAllTgtEn: per ring, remote die -> CS / DOWN masks of gateway NIs
    std::vector<std::map<int, std::pair<std::uint64_t, std::uint64_t>>> gatewayMask_;
    std::map<std::uint32_t, int> gatewayPeerDie_;
    // Per ring CS bitmask of unconnected (PG) D2D_SLLC bridges.
    std::vector<std::uint64_t> disabledD2dMask_;
    std::set<std::uint32_t> disabledD2dPorts_;
    void buildNets();
    void buildRbrgs();
    void buildBridges();
    void expandTargets(Flit &f, int ring, bool atInject) const;
    friend class MultiRingFabric;
};

} // namespace ring

#endif
