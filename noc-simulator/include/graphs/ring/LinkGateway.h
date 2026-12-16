#ifndef RING_LINK_GATEWAY_H
#define RING_LINK_GATEWAY_H

#include "fabric/DieLink.h"
#include "fabric/NocPort.h"
#include <algorithm>
#include <array>
#include <deque>
#include <memory>
#include <unordered_map>
#include <vector>

namespace ring {

class Bridge;
class DieEngine;
class LinkGateway;

// Transaction-level port of a TOP gateway (the COC IO_PORT, declared with
// `io=<port>` on the link line). A node bound to it sends transactions
// straight into the link and receives the inbound ones addressed to it; the
// gateway still does the flit / credit conversion.
class GatewayIoPort : public fabric::NocPort {
  public:
    GatewayIoPort(DieEngine &die, fabric::PortInfo info, int peerDie)
        : die_(die), info_(std::move(info)), peerDie_(peerDie) {}

    const fabric::PortInfo &info() const override { return info_; }
    bool canSend(fabric::Channel ch, int sub) const override;
    bool send(fabric::TxnPtr txn) override;
    void bindSink(fabric::PortSink *sink) override { sink_ = sink; }
    double costTo(const fabric::GlobalPortId &dst, fabric::Channel ch) const override;

    std::uint64_t txnsSent = 0, txnsDelivered = 0;

  private:
    friend class LinkGateway;
    friend class MultiRingFabric;
    DieEngine &die_;
    fabric::PortInfo info_;
    int peerDie_;
    fabric::PortSink *sink_ = nullptr;
    fabric::TxStage stage_;

    bool tryDeliver(fabric::TxnPtr &t, fabric::Tick now);
    bool idle() const;
};

// NoC side of one die-link port: the ring scheduler bridge of a BOTTOM 3DIO
// port, or the COC IO_PORT of a TOP 3DIO port (its members are the COC ring
// bridges; a COC node, if any, binds to the optional GatewayIoPort).
// Outbound it cuts complete transactions from its member bridges and its IO
// port into link flits under the link's credits; inbound it reassembles flits
// and hands each transaction to the IO port it is addressed to, or else to the
// member bridge with the lowest route cost to its destination.
class LinkGateway : public fabric::LinkPeer {
  public:
    LinkGateway(const fabric::DieLink &link, fabric::LinkPort &port, std::uint32_t flitBytes);

    void addMember(Bridge *b) {
        if (b && std::find(members_.begin(), members_.end(), b) == members_.end()) members_.push_back(b);
    }
    const std::vector<Bridge *> &members() const { return members_; }
    const fabric::DieLink &link() const { return link_; }
    std::uint32_t flitBytes() const { return flitBytes_; }
    void setIoPort(std::unique_ptr<GatewayIoPort> io);
    GatewayIoPort *ioPort() const { return io_.get(); }

    // Bridge -> link, die commit phase.
    bool canTake(const fabric::Transaction &t) const;
    void take(fabric::TxnPtr t);
    // Die commit phase: completed inbound transactions to the bridges, then
    // at most one outbound flit per (channel, sub).
    void commit(fabric::Tick now);
    bool idle() const;

    // LinkPeer (link evaluate phase)
    int credits(fabric::Channel ch, int sub) const override;
    void accept(fabric::LinkFlit f, fabric::Tick now) override;
    double costTo(const fabric::GlobalPortId &dst, fabric::Channel ch) const override;

    std::uint64_t txnsSent = 0, txnsReceived = 0;

  private:
    static constexpr int kMaxSub = fabric::TxStage::kMaxSub;
    static constexpr std::size_t kOutTxns = 64; // complete transactions waiting for the link (prevents bidirectional SLLC deadlock)
    static constexpr int kInFlits = 256;        // flits of complete transactions waiting for a bridge
    struct Active {
        fabric::TxnPtr txn;
        std::uint32_t next = 0, total = 0;
    };
    struct Ready {
        fabric::TxnPtr txn;
        std::uint32_t flits;
    };
    template <class T> using PerSub = std::array<std::array<T, kMaxSub>, fabric::kChannelCount>;

    const fabric::DieLink &link_;
    fabric::LinkPort &port_;
    std::uint32_t flitBytes_;
    std::vector<Bridge *> members_;
    std::unique_ptr<GatewayIoPort> io_;
    PerSub<std::deque<fabric::TxnPtr>> out_;
    PerSub<Active> active_;
    std::unordered_map<const fabric::Transaction *, std::uint32_t> arrived_;
    PerSub<std::deque<Ready>> ready_;
    PerSub<int> readyFlits_{};

    std::uint32_t flitsFor(const fabric::Transaction &t) const;
};

} // namespace ring

#endif
