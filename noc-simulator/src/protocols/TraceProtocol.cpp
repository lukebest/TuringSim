#include "TraceProtocol.h"
#include "Utils.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

TraceProtocol::TraceProtocol(const std::string &dagFile, const Graph &g,
                             const RoutingAlgorithmCreator &algoc,
                             const ArbiterCreator &arbc, Generator &, int repeat,
                             const std::string &resultsDirectory)
    : dagName(std::filesystem::path(dagFile).stem().string()),
      repeat(repeat), _algo(algoc(g)), _arb(arbc(*_algo)), sim(*_arb),
      metrics(1, g, resultsDirectory) {
    loadDag(dagFile);
    metrics.addName(getName());
}

void TraceProtocol::loadDag(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open())
        throw std::runtime_error("TraceProtocol: cannot open DAG file " + path);

    std::unordered_map<std::string, int> idOf;
    std::vector<std::pair<std::string, std::vector<std::string>>> rawDeps;

    std::string line;
    while (std::getline(in, line)) {
        line = utils::trim(line); // tolerate CRLF, blank/indented lines
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream ss(line);
        std::string tok;
        ss >> tok;
        if (tok == "OP") {
            std::string uid, type;
            ss >> uid >> type;
            Op op;
            if (type == "COMM") {
                op.type = OpType::COMM;
                ss >> op.src >> op.dst;
                if (op.src < 0 || op.src >= sim.g.n || op.dst < 0 ||
                    op.dst >= sim.g.n)
                    throw std::runtime_error("TraceProtocol: COMM endpoint "
                                             "outside graph: " + line);
            } else if (type == "COMPUTE") {
                op.type = OpType::COMPUTE;
                ss >> op.cycles;
                if (op.cycles < 0)
                    throw std::runtime_error(
                        "TraceProtocol: negative cycles: " + line);
            } else if (type == "BARRIER") {
                op.type = OpType::BARRIER;
            } else {
                throw std::runtime_error("TraceProtocol: bad op type: " + line);
            }
            if (!idOf.emplace(uid, (int)ops.size()).second)
                throw std::runtime_error("TraceProtocol: duplicate uid '" + uid + "'");
            uids.push_back(uid);
            ops.push_back(op);
        } else if (tok == "DEP") {
            std::string uid;
            ss >> uid;
            std::vector<std::string> preds;
            std::string p;
            while (ss >> p)
                preds.push_back(p);
            rawDeps.emplace_back(uid, std::move(preds));
        } else {
            throw std::runtime_error("TraceProtocol: bad line: " + line);
        }
    }

    auto lookup = [&](const std::string &uid) {
        auto it = idOf.find(uid);
        if (it == idOf.end())
            throw std::runtime_error("TraceProtocol: unknown uid '" + uid + "' in " + path);
        return it->second;
    };
    for (auto &[uid, preds] : rawDeps) {
        int id = lookup(uid);
        for (auto &p : preds) {
            int pred = lookup(p);
            ops[pred].succs.push_back(id);
            ops[id].pendingCount++;
        }
    }
}

void TraceProtocol::fireOp(int id) {
    Op &op = ops[id];
    op.fireCycle = currentCycle;
    switch (op.type) {
    case OpType::COMM: {
        int pid = sim.generatePacket(op.dst, op.src);
        if (pid >= (int)pidToOp.size())
            pidToOp.resize(pid + 1, -1);
        pidToOp[pid] = id;
        inFlight++;
        metrics.totalPackets++;
        break;
    }
    case OpType::COMPUTE:
        runningComputes++;
        computeDone.emplace(currentCycle + op.cycles, id);
        break;
    case OpType::BARRIER:
        completeOp(id); // zero-duration: completes in the same cycle
        break;
    }
}

void TraceProtocol::completeOp(int id) {
    Op &op = ops[id];
    op.endCycle = currentCycle;
    completedOps++;
    for (int succ : op.succs) {
        if (--ops[succ].pendingCount == 0)
            fireOp(succ);
    }
}

void TraceProtocol::step() {
    // Packets delivered by the last sim.step() complete their COMM ops
    for (int pid : sim.deliveredLastCycle) {
        inFlight--;
        metrics.deliveredPackets++;

        PacketInfo pinfo;
        pinfo.deflections = sim.deflections[pid];
        pinfo.source = sim.packets[pid].source;
        pinfo.networkLatency = sim.deliveryCycle[pid] - sim.injectionCycle[pid];
        pinfo.injectionDelay = sim.injectionCycle[pid] - sim.generationCycle[pid];
        pinfo.packetLatency = sim.deliveryCycle[pid] - sim.generationCycle[pid];
        metrics.addPacket(pinfo);

        completeOp(pidToOp[pid]);
    }

    // COMPUTE ops whose timer expired complete
    while (!computeDone.empty() && computeDone.top().first <= currentCycle) {
        runningComputes--;
        completeOp(computeDone.top().second);
        computeDone.pop();
    }

    sim.step();
    metrics.totalCycles++;
    currentCycle++;
}

void TraceProtocol::run() {
    // Root ops (no predecessors) fire at cycle 0
    for (int id = 0; id < (int)ops.size(); id++)
        if (ops[id].pendingCount == 0)
            fireOp(id);

    while (completedOps < (int)ops.size()) {
        if (currentCycle && currentCycle % 1000000 == 0)
            std::cerr << "AT CYCLE " << currentCycle << " : completed "
                      << completedOps << "/" << ops.size() << " ops ("
                      << inFlight << " in flight, " << runningComputes
                      << " computing)" << std::endl;

        if (inFlight == 0 && runningComputes == 0) {
            std::string stuck;
            for (int id = 0; id < (int)ops.size() && stuck.size() < 200; id++)
                if (ops[id].fireCycle == -1)
                    stuck += " " + uids[id];
            throw std::runtime_error(
                "TraceProtocol: deadlock, " +
                std::to_string(ops.size() - completedOps) +
                " ops can never fire, e.g.:" + stuck);
        }

        step();

        // heatmap accounting (same occupancy semantics as ReqRepProtocol)
        for (int pid : sim.activePackets) {
            int nid = sim.currentNode[pid];
            int neigh = 0;
            for (auto x : sim.g.adjacencyList[nid])
                neigh += x != -1;
            metrics.nodeUsage[nid] += 1.0 / neigh;
            metrics.edgeUsage[0][nid]
                               [utils::opposite(
                                   sim.packets[pid].previousDirection)]++;
        }
    }
}

void TraceProtocol::writeMetrics() {
    metrics.writeToFile();

    // Per-op timing, for validation and critical-path analysis
    std::string file = (std::filesystem::path(metrics.resultsDirectory) /
                        ("trace_timing_" + getName()))
                           .string();
    std::ofstream out = utils::getFileStream(file);
    out << "uid type src dst fireCycle endCycle\n";
    for (int id = 0; id < (int)ops.size(); id++) {
        const Op &op = ops[id];
        out << uids[id] << ' '
            << (op.type == OpType::COMM
                    ? "COMM"
                    : op.type == OpType::COMPUTE ? "COMPUTE" : "BARRIER")
            << ' ' << op.src << ' ' << op.dst << ' ' << op.fireCycle << ' '
            << op.endCycle << '\n';
    }
}
