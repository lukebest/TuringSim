#ifndef RING_MULTI_RING_FABRIC_H
#define RING_MULTI_RING_FABRIC_H

#include "fabric/DieLink.h"
#include "fabric/Fabric.h"
#include "fabric/FlitTrace.h"
#include "graphs/ring/DieEngine.h"
#include "graphs/ring/LinkGateway.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/policies/Mechanisms.h"
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace ring {

enum class GatewaySelect { Interleave, Nearest };

// fabric::Fabric implementation for multi-die multi-ring chips (DV200 and any
// other chip described by a MultiDieTopology). Contains no chip-specific
// code: everything comes from the system / manyring / port / 3Dio files.
// Every system link is one fabric::DieLink (dio3d::Dio3d or sllc::SllcLink)
// whose ports are bound to LinkGateways on the two dies.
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
    // Top-die request -> local 3DIO. Returns false to keep the port hash.
    // `link` is the index in link-definition order (local 3DIO 0..7);
    // `member` is the port bit (0 = 0x40+2k, 1 = 0x41+2k).
    using TopLinkSelect = std::function<bool(int topDie, std::uint64_t addr, int &link, int &member)>;
    void setTopLinkSelect(TopLinkSelect fn) { topLinkSelect_ = std::move(fn); }
    const TopLinkSelect &topLinkSelect() const { return topLinkSelect_; }
    DieEngine &die(int id);
    fabric::SimKernel &kernel() const { return *kernel_; }
    // Gateway bridges of die `d` whose link leads to die `next`.
    const std::vector<Bridge *> &gateways(int d, int next) const;
    const std::vector<std::unique_ptr<fabric::DieLink>> &links() const { return links_; }
    // TOP gateway owning the IO port `id` (link `io=`), nullptr otherwise.
    const LinkGateway *ioGateway(const fabric::GlobalPortId &id) const;
    // Static penalty added to costs that cross a link (fabric cycles).
    double linkCostHint() const { return linkCostHint_; }

    InFlight &inflight(const fabric::Transaction *t) { return inflight_[t]; }
    void retire(const fabric::Transaction *t) { inflight_.erase(t); }
    void onAccepted(const fabric::Transaction &) { inFlight_++; }
    void onDelivered(const fabric::Transaction &) { inFlight_--; }
    std::int64_t liveFlits() const { return pool_.live(); }
    void setFlitTrace(fabric::FlitTrace *t);
    fabric::FlitTrace *flitTrace() const { return flitTrace_; }

  private:
    std::shared_ptr<const MultiDieTopology> topo_;
    Mechanisms mech_;
    GatewaySelect gw_;
    TopLinkSelect topLinkSelect_;
    FlitPool pool_;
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
    void buildLink(const LinkDef &l);
    void buildDio3dLink(const LinkDef &l);
    void buildSllcLink(const LinkDef &l);
};

} // namespace ring

#endif
