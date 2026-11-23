#ifndef TRACE_PROTOCOL_H
#define TRACE_PROTOCOL_H

#include "Metrics.h"
#include "Protocol.h"
#include "Simulator.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <queue>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Executes a dependency DAG produced by the WSE-WG adapter.
// COMM ops become packets, COMPUTE ops are cycle timers, BARRIER ops are
// zero-duration sync points. An op fires when all its predecessors completed
// (so a successor of k packet ops waits for all k deliveries).
// COMM endpoints are logical units, placed on topology nodes by an optional
// mapping file (CSV "logical,physical"); without one, unit u is node u.
class TraceProtocol : public Protocol {
  public:
    enum class OpType : std::uint8_t { COMM, COMPUTE, BARRIER };

    struct CommEndpoints {
        int src;
        int dst;
    };

    struct Op {
        utils::Cycle fireCycle = -1;
        utils::Cycle endCycle = -1;
        // Only COMM uses endpoints; only COMPUTE uses a duration. Sharing
        // their storage keeps all cycle fields 64-bit without a per-op vector.
        union {
            utils::Cycle cycles = 0;
            CommEndpoints comm;
        };
        int pendingCount = 0; // predecessors not yet completed
        OpType type = OpType::BARRIER;
    };
    static_assert(sizeof(Op) <= 32, "TraceProtocol operation record grew");

    TraceProtocol(const std::string &dagFile, const std::string &mappingFile,
                  const Graph &g,
                  const RoutingAlgorithmCreator &algoc,
                  const ArbiterCreator &arbc, Generator &gen, int repeat,
                  const std::string &resultsDirectory);

    void step();
    void run() override;
    void writeMetrics() override;

    std::string getName() const override {
        std::string name = "TraceProtocol_" + dagName + '_' + sim.g.getName() +
                           '_' + sim.algo.getName() + '_' + sim.arb.getName() +
                           mappingTag;
        if (repeat > 0) // repeat 0 keeps the plain name (num_repeats=1 unchanged)
            name += "_Repeat" + std::to_string(repeat);
        return name;
    }

  private:
    void loadMapping(const std::string &path);
    void loadDag(const std::string &path);
    std::string_view uidName(int id) const;
    void fireOp(int id);
    void completeOp(int id);

    std::string dagName;
    std::string mappingTag; // empty for identity without a file; otherwise _Map<fingerprint>
    int repeat = 0;
    std::unique_ptr<RoutingAlgorithm> _algo;
    std::unique_ptr<Arbiter> _arb;
    Simulator sim;
    Metrics &metrics;

    // logical unit -> topology node (-1: not placed); the identity
    // permutation when no mapping file is given
    std::vector<int> mapping;

    std::vector<Op> ops;
    // Names are concatenated without terminators. Offsets delimit each name;
    // the byte buffer is immutable before any lookup string_views are formed.
    std::vector<char> uidBytes;
    std::vector<std::uint64_t> uidOffsets{0};
    // CSR adjacency: successors of id occupy [offsets[id], offsets[id + 1]).
    // Edge offsets are 64-bit even though individual operation ids are ints.
    std::vector<std::uint64_t> successorOffsets;
    std::vector<int> successors;
    std::vector<int> pidToOp;

    // (finishCycle, opId) min-heap of running COMPUTE ops
    std::priority_queue<std::pair<utils::Cycle, int>,
                        std::vector<std::pair<utils::Cycle, int>>,
                        std::greater<std::pair<utils::Cycle, int>>>
        computeDone;

    utils::Cycle currentCycle = 0;
    int completedOps = 0;
    int inFlight = 0;
    int runningComputes = 0;
    std::int64_t rootOps = 0;
    std::int64_t rootViolations = 0;
};

#endif
