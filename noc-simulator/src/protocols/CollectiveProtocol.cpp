#include "CollectiveProtocol.h"
#include "Utils.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

CollectiveProtocol::CollectiveProtocol(const std::string &file,
                                       utils::Cycle addCycles, const Graph &g,
                                       const RoutingAlgorithmCreator &algoc,
                                       const ArbiterCreator &arbc, Generator &,
                                       int repeat,
                                       const std::string &resultsDirectory)
    : fileName(std::filesystem::path(file).stem().string()),
      addCycles(addCycles), repeat(repeat), _algo(algoc(g)),
      _arb(arbc(*_algo)), sim(*_arb), metrics(sim.metrics) {
    validateFile(file);
    load(file);
    waitingAdds.resize(g.n);
    nodeBusy.resize(g.n, 0);
    metrics.resultsDirectory = resultsDirectory;
    metrics.protName = getName();
}

namespace {

std::vector<std::string> splitFields(const std::string &line) {
    std::vector<std::string> fields;
    std::stringstream stream(line);
    std::string field;
    while (std::getline(stream, field, ','))
        fields.push_back(utils::trim(field));
    if (!line.empty() && line.back() == ',')
        fields.push_back("");
    return fields;
}

std::vector<std::string> splitWords(const std::string &field) {
    std::vector<std::string> words;
    std::istringstream stream(field);
    std::string word;
    while (stream >> word)
        words.push_back(word);
    return words;
}

// A non-negative integer filling the whole word.
bool isIndex(const std::string &word) {
    size_t used = 0;
    try {
        return std::stoi(word, &used) >= 0 && used == word.size();
    } catch (const std::exception &) {
        return false;
    }
}

} // namespace

void CollectiveProtocol::validateFile(const std::string &path) const {
    std::ifstream in(path);
    if (!in.is_open())
        throw std::runtime_error("CollectiveProtocol: cannot open " + path);

    std::string line;
    int lineNumber = 0;
    auto fail = [&](const std::string &message) {
        throw std::runtime_error("CollectiveProtocol: " + path + ":" +
                                 std::to_string(lineNumber) + ": " + message);
    };
    auto checkNode = [&](const std::string &word) {
        if (!isIndex(word) || std::stoi(word) >= sim.g.n)
            fail("node must be 0.." + std::to_string(sim.g.n - 1) + ": " +
                 word);
        return std::stoi(word);
    };

    // Dependencies may name later transactions: check them at the end.
    std::vector<char> seen;    // by id
    std::vector<int> src, dst; // by id; an add has dst -1
    struct Deps {
        int lineNumber, id;
        std::vector<std::string> names;
    };
    std::vector<Deps> deps;
    bool header = false;
    while (std::getline(in, line)) {
        lineNumber++;
        line = utils::trim(line);
        if (line.empty())
            continue;
        auto fields = splitFields(line);
        if (!header) {
            if (fields.empty() || fields[0] != "id")
                fail("expected the header id, opid, nodes, flit, tags, "
                     "dependencies");
            header = true;
            continue;
        }
        if (fields.size() != 6)
            fail("expected 6 fields (id, opid, nodes, flit, tags, "
                 "dependencies), got " + std::to_string(fields.size()));
        if (!isIndex(fields[0]))
            fail("id must be a non-negative integer: " + fields[0]);
        auto nodes = splitWords(fields[2]);
        int from = -1, to = -1;
        if (fields[1] == "send") {
            if (nodes.size() != 2)
                fail("send needs 2 nodes: " + fields[2]);
            from = checkNode(nodes[0]);
            to = checkNode(nodes[1]);
            if (from == to)
                fail("send from a node to itself: " + fields[2]);
        } else if (fields[1] == "add") {
            if (nodes.size() != 1)
                fail("add needs 1 node: " + fields[2]);
            from = checkNode(nodes[0]);
        } else {
            fail("unknown op (send or add): " + fields[1]);
        }
        int id = std::stoi(fields[0]);
        if (id >= (int)seen.size()) {
            seen.resize(id + 1, 0);
            src.resize(id + 1, -1);
            dst.resize(id + 1, -1);
        }
        if (seen[id]++)
            fail("duplicate id " + fields[0]);
        src[id] = from;
        dst[id] = to;
        auto names = splitWords(fields[5]);
        for (auto &name : names)
            if (!isIndex(name))
                fail("dependency must be a non-negative integer: " + name);
        deps.push_back({lineNumber, id, names});
    }
    if (!header)
        throw std::runtime_error("CollectiveProtocol: " + path +
                                 ": empty file");

    for (int id = 0; id < (int)seen.size(); id++)
        if (!seen[id])
            throw std::runtime_error("CollectiveProtocol: " + path +
                                     ": ids must be 0.." +
                                     std::to_string(seen.size() - 1) +
                                     ", missing " + std::to_string(id));

    // Dependencies are local to the node a transaction runs at (a send's
    // source, an add's node): a send to it, a send from it (sends only), or
    // an add at it.
    for (auto &d : deps) {
        lineNumber = d.lineNumber;
        int node = src[d.id];
        for (auto &name : d.names) {
            int dep = std::stoi(name);
            if (dep >= (int)seen.size() || !seen[dep])
                fail("depends on unknown id " + name);
            bool depIsSend = dst[dep] != -1;
            if (depIsSend && node == src[dep] && dst[d.id] == -1)
                fail("add at node " + std::to_string(node) +
                     " depends on id " + name + ", a send from that node");
            if (node != src[dep] && (!depIsSend || node != dst[dep]))
                fail("runs at node " + std::to_string(node) +
                     " but depends on id " + name + ", " +
                     (depIsSend ? "a send neither from nor to that node"
                                : "an add at another node"));
        }
    }
}

void CollectiveProtocol::load(const std::string &path) {
    std::ifstream in(path);
    std::string line;
    std::vector<std::vector<int>> deps; // by id
    bool header = false;
    while (std::getline(in, line)) {
        line = utils::trim(line);
        if (line.empty())
            continue;
        if (!header) {
            header = true;
            continue;
        }
        auto fields = splitFields(line);
        auto nodes = splitWords(fields[2]);
        int id = std::stoi(fields[0]);
        if (id >= (int)transactions.size()) {
            transactions.resize(id + 1);
            deps.resize(id + 1);
        }
        Transaction &t = transactions[id];
        t.op = fields[1] == "send" ? Op::Send : Op::Add;
        t.src = std::stoi(nodes[0]);
        if (t.op == Op::Send)
            t.dst = std::stoi(nodes[1]);
        for (auto &name : splitWords(fields[5]))
            deps[id].push_back(std::stoi(name));
    }

    afterFire.resize(transactions.size());
    afterComplete.resize(transactions.size());
    for (int t = 0; t < (int)transactions.size(); t++)
        for (int dep : deps[t]) {
            const Transaction &d = transactions[dep];
            if (d.op == Op::Send && d.src == transactions[t].src)
                afterFire[dep].push_back(t);
            else
                afterComplete[dep].push_back(t);
            transactions[t].pending++;
        }
}

void CollectiveProtocol::release(const std::vector<int> &successors,
                                 std::vector<int> &into) {
    for (int s : successors)
        if (--transactions[s].pending == 0)
            into.push_back(s);
}

void CollectiveProtocol::complete(int t) {
    transactions[t].endCycle = currentCycle;
    completed++;
    release(afterComplete[t], ready);
}

// Fires every ready transaction; zero-cycle adds complete at once, so their
// successors fire in the same cycle. Successors released by a send firing
// fire next cycle.
void CollectiveProtocol::fireReady() {
    for (size_t i = 0; i < ready.size(); i++) {
        int t = ready[i];
        Transaction &tr = transactions[t];
        if (tr.op == Op::Send) {
            tr.fireCycle = currentCycle;
            int pid = sim.generatePacket(tr.dst, tr.src);
            if (pid >= (int)pidToTransaction.size())
                pidToTransaction.resize(pid + 1, -1);
            pidToTransaction[pid] = t;
            inFlight++;
            release(afterFire[t], readyNext);
        } else if (addCycles == 0) {
            tr.fireCycle = currentCycle;
            complete(t);
        } else {
            waitingAdds[tr.src].push({currentCycle, t});
            nodesToStart.push_back(tr.src);
        }
    }
    ready.clear();
}

// Starts the next waiting add at every node that is free.
void CollectiveProtocol::startAdds() {
    for (int node : nodesToStart) {
        if (nodeBusy[node] || waitingAdds[node].empty())
            continue;
        int t = waitingAdds[node].top().second;
        waitingAdds[node].pop();
        transactions[t].fireCycle = currentCycle;
        nodeBusy[node] = 1;
        runningAdds++;
        addsDone.push({currentCycle + addCycles, t});
    }
    nodesToStart.clear();
}

void CollectiveProtocol::step() {
    // Successors of the sends fired last cycle
    ready.insert(ready.end(), readyNext.begin(), readyNext.end());
    readyNext.clear();

    // Packets delivered by the last sim.step() complete their sends
    for (int pid : sim.deliveredLastCycle) {
        inFlight--;
        complete(pidToTransaction[pid]);
    }

    // Adds whose time is up complete and free their node
    while (!addsDone.empty() && addsDone.top().first <= currentCycle) {
        int t = addsDone.top().second;
        addsDone.pop();
        runningAdds--;
        nodeBusy[transactions[t].src] = 0;
        nodesToStart.push_back(transactions[t].src);
        complete(t);
    }

    fireReady();
    startAdds();

    sim.step();
    currentCycle++;
}

void CollectiveProtocol::run() {
    for (int t = 0; t < (int)transactions.size(); t++)
        if (transactions[t].pending == 0)
            ready.push_back(t);

    while (completed < (int)transactions.size()) {
        if (currentCycle && currentCycle % 1000000 == 0)
            std::cerr << "AT CYCLE " << currentCycle << " : completed "
                      << completed << "/" << transactions.size()
                      << " transactions (" << inFlight << " in flight, "
                      << runningAdds << " adding)" << std::endl;

        if (inFlight == 0 && runningAdds == 0 && ready.empty() &&
            readyNext.empty()) {
            std::string stuck;
            for (int t = 0; t < (int)transactions.size(); t++)
                if (transactions[t].fireCycle == -1 && stuck.size() < 200)
                    stuck += " " + std::to_string(t);
            throw std::runtime_error(
                "CollectiveProtocol: deadlock, " +
                std::to_string(transactions.size() - completed) +
                " transactions can never fire, e.g.:" + stuck);
        }

        step();
    }
}

void CollectiveProtocol::writeMetrics() {
    metrics.writeToFile();

    std::string file = (std::filesystem::path(metrics.resultsDirectory) /
                        ("collective_timing_" + getName()))
                           .string();
    std::ofstream out = utils::getFileStream(file);
    out << "id op nodes fireCycle endCycle\n";
    for (int id = 0; id < (int)transactions.size(); id++) {
        auto &t = transactions[id];
        out << id << ' ' << (t.op == Op::Send ? "send" : "add") << ' '
            << t.src;
        if (t.op == Op::Send)
            out << ',' << t.dst;
        out << ' ' << t.fireCycle << ' ' << t.endCycle << '\n';
    }
    out.close();
    std::cerr << ">>> Created file " << file << std::endl;
}
