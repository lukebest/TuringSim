#ifndef RING_MULTI_RING_FABRIC_H
#define RING_MULTI_RING_FABRIC_H

#include "fabric/DieLink.h"
#include "fabric/Fabric.h"
#include "fabric/FlitTrace.h"
#include "graphs/ring/DieEngine.h"
#include "graphs/ring/LinkGateway.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/policies/Mechanisms.h"
#include "graphs/ring/esl/FcTrafficMixState.h"
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace ring {

enum class GatewaySelect { Interleave, Nearest };

// fabric::Fabric implementation for multi-die multi-ring chips (DV200 and any
// other chip described by a MultiDieTopology). Drives the ported ESL
// totem_v2_chi_ring::TMultiRing engine per die across fabric::DieLink links.
class MultiRingFabric : public fabric::Fabric {
  public:
    MultiRingFabric(std::shared_ptr<const MultiDieTopology> topo, Mechanisms mech,
                    GatewaySelect gw = GatewaySelect::Interleave);
    ~MultiRingFabric() override;

    std::string name() const override { return "MultiRing_" + topo_->name; }
    void elaborate(fabric::SimKernel &k) override;
    std::vector<fabric::NocPort *> ports() override { return ports_; }
    std::int64_t inFlight() const override { return inFlight_; }
    bool quiescent() const override;
    void collectStats(fabric::Stats &s) const override;
    void resetStats() override;
    void writeDetail(const std::string &dir, const std::string &tag) const override;

    const MultiDieTopology &topology() const { return *topo_; }
    const Mechanisms &mechanisms() const { return mech_; }
    GatewaySelect gatewaySelect() const { return gw_; }
    using TopLinkSelect = std::function<bool(int topDie, std::uint64_t addr, int &link, int &member)>;
    void setTopLinkSelect(TopLinkSelect fn) { topLinkSelect_ = std::move(fn); }
    const TopLinkSelect &topLinkSelect() const { return topLinkSelect_; }
    totem_v2_chi_ring::FcTrafficMixState &fcTrafficMix() { return fcTrafficMix_; }
    DieEngine &die(int id);
    fabric::SimKernel &kernel() const { return *kernel_; }
    const std::vector<Bridge *> &gateways(int d, int next) const;
    const std::vector<std::unique_ptr<fabric::DieLink>> &links() const { return links_; }
    const LinkGateway *ioGateway(const fabric::GlobalPortId &id) const;
    double linkCostHint() const { return linkCostHint_; }

    InFlight &inflight(const fabric::Transaction *t) { return inflight_[t]; }
    void retire(const fabric::Transaction *t) { inflight_.erase(t); }
    void onAccepted(const fabric::Transaction &) { inFlight_++; }
    void onDelivered(const fabric::Transaction &) { inFlight_--; }
    std::int64_t liveFlits() const;
    void setFlitTrace(fabric::FlitTrace *t);
    fabric::FlitTrace *flitTrace() const { return flitTrace_; }

  private:
    std::shared_ptr<const MultiDieTopology> topo_;
    Mechanisms mech_;
    GatewaySelect gw_;
    TopLinkSelect topLinkSelect_;
    fabric::FlitTrace *flitTrace_ = nullptr;
    std::vector<std::unique_ptr<DieEngine>> dies_;
    std::vector<std::unique_ptr<fabric::DieLink>> links_;
    std::vector<std::unique_ptr<LinkGateway>> linkGateways_;
    std::vector<fabric::NocPort *> ports_;
    std::map<std::pair<int, int>, std::vector<Bridge *>> gateways_;
    std::map<fabric::GlobalPortId, LinkGateway *> ioGateways_;
    std::unordered_map<const fabric::Transaction *, InFlight> inflight_;
    std::int64_t inFlight_ = 0;
    double linkCostHint_ = 0;
    fabric::SimKernel *kernel_ = nullptr;
    totem_v2_chi_ring::FcTrafficMixState fcTrafficMix_;
    void buildLink(const LinkDef &l);
    void buildDio3dLink(const LinkDef &l);
    void buildSllcLink(const LinkDef &l);
};

} // namespace ring

#endif
