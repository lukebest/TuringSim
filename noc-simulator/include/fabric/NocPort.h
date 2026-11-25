#ifndef FABRIC_NOC_PORT_H
#define FABRIC_NOC_PORT_H

#include "fabric/Time.h"
#include "fabric/Transaction.h"
#include <array>
#include <deque>
#include <functional>
#include <string>

namespace fabric {

// Role of a port inside a fabric. Traffic drivers bind by role so the same
// node/traffic configuration runs on any topology.
enum class Role { Requester, Memory, Forwarder, Other };
Role roleFromString(const std::string &s);
const char *roleName(Role r);

struct PortInfo {
    GlobalPortId id;
    std::string name;        // e.g. "die0.HA.0x200"
    std::string deviceType;  // e.g. "HA", "AIC", "Core"
    Role role = Role::Other;
    ClockDomain nocDomain;   // clock of the fabric side of this port
    std::uint32_t flitBytes = 64; // DAT bytes per flit on this fabric side
    std::array<int, kChannelCount> subChannels{{1, 1, 1, 1}};
};

// Receiving side, implemented by the node.
class PortSink {
  public:
    virtual ~PortSink() = default;
    // Called before deliver(); returning false back-pressures the fabric.
    virtual bool canAccept(const Transaction &) { return true; }
    // Called from the fabric's commit phase. `now` is the delivery time.
    virtual void deliver(TxnPtr txn, Tick now) = 0;
    // True if the node also wants the transactions that only pass through
    // its port (die gateways forward them to the next die otherwise).
    virtual bool takesTransit() const { return false; }
};

// The only NoC interface a node sees.
//
// Timing contract (independent of the node's clock and of evaluation order):
//  * send() stages the transaction in a per-(channel, sub) register; the
//    fabric consumes it on its first clock edge strictly after the send time.
//  * canSend() is false while the register is occupied (credit semantics).
//  * deliveries happen in the fabric's commit phase.
class NocPort {
  public:
    virtual ~NocPort() = default;
    virtual const PortInfo &info() const = 0;
    virtual bool canSend(Channel ch, int sub) const = 0;
    virtual bool send(TxnPtr txn) = 0; // false if !canSend
    virtual void bindSink(PortSink *sink) = 0;
    // Optional routing hint: static cost (fabric cycles) from this port to a
    // destination on the same fabric, used e.g. by multi-port nodes to pick
    // the best egress port. Negative = unreachable.
    virtual double costTo(const GlobalPortId &, Channel) const { return 0; }
    // Optional callback fired whenever a flit of a locally injected transaction
    // is accepted by the port's NI (used by srcfc_dfw write-beat tracking).
    using FlitInjectHook = std::function<void(const Transaction &)>;
    virtual void setFlitInjectHook(FlitInjectHook) {}
};

// Helper used by NocPort implementations: one staging register per
// (channel, sub) that is only visible to the fabric after the send tick.
class TxStage {
  public:
    static constexpr int kMaxSub = 4;
    bool empty(Channel ch, int sub) const { return !slot_[idx(ch)][sub].txn; }
    void put(TxnPtr t, Tick now) {
        auto &s = slot_[idx(t->channel)][t->subChannel];
        s.txn = std::move(t);
        s.when = now;
    }
    // Returns the staged transaction if it was sent strictly before `now`.
    const TxnPtr *peek(Channel ch, int sub, Tick now) const {
        const auto &s = slot_[idx(ch)][sub];
        if (!s.txn || s.when >= now)
            return nullptr;
        return &s.txn;
    }
    TxnPtr take(Channel ch, int sub) {
        auto &s = slot_[idx(ch)][sub];
        TxnPtr t = std::move(s.txn);
        s.txn.reset();
        return t;
    }

  private:
    struct Slot {
        TxnPtr txn;
        Tick when = 0;
    };
    std::array<std::array<Slot, kMaxSub>, kChannelCount> slot_{};
};

} // namespace fabric

#endif
