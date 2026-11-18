#ifndef FABRIC_PROTOCOL_H
#define FABRIC_PROTOCOL_H

#include "Protocol.h"
#include "fabric/Fabric.h"
#include "fabric/Stats.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

// Traffic driver on top of any fabric::Fabric. The same spec runs on a grid
// topology (GraphFabric over the deflection engine) or on a multi-ring chip
// (MultiRingFabric). Config line:
//   FabricProtocol key=value ...
// keys (defaults in brackets):
//   rate [0.05]        request probability per requester cycle
//   requests [100]     requests per requester
//   read [1.0]         read fraction (rest are writes)
//   size [64]          bytes per read/write
//   outstanding [16]   max outstanding requests per requester
//   mem [tlm]          memory model: tlm | cycle
//   memNs [50]         memory latency
//   reqGHz [0]         requester clock (0 = clock of its fabric port)
//   requesters [0]     use at most N requester ports (0 = all)
//   memports [0]       hot spot: target only the first N memory ports (0 = all)
//   maxNs [1e7]        simulated-time limit (error if traffic did not drain)
//   mechanisms []      MultiRing only (ignored on grids): mechanism override
//   gateway [interleave] MultiRing only (ignored on grids): interleave | nearest
//   detail [0]         1 = write per-link load CSVs
struct FabricTrafficSpec {
    std::map<std::string, std::string> kv;
    static FabricTrafficSpec parse(const std::string &text);
    double num(const std::string &k, double def) const;
    std::string str(const std::string &k, const std::string &def) const;
    std::string tag() const; // short name used in output files
};

// Whitespace separated key=value tokens. Every key must be in `keys` or start
// with one of `prefixes`; errors are std::runtime_error prefixed with `who`.
std::map<std::string, std::string> parseKv(const std::string &text, const std::vector<std::string> &keys,
                                           const std::string &who, const std::vector<std::string> &prefixes = {});

// Writes <dir>/statistics_<name>.
void writeStats(const std::string &dir, const std::string &name, const fabric::Stats &s);

struct FabricRunResult {
    fabric::Stats stats;
    bool drained = false;
};

// Runs one experiment on an already constructed fabric.
FabricRunResult runFabricTraffic(fabric::Fabric &fab, const FabricTrafficSpec &spec, std::uint64_t seed,
                                 const std::string &resultsDir, const std::string &name);

// Protocol wrapper so FabricProtocol fits into the existing cartesian product
// for Graph topologies (algorithm / arbiter come from the combination).
class FabricProtocol : public Protocol {
  public:
    FabricProtocol(const FabricTrafficSpec &spec, const Graph &g, const RoutingAlgorithmCreator &algoc,
                   const ArbiterCreator &arbc, int repeat, const std::string &resultsDir);
    std::string getName() const override { return name_; }
    void run() override;
    void writeMetrics() override;

  private:
    FabricTrafficSpec spec_;
    const Graph &g_;
    RoutingAlgorithmCreator algoc_;
    ArbiterCreator arbc_;
    int repeat_;
    std::string dir_, name_;
    FabricRunResult result_;
};

// Runs FabricProtocol on a multi-ring system file (main.cpp, MultiRing token).
void runMultiRingExperiment(const std::string &systemPath, const FabricTrafficSpec &spec, int repeat,
                            const std::string &resultsDir);

#endif
