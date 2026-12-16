#ifndef FABRIC_ENDPOINT_H
#define FABRIC_ENDPOINT_H

#include "fabric/Kernel.h"
#include "fabric/NocPort.h"
#include <deque>
#include <functional>
#include <string>

namespace fabric {

class Fabric;

// Base for every node attached to a fabric. A node may own several ports
// (bind() is called once per port). Nodes include only fabric/ headers.
class Endpoint : public PortSink {
  public:
    explicit Endpoint(std::string name) : name_(std::move(name)) {}
    virtual ~Endpoint() = default;
    const std::string &name() const { return name_; }

    // Called by the binder before the simulation starts.
    virtual void attach(SimKernel &k, Fabric &f) {
        kernel_ = &k;
        fabric_ = &f;
    }
    virtual void bind(NocPort &port) { ports_.push_back(&port); }
    // Called once after all ports are bound.
    virtual void start() {}
    // True while the node still has work it intends to generate.
    virtual bool busy() const { return false; }

  protected:
    SimKernel *kernel_ = nullptr;
    Fabric *fabric_ = nullptr;
    std::vector<NocPort *> ports_;

  private:
    std::string name_;
};

// Cycle-accurate node: runs in its own clock domain with evaluate/commit.
// It talks to its NocPort(s) directly (canSend/send) every cycle.
class CycleEndpoint : public Endpoint, public Clocked {
  public:
    CycleEndpoint(std::string name, double ghz)
        : Endpoint(std::move(name)), ghz_(ghz) {}
    void attach(SimKernel &k, Fabric &f) override {
        Endpoint::attach(k, f);
        domain_ = k.addDomain(name() + "_clk", ghz_);
        k.addClocked(domain_, this);
    }
    const ClockDomain &domain() const { return domain_; }

  private:
    double ghz_;
    ClockDomain domain_;
};

// Transaction-level node: no clock. It submits transactions with a time stamp
// and is called back on arrival. TlmPortAdapter turns submit() into the
// credit-based NocPort protocol (one adapter per port), so TLM nodes never
// deal with credits or clock edges.
class TlmPortAdapter : public Clocked {
  public:
    // Called after a queued transaction leaves the adapter (port_.send accepted it).
    // Lets a TLM node wake up when back-pressure in front of the port drains.
    using SendCb = std::function<void(Channel, int, Tick)>;

    TlmPortAdapter(SimKernel &k, NocPort &p) : kernel_(k), port_(p) {
        k.addClocked(p.info().nocDomain, this);
    }
    // Queue a transaction for injection at or after time `when`.
    void submit(TxnPtr txn, Tick when);
    void setOnSend(SendCb cb) { onSend_ = std::move(cb); }
    std::size_t pending() const { return pending_; }
    std::size_t pending(Channel ch) const {
        std::size_t total = 0;
        const auto &subs = perChannel_[idx(ch)];
        for (const auto &q : subs) total += q.size();
        return total;
    }
    std::size_t effectivePending(Channel ch, Tick now) const {
        std::size_t total = 0;
        const auto &subs = perChannel_[idx(ch)];
        for (int sub = 0; sub < TxStage::kMaxSub; ++sub) {
            const auto &q = subs[sub];
            total += q.size();
            if (!q.empty() && q.front().when <= now && port_.canSend(ch, sub)) --total;
        }
        return total;
    }
    NocPort &port() { return port_; }

    void evaluate(Cycle) override;

  private:
    struct Item {
        Tick when;
        TxnPtr txn;
    };
    SimKernel &kernel_;
    NocPort &port_;
    SendCb onSend_;
    // One FIFO per (channel, sub) so a blocked channel never stalls another.
    std::size_t pending_ = 0;
    std::array<std::array<std::deque<Item>, TxStage::kMaxSub>, kChannelCount> perChannel_;
};

class TlmEndpoint : public Endpoint {
  public:
    using Endpoint::Endpoint;
    void bind(NocPort &port) override;

    // Inject `txn` through port `portIdx` no earlier than `when`.
    void submit(TxnPtr txn, Tick when, std::size_t portIdx = 0);
    std::size_t pendingSends() const;

    // Default delivery path for TLM nodes: forwards to onReceive at the
    // delivery time (already the current kernel time).
    void deliver(TxnPtr txn, Tick now) override { onReceive(std::move(txn), now); }
    virtual void onReceive(TxnPtr txn, Tick now) = 0;

  protected:
    std::vector<std::unique_ptr<TlmPortAdapter>> adapters_;
};

} // namespace fabric

#endif
