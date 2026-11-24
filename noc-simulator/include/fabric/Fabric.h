#ifndef FABRIC_FABRIC_H
#define FABRIC_FABRIC_H

#include "fabric/Kernel.h"
#include "fabric/NocPort.h"
#include "fabric/Stats.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fabric {

// Topology-independent NoC interface. Every concrete NoC (the DV200 multi-ring
// engine, the legacy deflection mesh/torus engine, ...) implements this, so
// nodes and traffic drivers are written once and run on any of them.
class Fabric {
  public:
    virtual ~Fabric() = default;
    virtual std::string name() const = 0;

    // Create clock domains and register clocked parts with the kernel.
    virtual void elaborate(SimKernel &k) = 0;

    virtual std::vector<NocPort *> ports() = 0;
    NocPort *port(const GlobalPortId &id);
    NocPort *port(const std::string &name);
    std::vector<NocPort *> portsWithRole(Role r);

    // Number of transactions accepted but not yet delivered.
    virtual std::int64_t inFlight() const = 0;
    // True when nothing is in flight and no internal state still evolves
    // (e.g. ring placeholders still circulating). Runs end on this.
    virtual bool quiescent() const { return inFlight() == 0; }
    // Fabric-specific counters (written into the statistics file).
    virtual void collectStats(Stats &s) const = 0;
    // Reset cumulative counters (used at warmup -> measured boundary).
    virtual void resetStats() {}
    // Optional detailed dumps (link loads etc.).
    virtual void writeDetail(const std::string & /*dir*/, const std::string & /*tag*/) const {}

    std::uint64_t newTxnId() { return ++txnCounter_; }

  private:
    std::uint64_t txnCounter_ = 0;
    std::map<GlobalPortId, NocPort *> byId_;
    std::map<std::string, NocPort *> byName_;
    void buildIndex();
};

} // namespace fabric

#endif
