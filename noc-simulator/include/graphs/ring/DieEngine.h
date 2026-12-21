#ifndef RING_DIE_ENGINE_H
#define RING_DIE_ENGINE_H

#include "fabric/FlitTrace.h"
#include "fabric/Kernel.h"
#include "fabric/Stats.h"
#include "graphs/ring/Bridge.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/policies/Mechanisms.h"
#include <cstdint>
#include <map>
#include <memory>
#include <ostream>
#include <set>
#include <unordered_set>
#include <vector>

namespace chi_interface {
class TSocCfg;
class TDaw;
}

namespace chi_public_modules {
class ChiModule;
}

namespace totem_v2_chi_ring {
class TMultiRing;
}

namespace ring {

class MultiRingFabric;
class LinkGateway;

struct InFlight {
    fabric::TxnPtr txn;
    std::uint32_t arrived = 0;
    std::uint32_t total = 0;
};

// Timing engine of one die: wraps totem_v2_chi_ring::TMultiRing (rings, NIs,
// highways, RBRG pairs, TBridge / TSchedulerBridge) in the die's NoC clock domain.
class DieEngine : public fabric::Clocked {
  public:
    DieEngine(MultiRingFabric &fab, const DieDef &def, const Mechanisms &mech);
    ~DieEngine() override;

    MultiRingFabric &fabric;
    const DieDef &def;
    const MultiRing &mr;
    const Mechanisms &mech;
    fabric::ClockDomain domain;

    void evaluate(fabric::Cycle cycle) override;
    void commit(fabric::Cycle cycle) override;

    const std::vector<std::unique_ptr<Bridge>> &bridges() const { return bridges_; }
    Bridge *bridge(std::uint32_t port) const;
    void addGateway(LinkGateway *g) { gateways_.push_back(g); }
    void addXbarGroup(std::vector<Bridge *> bridges, std::vector<LinkGateway *> gateways);

    totem_v2_chi_ring::TMultiRing &eslRing();
    const totem_v2_chi_ring::TMultiRing &eslRing() const;
    chi_interface::TSocCfg &eslSocCfg();
    const chi_interface::TSocCfg &eslSocCfg() const;
    chi_interface::TDaw &eslDaw();

    std::uint32_t localTarget(std::uint32_t srcPort, const fabric::GlobalPortId &dst, int ch,
                              int &rrCounter, std::uint64_t addr = 0) const;
    InFlight &inflight(const fabric::Transaction *t);
    void retire(const fabric::Transaction *t);
    fabric::Tick now() const;

    bool idle() const;
    std::int64_t staticSlots() const;
    std::int64_t liveNonStaticFlits() const;
    bool isDisabledD2d(int ring, int cs) const {
        return ring >= 0 && ring < static_cast<int>(disabledD2dMask_.size()) &&
               ((disabledD2dMask_[ring] >> cs) & 1ull) != 0;
    }
    bool hasPgPartner(std::uint32_t port) const;
    bool sameVgroupForDetour(std::uint32_t localD2dPort, const fabric::GlobalPortId &dst, int nextDie, int ch) const;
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
    struct XbarGroup {
        std::vector<Bridge *> bridges;
        std::vector<LinkGateway *> gateways;
        std::array<std::array<std::size_t, fabric::TxStage::kMaxSub>, fabric::kChannelCount> brRr{};
        std::array<std::array<std::size_t, fabric::TxStage::kMaxSub>, fabric::kChannelCount> gwRr{};
    };
    void forwardXbarGroups();
    struct EslState;
    std::unique_ptr<EslState> esl_;
    fabric::FlitTrace *flitTrace_ = nullptr;
    std::vector<std::unique_ptr<Bridge>> bridges_;
    std::vector<LinkGateway *> gateways_;
    std::vector<XbarGroup> xbarGroups_;
    std::map<std::uint32_t, Bridge *> bridgeByPort_;
    std::vector<std::uint64_t> disabledD2dMask_;
    std::set<std::uint32_t> disabledD2dPorts_;
    std::set<std::uint32_t> pgSllcPorts_;
    friend class MultiRingFabric;
};

} // namespace ring

#endif
