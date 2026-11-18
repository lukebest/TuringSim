#ifndef RING_LINK_GATEWAY_H
#define RING_LINK_GATEWAY_H

#include "fabric/DieLink.h"
#include "fabric/NocPort.h"
#include <array>
#include <deque>
#include <unordered_map>
#include <vector>

namespace ring {

class Bridge;

// NoC side of one die-link port: the ring scheduler bridge of a BOTTOM 3DIO
// port, or the COC IO_PORT of a TOP 3DIO port (the COC itself is not
// modelled; its ring bridges are the members). Outbound it cuts complete
// transactions from its member bridges into link flits under the link's
// credits; inbound it reassembles flits and hands each transaction to the
// member bridge with the lowest route cost to its destination.
class LinkGateway : public fabric::LinkPeer {
  public:
    LinkGateway(const fabric::DieLink &link, fabric::LinkPort &port, std::uint32_t flitBytes);

    void addMember(Bridge *b) { members_.push_back(b); }
    const fabric::DieLink &link() const { return link_; }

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
    static constexpr std::size_t kOutTxns = 2; // complete transactions waiting for the link
    static constexpr int kInFlits = 4;         // flits of complete transactions waiting for a bridge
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
    PerSub<std::deque<fabric::TxnPtr>> out_;
    PerSub<Active> active_;
    std::unordered_map<const fabric::Transaction *, std::uint32_t> arrived_;
    PerSub<std::deque<Ready>> ready_;
    PerSub<int> readyFlits_{};

    std::uint32_t flitsFor(const fabric::Transaction &t) const;
};

} // namespace ring

#endif
