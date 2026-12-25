#ifndef RING_BRIDGE_H
#define RING_BRIDGE_H

#include "fabric/NocPort.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/MultiRing.h"
#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace chi_interface {
class CHIPort;
}

namespace totem_v2_chi_ring {
class TBridge;
}

namespace ring {

class DieEngine;
class LinkGateway;

// Device <-> ring bridge wrapping the ported totem_v2_chi_ring::TBridge and
// chi_interface::CHIPort transport. Exposes the fixed fabric::NocPort interface
// and die-gateway forwarding while driving the ESL ring NIs underneath.
class Bridge : public fabric::NocPort {
  public:
    Bridge(DieEngine &die, const DeviceAttach &dev, fabric::PortInfo info);
    void setDevicePort(const DevicePortDef &port, double nocGHz);
    void setEslBinding(chi_interface::CHIPort *devPort, totem_v2_chi_ring::TBridge *eslBridge);
    totem_v2_chi_ring::TBridge *eslBridge() const { return eslBridge_; }
    chi_interface::CHIPort *devPort() const { return devPort_; }

    // NocPort
    const fabric::PortInfo &info() const override { return info_; }
    bool canSend(fabric::Channel ch, int sub) const override;
    bool send(fabric::TxnPtr txn) override;
    void bindSink(fabric::PortSink *sink) override { sink_ = sink; }
    double costTo(const fabric::GlobalPortId &dst, fabric::Channel ch) const override;
    void setFlitInjectHook(fabric::NocPort::FlitInjectHook h) override { flitInjectHook_ = std::move(h); }

    // Gateway wiring (one link port per gateway bridge, or shared D2D NIXbar gateways).
    void setGateway(LinkGateway *gw) { gateway_ = gw; }
    LinkGateway *gateway() const { return gateway_; }
    void setXbarGateways(std::vector<LinkGateway *> gws) { xbarGateways_ = std::move(gws); }
    const std::vector<LinkGateway *> &xbarGateways() const { return xbarGateways_; }
    bool hasToLink(int ch, int sub) const;
    const fabric::Transaction *peekToLink(int ch, int sub) const;
    fabric::TxnPtr popToLink(int ch, int sub);
    bool canAcceptForward(fabric::Channel ch, int sub) const;
    void acceptForward(fabric::TxnPtr txn);

    // Die engine phases (die clock).
    void commitBridgeOut();
    void drain(std::int64_t cycle);
    void inject(std::int64_t cycle);
    void commitDevOut();
    bool idle() const;

    const DeviceAttach &dev;

    std::uint64_t txnsInjected = 0, txnsDelivered = 0, txnsForwarded = 0;
    std::uint64_t detourFlits = 0;

  private:
    struct Active {
        fabric::TxnPtr txn;
        std::uint32_t next = 0, total = 0;
        std::uint32_t localPort = 0;
        const Route *route = nullptr;
        bool useDetour = false;
    };
    static constexpr int kMaxSub = fabric::TxStage::kMaxSub;
    static constexpr std::size_t kFwdDepth = 32;
    static constexpr std::size_t kOutCap = 32;

    DieEngine &die_;
    fabric::PortInfo info_;
    fabric::PortSink *sink_ = nullptr;
    chi_interface::CHIPort *devPort_ = nullptr;
    totem_v2_chi_ring::TBridge *eslBridge_ = nullptr;
    fabric::TxStage stage_;
    std::array<std::array<Active, kMaxSub>, fabric::kChannelCount> active_{};
    std::array<std::array<std::deque<fabric::TxnPtr>, kMaxSub>, fabric::kChannelCount> fwdIn_;
    std::array<std::array<bool, kMaxSub>, fabric::kChannelCount> lastWasFwd_{};
    std::array<std::array<int, kMaxSub>, fabric::kChannelCount> pendingRxCredits_{};
    // WRR accumulators for PG D2D SLLC detour (0=ha2ha, 1=ha2top, 2=3dio).
    std::array<std::array<std::array<int, 3>, kMaxSub>, fabric::kChannelCount> detourAcc_{};
    // Per-(channel, sub) round-robin cursor across V-ring D2D SLLC groups.
    std::array<std::array<int, kMaxSub>, fabric::kChannelCount> d2dRr_{};
    std::array<std::deque<fabric::TxnPtr>, fabric::kChannelCount> ready_;
    std::array<std::deque<fabric::TxnPtr>, fabric::kChannelCount> toLink_;
    LinkGateway *gateway_ = nullptr;
    std::vector<LinkGateway *> xbarGateways_;
    fabric::NocPort::FlitInjectHook flitInjectHook_;

    // Device port pacing (setDevicePort); portMhz_ == 0 means the die clock.
    std::int64_t portMhz_ = 0, nocMhz_ = 0;
    int txDatFlits_ = 0, rxDatFlits_ = 0, compDataCost_ = 1;
    int txDatCredit_ = 0, rxReadCredit_ = 0, rxWriteCredit_ = 0;
    int txDatRr_ = 0, rxDatRr_ = 0;

    bool portCycle(std::int64_t cycle) const;
    bool startNext(int ch, int sub, std::int64_t cycle);
};

} // namespace ring

#endif
