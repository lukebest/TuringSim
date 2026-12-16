#ifndef TRACE_FLIT_PROTOCOL_H
#define TRACE_FLIT_PROTOCOL_H

#include "Arbiter.h"
#include "Graph.h"
#include "Metrics.h"
#include "Protocol.h"
#include "RoutingAlgorithm.h"
#include "Simulator.h"
#include "fabric/Stats.h"
#include "fabric/Transaction.h"
#include "memsim/api/MemParams.h"
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Replays the per-flit trace of the ESL model (noc_hook NOC_FLIT_PKT /
// NOC_FLIT_EXC, docs/dv200_external_impl/11_af01_trace_and_perf.md) on the
// NoC of the external implementation. The DAG `TraceProtocol` only carries
// `OP COMM dst src` and cannot express a flit trace, so this format is
// separate: every trace flit becomes one packet and keeps its injection time
// and both endpoints, which makes flit counts, routing distribution and
// end-to-end latency comparable to the model run.
//
// Inputs (detected per line):
//   NOC_FLIT_PKT (15 columns)
//     ns,chip,die,bridge,channel,sub,portId,flitID,opcode,size,addr,srcid,tgtid,txnid,qos
//   NOC_FLITSET DEV_IN rows (18 columns, kind 10)
//     ns,chip,die,ring,channel,sub,csId,kind,dir,argA,argB,opcode,size,addr,srcid,tgtid,txnid,name
// Columns 0..6 and the CHI payload columns are shared by both files; only the
// name column and the kind-10 filter differ.
//
// Endpoint resolution (first match wins):
//   1. bridge / kind-10 name "ManyRing_<chip>_<die>_<n>_<1x1bridge|1x2bridge|
//      bridge>_0x<portId>" -> device port "die<die>.<kind>.0x<portId>". In the
//      model a DEV_IN flit is the flit the bridge hands to the ring, so
//      REQ/SNP rows start at that bridge and are answered by the HA;
//   2. another row with the same flitID (PKT) or CHI txnid (FLITSET);
//   3. graph topologies without device names (mesh/torus): round robin over
//      the graph endpoints in trace order, REQ/SNP from the source side and
//      RSP/DAT from the memory side.
//
// Topologies:
//   MultiRing <system.cfg> (the `drivesMultiRing` hook of Protocol): the real
//     die/ring topology. `channel=HA` names the device kind that terminates
//     DAT/RSP and `mem=none|tlm|cycle|ha` selects the memory model behind the
//     memory ports (replay only, fixed latency, or the external HA/L2/HBM).
//   Mesh/Torus/TileGraph/Graph: the deflection engine of this simulator;
//     there is no memory loop, only injection latency is reported.

class TraceFlitProtocol : public Protocol {
  public:
    struct Flit {
        double ns = 0;
        int die = -1;
        int chip = 0;
        int channel = 0;
        int sub = 0;
        std::uint32_t portId = 0;  // device port (PKT) or flitID (FLITSET)
        std::uint64_t flitId = 0;  // flitID column (bridge LCP counter)
        std::uint64_t key = 0;     // flitID, else CHI txnid
        std::uint16_t opcode = 0;
        std::uint32_t size = 0;
        std::uint64_t addr = 0;
        std::uint16_t srcId = 0;
        std::uint16_t tgtId = 0;
        std::uint16_t txnId = 0;
        std::string name;          // bridge module name (empty for FLITSET)
        fabric::GlobalPortId srcPort;  // sender (invalid = unresolved)
        fabric::GlobalPortId dstPort;  // receiver (HA of the same die)
        int dstNode = -1;          // graph path: node injected into
    };

    struct Params {
        std::string traceFile;     // path as given (trace=...)
        std::string channelNode;   // device kind for DAT/RSP (channel=...)
        std::string mem = "none";  // none | tlm | cycle | ha
        std::string haCfg;         // mem=ha: HA params file
        double memNs = 50;         // mem=tlm/cycle turn-around
        double maxNs = 1e7;
        int traceStart = -1;       // first data line to read (-1 = from start)
        int traceCount = -1;       // number of lines to read (-1 = rest)
        int limit = -1;            // number of packets to inject (-1 = all)
    };

    TraceFlitProtocol(const Params &p, const Graph &g, const RoutingAlgorithmCreator &algoc,
                      const ArbiterCreator &arbc, Generator &gen, int repeat,
                      const std::string &resultsDirectory, bool multiRing = false);
    ~TraceFlitProtocol() override;

    void run() override;
    bool drivesMultiRing() const override { return true; }
    void runMultiRing(const std::string &systemPath, const std::string &topologyDir = "") override;
    void writeMetrics() override;
    std::string getName() const override;

    // Trace access for tests and tooling.
    static std::vector<Flit> loadTrace(const std::string &path, int start, int count);
    static bool parseLine(const std::string &line, int lineNo, Flit &f, std::string &why);
    static std::string bridgeNameToNode(const std::string &bridge);
    static Params parseParams(const std::string &text);
    // DAW parameters of a model `daw.cfg` (`Name ( args )` entries) reduced
    // to the keys the external HA interleaver reads.
    static memsim::MemParams dawCfgParams(const std::string &path);

    const std::vector<Flit> &flits() const { return flits_; }
    const Metrics &metrics() const { return simPtr_->metrics; }
    std::uint64_t unresolvedFlits() const { return unresolved_; }
    std::int64_t injectedFlits() const { return injected_; }

  private:
    std::shared_ptr<std::string> gName_;
    // Declared before `sim`: Simulator stores references to these.
    std::shared_ptr<Params> p_;
    std::unique_ptr<Graph> graph_;  // placeholder for MultiRing runs
    std::vector<Flit> flits_;
    // MultiRing device index: "die<d>.<kind>.<port>" (bridge-name target and
    // the same string the external topology uses for its ports).
    std::map<std::string, int> portIndex_;
    std::vector<fabric::GlobalPortId> portId_;   // index -> (die, port)
    std::vector<std::string> portName_;
    std::map<std::pair<int, std::string>, std::vector<int>> portByKind_;  // (die, kind)
    std::map<std::pair<int, std::uint32_t>, int> portByPort_;             // (die, port)
    // Trace (chip, die) -> system die. The 12-top traces carry the bottom
    // chips (die 0/7) of a two-chip stack, the 6-top system lists one bottom
    // die (die 0), so the bottom chips are folded onto die 0 and the
    // undefined ones are counted per TRSD in `symbolic_`.
    std::map<std::pair<int, int>, int> dieMap_;
    std::int64_t symbolicFlits_ = 0;
    // Graph path.
    std::map<std::string, int> nodeByName_;
    std::vector<int> senderNodes_;
    std::vector<int> memoryNodes_;

    // MultiRing runs carry the routing/arbitration of the system file, so the
    // graph Simulator is only built when there is a graph to route on.
    std::unique_ptr<RoutingAlgorithm> routing_;
    std::unique_ptr<Arbiter> arb_;
    // Declared last: the Simulator holds a reference to these metrics.
    Simulator *sim = nullptr;
    std::unique_ptr<Simulator> simPtr_;
    std::uint64_t unresolved_ = 0;
    std::int64_t injected_ = 0;
    std::int64_t skipped_ = 0;
    std::int64_t waiting_ = 0;
    std::int64_t waiting_blocks_ = 0;
    std::int64_t terminalArrivals_ = 0;
    double terminalLatencyAvgNs_ = 0;
    std::int64_t responseRows_ = 0;
    std::int64_t responseRowsUnanswered_ = 0;
    std::uint64_t injectPolls_ = 0;
    double injectBackpressureNs_ = 0;

    void collectGraphNodes(const Graph &g);
    void resolveGraph();
    void collectPorts(const std::string &systemPath, const std::string &topologyDir);
    void resolvePorts();
    int mapDie(int chip, int die) const;
    // (trace die, raw bridge port id) -> topology device port id (-1 = none).
    int resolveDevicePort(int die, std::uint32_t rawPort) const;
};

#endif
