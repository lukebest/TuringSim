#ifndef RING_BRIDGE_H
#define RING_BRIDGE_H

#include "fabric/NocPort.h"
#include "graphs/ring/Flit.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/MultiRing.h"
#include <array>
#include <deque>
#include <vector>

namespace ring {

class DieEngine;
class NetworkInterface;
class LinkGateway;

// Device <-> ring bridge (reference TBridge), 1x1 or 1x2. It is the
// fabric::NocPort a node binds to: it splits transactions into flits, picks
// the NI to inject into, reassembles arriving flits and delivers complete
// transactions to the bound sink. A bridge that is also a die gateway
// forwards transactions addressed to another die to its LinkGateway.
class Bridge : public fabric::NocPort {
  public:
    Bridge(DieEngine &die, const DeviceAttach &dev, fabric::PortInfo info);
    // Pace the device side at port.ghz instead of the die clock.
    void setDevicePort(const DevicePortDef &port, double nocGHz);

    // NocPort
    const fabric::PortInfo &info() const override { return info_; }
    bool canSend(fabric::Channel ch, int sub) const override;
    bool send(fabric::TxnPtr txn) override;
    void bindSink(fabric::PortSink *sink) override { sink_ = sink; }
    double costTo(const fabric::GlobalPortId &dst, fabric::Channel ch) const override;
    void setFlitInjectHook(fabric::NocPort::FlitInjectHook h) override { flitInjectHook_ = std::move(h); }

    // Gateway wiring (one link port per gateway bridge).
    void setGateway(LinkGateway *gw) { gateway_ = gw; }
    LinkGateway *gateway() const { return gateway_; }
    bool canAcceptForward(fabric::Channel ch, int sub) const;
    void acceptForward(fabric::TxnPtr txn); // from the gateway

    // Die engine phases (die clock).
    void inject(std::int64_t cycle);  // evaluate: flits -> NIs
    void drain(std::int64_t cycle);   // commit: NIs -> reassembly -> sink / link
    bool idle() const;

    const DeviceAttach &dev;
    // nis[leg][ch][sub]
    std::vector<std::array<std::vector<NetworkInterface *>, fabric::kChannelCount>> nis;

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
    fabric::TxStage stage_;
    std::array<std::array<Active, kMaxSub>, fabric::kChannelCount> active_{};
    std::array<std::array<std::deque<fabric::TxnPtr>, kMaxSub>, fabric::kChannelCount> fwdIn_;
    std::array<std::array<bool, kMaxSub>, fabric::kChannelCount> lastWasFwd_{};
    std::array<std::array<int, kMaxSub>, fabric::kChannelCount> niRR_{};
    // WRR accumulators for PG D2D SLLC detour (0=ha2ha, 1=ha2top, 2=3dio).
    std::array<std::array<std::array<int, 3>, kMaxSub>, fabric::kChannelCount> detourAcc_{};
    std::array<std::deque<fabric::TxnPtr>, fabric::kChannelCount> ready_;  // per-channel complete, waiting for sink
    std::array<std::deque<fabric::TxnPtr>, fabric::kChannelCount> toLink_; // per-channel complete, waiting for gateway
    LinkGateway *gateway_ = nullptr;
    fabric::NocPort::FlitInjectHook flitInjectHook_;

    // Device port pacing (setDevicePort); portMhz_ == 0 means the die clock.
    std::int64_t portMhz_ = 0, nocMhz_ = 0;
    int txDatFlits_ = 0, rxDatFlits_ = 0, compDataCost_ = 1;
    int txDatCredit_ = 0, rxReadCredit_ = 0, rxWriteCredit_ = 0;
    int txDatRr_ = 0, rxDatRr_ = 0;

    bool portCycle(std::int64_t cycle) const;
    bool startNext(int ch, int sub, std::int64_t cycle);
    int pickNi(Flit *f, int ch, int sub);
};

} // namespace ring

#endif
