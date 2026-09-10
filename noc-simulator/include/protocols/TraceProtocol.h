#ifndef TRACE_PROTOCOL_H
#define TRACE_PROTOCOL_H

#include "Metrics.h"
#include "Protocol.h"
#include "Simulator.h"
#include <functional>
#include <memory>
#include <queue>
#include <string>
#include <utility>
#include <vector>

// Executes a dependency DAG produced by the WSE-WG adapter.
// COMM ops become packets, COMPUTE ops are cycle timers, BARRIER ops are
// zero-duration sync points. An op fires when all its predecessors completed
// (so a successor of k packet ops waits for all k deliveries).
class TraceProtocol : public Protocol {
  public:
    enum class OpType { COMM, COMPUTE, BARRIER };

    struct Op {
        OpType type;
        int src = -1;
        int dst = -1;
        int cycles = 0;
        int pendingCount = 0; // predecessors not yet completed
        std::vector<int> succs;
        int fireCycle = -1;
        int endCycle = -1;
    };

    TraceProtocol(const std::string &dagFile, const Graph &g,
                  const RoutingAlgorithmCreator &algoc,
                  const ArbiterCreator &arbc, Generator &gen, int repeat,
                  const std::string &resultsDirectory);

    void step();
    void run() override;
    void writeMetrics() override;

    std::string getName() const override {
        std::string name = "TraceProtocol_" + dagName + '_' + sim.g.getName() +
                           '_' + sim.algo.getName() + '_' + sim.arb.getName();
        if (repeat > 0) // repeat 0 keeps the plain name (num_repeats=1 unchanged)
            name += "_Repeat" + std::to_string(repeat);
        return name;
    }

  private:
    void loadDag(const std::string &path);
    void fireOp(int id);
    void completeOp(int id);

    std::string dagName;
    int repeat = 0;
    std::unique_ptr<RoutingAlgorithm> _algo;
    std::unique_ptr<Arbiter> _arb;
    Simulator sim;
    Metrics metrics;

    std::vector<Op> ops;
    std::vector<std::string> uids;
    std::vector<int> pidToOp;

    // (finishCycle, opId) min-heap of running COMPUTE ops
    std::priority_queue<std::pair<int, int>,
                        std::vector<std::pair<int, int>>,
                        std::greater<std::pair<int, int>>>
        computeDone;

    int currentCycle = 0;
    int completedOps = 0;
    int inFlight = 0;
    int runningComputes = 0;
};

#endif
