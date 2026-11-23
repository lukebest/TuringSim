#ifndef COLLECTIVE_PROTOCOL_H
#define COLLECTIVE_PROTOCOL_H

#include "Metrics.h"
#include "Protocol.h"
#include "Simulator.h"
#include <functional>
#include <memory>
#include <queue>
#include <string>
#include <utility>
#include <vector>

class CollectiveProtocol : public Protocol {
  public:
    CollectiveProtocol(const std::string &file, utils::Cycle addCycles,
                       const Graph &g, const RoutingAlgorithmCreator &algoc,
                       const ArbiterCreator &arbc, Generator &gen, int repeat,
                       const std::string &resultsDirectory);

    void run() override;
    void writeMetrics() override;

    std::string getName() const override {
        std::string name = "CollectiveProtocol_" + fileName + '_' +
                           sim.g.getName() + '_' + sim.algo.getName() + '_' +
                           sim.arb.getName();
        if (repeat > 0)
            name += "_Repeat" + std::to_string(repeat);
        return name;
    }

  private:
    enum class Op { Send, Add };

    // Indexed by id (validateFile checks the ids are 0..n-1).
    struct Transaction {
        Op op = Op::Send;
        int src = -1; // send: source; add: the node
        int dst = -1; // send only
        int pending = 0; // dependencies not yet completed
        utils::Cycle fireCycle = -1;
        utils::Cycle endCycle = -1;
    };

    using CycleQueue =
        std::priority_queue<std::pair<utils::Cycle, int>,
                            std::vector<std::pair<utils::Cycle, int>>,
                            std::greater<std::pair<utils::Cycle, int>>>;

    // Throws on the first problem in the file, with its line number.
    void validateFile(const std::string &path) const;
    // Builds the transactions from a file validateFile accepted.
    void load(const std::string &path);
    void release(const std::vector<int> &successors, std::vector<int> &into);
    void complete(int t);
    void fireReady();
    void startAdds();
    void step();

    std::string fileName;
    utils::Cycle addCycles;
    int repeat;
    std::unique_ptr<RoutingAlgorithm> _algo;
    std::unique_ptr<Arbiter> _arb;
    Simulator sim;
    Metrics &metrics;

    std::vector<Transaction> transactions;
    // By id. A send from the node the successor runs at releases it when the
    // send fires (ready next cycle); any other dependency when it completes.
    std::vector<std::vector<int>> afterFire;
    std::vector<std::vector<int>> afterComplete;
    std::vector<int> pidToTransaction;

    // transactions whose dependencies completed this cycle, not yet fired
    std::vector<int> ready;
    // transactions released by sends fired this cycle, ready next cycle
    std::vector<int> readyNext;
    // adds ready at each node, by (cycle they became ready, id)
    std::vector<CycleQueue> waitingAdds;
    std::vector<char> nodeBusy;
    std::vector<int> nodesToStart; // nodes that may start an add now
    CycleQueue addsDone;           // (end cycle, transaction)

    utils::Cycle currentCycle = 0;
    int completed = 0;
    int inFlight = 0;
    int runningAdds = 0;
};

#endif
