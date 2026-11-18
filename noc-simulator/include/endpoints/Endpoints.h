#ifndef ENDPOINTS_ENDPOINTS_H
#define ENDPOINTS_ENDPOINTS_H

#include "endpoints/Protocol.h"
#include "fabric/Endpoint.h"
#include "fabric/Fabric.h"
#include "fabric/Stats.h"
#include <deque>
#include <functional>
#include <map>
#include <random>
#include <unordered_map>
#include <vector>

// Reference node models. They depend only on fabric/ and work on any Fabric.
namespace endpoints {

// Shared completion statistics of all requesters.
struct RequestStats {
    fabric::Accum readLatencyNs, writeLatencyNs, injectDelayNs;
    std::int64_t readsIssued = 0, writesIssued = 0, readsDone = 0, writesDone = 0;
    std::map<std::int64_t, std::int64_t> cbusyHist;
    void write(fabric::Stats &s) const;
};

// Destination chooser: given the requester's port, returns a memory port.
using TargetPicker = std::function<fabric::GlobalPortId(std::mt19937_64 &, const fabric::GlobalPortId &)>;

// Cycle-accurate synthetic requester (AIC / core). Every cycle of its own
// clock it issues a new request with probability `rate` until `maxRequests`
// were issued; reads/writes by `readFraction`. Optionally keeps at most
// `outstanding` requests in flight. Handles the full read/write protocol.
class SyntheticRequester : public fabric::CycleEndpoint {
  public:
    struct Params {
        double ghz = 1.0;
        double rate = 0.1;
        double readFraction = 1.0;
        std::int64_t maxRequests = 1000;
        std::uint32_t size = 64;
        int outstanding = 64;
        std::uint64_t seed = 42;
    };
    SyntheticRequester(std::string name, Params p, TargetPicker pick, RequestStats &stats);

    void start() override;
    bool busy() const override;
    void evaluate(fabric::Cycle) override;
    void commit(fabric::Cycle) override;
    void deliver(fabric::TxnPtr txn, fabric::Tick now) override;

  private:
    struct Pending {
        bool read;
        fabric::GlobalPortId target;
        fabric::Tick created;
        fabric::Tick issued = -1;
    };
    Params p_;
    TargetPicker pick_;
    RequestStats &stats_;
    std::mt19937_64 rng_;
    std::uniform_real_distribution<double> uni_{0.0, 1.0};
    std::int64_t generated_ = 0;
    std::uint64_t nextId_ = 1;
    std::unordered_map<std::uint64_t, Pending> inflight_;
    std::deque<std::uint64_t> reqQueue_;              // waiting REQ
    std::deque<std::pair<std::uint64_t, fabric::GlobalPortId>> datQueue_; // write data to send
    std::deque<fabric::TxnPtr> arrived_;              // delivered this cycle
};

// Transaction-level memory (HA): answers after a fixed latency, models no
// bandwidth. Reads -> CompData; writes -> DBIDResp, then Comp on data.
class FixedLatencyMemory : public fabric::TlmEndpoint {
  public:
    FixedLatencyMemory(std::string name, double latencyNs) : TlmEndpoint(std::move(name)), latency_(latencyNs) {}
    void onReceive(fabric::TxnPtr txn, fabric::Tick now) override;
    bool busy() const override { return pendingSends() > 0; }
    std::int64_t requestsServed = 0;

  private:
    double latency_;
};

// Cycle-accurate variant of FixedLatencyMemory (same protocol, same
// latency, but runs in a clock domain and answers through canSend/send).
// Used to show that cycle-accurate and TLM nodes are interchangeable.
class CycleMemory : public fabric::CycleEndpoint {
  public:
    CycleMemory(std::string name, double ghz, int latencyCycles)
        : CycleEndpoint(std::move(name), ghz), latency_(latencyCycles) {}
    void evaluate(fabric::Cycle c) override;
    void deliver(fabric::TxnPtr txn, fabric::Tick now) override;
    bool busy() const override { return !work_.empty(); }
    std::int64_t requestsServed = 0;

  private:
    int latency_;
    fabric::Cycle cycle_ = 0;
    std::deque<std::pair<fabric::Cycle, fabric::TxnPtr>> work_; // (ready cycle, response)
    std::deque<std::pair<fabric::Cycle, fabric::TxnPtr>> incoming_; // (arrival cycle, request)
};

// Absorbs everything (devices that are present but not modelled).
class SinkEndpoint : public fabric::TlmEndpoint {
  public:
    using TlmEndpoint::TlmEndpoint;
    void onReceive(fabric::TxnPtr, fabric::Tick) override { absorbed++; }
    std::int64_t absorbed = 0;
};

// Binds endpoints to fabric ports by role. Ports with no explicit endpoint
// get a SinkEndpoint so the fabric always has a sink.
class NodeSet {
  public:
    explicit NodeSet(fabric::Fabric &f) : fabric_(f) {}
    template <class T, class... A> T &add(A &&...args) {
        auto p = std::make_unique<T>(std::forward<A>(args)...);
        T &ref = *p;
        nodes_.push_back(std::move(p));
        return ref;
    }
    // Take ownership of a node built elsewhere (e.g. by a factory).
    fabric::Endpoint &adopt(std::unique_ptr<fabric::Endpoint> e) {
        nodes_.push_back(std::move(e));
        return *nodes_.back();
    }
    void bind(fabric::Endpoint &e, fabric::NocPort &port);
    // Attach every node, bind, add sinks for unbound ports, start nodes.
    void finalize(fabric::SimKernel &k);
    bool busy() const;
    const std::vector<std::unique_ptr<fabric::Endpoint>> &nodes() const { return nodes_; }

  private:
    fabric::Fabric &fabric_;
    std::vector<std::unique_ptr<fabric::Endpoint>> nodes_;
    std::vector<std::pair<fabric::Endpoint *, fabric::NocPort *>> bindings_;
};

} // namespace endpoints

#endif
