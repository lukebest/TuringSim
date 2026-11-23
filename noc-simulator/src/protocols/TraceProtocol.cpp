#include "TraceProtocol.h"
#include "Utils.h"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

TraceProtocol::TraceProtocol(const std::string &dagFile,
                             const std::string &mappingFile, const Graph &g,
                             const RoutingAlgorithmCreator &algoc,
                             const ArbiterCreator &arbc, Generator &, int repeat,
                             const std::string &resultsDirectory)
    : dagName(std::filesystem::path(dagFile).stem().string()),
      repeat(repeat), _algo(algoc(g)), _arb(arbc(*_algo)), sim(*_arb),
      metrics(sim.metrics) {
    if (mappingFile.empty()) {
        mapping.resize(g.n);
        std::iota(mapping.begin(), mapping.end(), 0);
    } else {
        loadMapping(mappingFile);
    }
    loadDag(dagFile);
    metrics.resultsDirectory = resultsDirectory;
    metrics.protName = getName();
}

std::string_view TraceProtocol::uidName(int id) const {
    const auto begin = static_cast<std::size_t>(uidOffsets[id]);
    const auto end = static_cast<std::size_t>(uidOffsets[id + 1]);
    return std::string_view(uidBytes.data() + begin, end - begin);
}

void TraceProtocol::loadMapping(const std::string &path) {
    // Binary mode makes the fingerprint independent of platform text conversion.
    // Hash the original bytes while parsing, including CRLF and final-newline state.
    // FNV-1a 64-bit is also used by the wrapper's result-file matcher.
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open())
        throw std::runtime_error("TraceProtocol: cannot open mapping file " +
                                 path);
    auto fail = [&path](int lineNumber, const std::string &message) {
        throw std::runtime_error("TraceProtocol: " + path + ":" +
                                 std::to_string(lineNumber) + ": " + message);
    };
    auto toId = [](const std::string &s, int &id) {
        const auto parsed = std::from_chars(s.data(), s.data() + s.size(), id);
        return parsed.ec == std::errc{} && parsed.ptr == s.data() + s.size() &&
               id >= 0;
    };

    std::vector<char> taken(sim.g.n, 0);
    std::uint64_t fingerprint = UINT64_C(14695981039346656037);
    auto hashByte = [&fingerprint](unsigned char byte) {
        fingerprint ^= byte;
        fingerprint *= UINT64_C(1099511628211);
    };
    std::string line;
    int lineNumber = 0;
    bool header = false;
    while (std::getline(in, line)) {
        for (unsigned char byte : line)
            hashByte(byte);
        if (!in.eof()) // getline consumed a newline; EOF means an unterminated last line
            hashByte('\n');
        lineNumber++;
        line = utils::trim(line);
        if (line.empty())
            continue;
        if (!header) {
            if (line != "logical,physical")
                fail(lineNumber, "expected the header logical,physical");
            header = true;
            continue;
        }
        auto comma = line.find(',');
        int logical = -1, physical = -1;
        if (comma == std::string::npos ||
            !toId(line.substr(0, comma), logical) ||
            !toId(line.substr(comma + 1), physical))
            fail(lineNumber, "expected <logical>,<physical> with "
                             "non-negative integers: " + line);
        if (physical >= sim.g.n)
            fail(lineNumber, "physical node " + std::to_string(physical) +
                                 " outside graph (" +
                                 std::to_string(sim.g.n) + " nodes)");
        if (logical >= (int)mapping.size())
            mapping.resize(logical + 1, -1);
        if (mapping[logical] != -1)
            fail(lineNumber, "logical " + std::to_string(logical) +
                                 " is mapped twice");
        if (taken[physical]++)
            fail(lineNumber, "physical node " + std::to_string(physical) +
                                 " is used twice");
        mapping[logical] = physical;
    }
    if (in.bad())
        throw std::runtime_error("TraceProtocol: error reading mapping file " +
                                 path);
    if (!header)
        fail(lineNumber, "expected the header logical,physical");
    std::ostringstream tag;
    tag << "_Map" << std::hex << std::setfill('0') << std::setw(16) << fingerprint;
    mappingTag = tag.str();
}

void TraceProtocol::loadDag(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open())
        throw std::runtime_error("TraceProtocol: cannot open DAG file " + path);

    // Pass 1 assigns ids in OP order and packs UID bytes once. Do not form
    // views yet: growing the byte buffer could invalidate their pointers.
    // A DEP may refer to a later OP, so resolve dependencies in later passes.
    std::string line;
    bool numericIds = false;
    bool seenRecord = false;
    while (std::getline(in, line)) {
        line = utils::trim(line); // tolerate CRLF, blank/indented lines
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream ss(line);
        std::string tok;
        ss >> tok;
        if (tok == "DAG_IDS") {
            std::string version, extra;
            if (seenRecord || !(ss >> version) || version != "1" || (ss >> extra))
                throw std::runtime_error("TraceProtocol: invalid DAG_IDS header: " + line);
            numericIds = true;
            seenRecord = true;
            continue;
        }
        seenRecord = true;
        if (tok == "OP") {
            std::string uid, type;
            ss >> uid >> type;
            Op op;
            if (type == "COMM") {
                op.type = OpType::COMM;
                int src = -1, dst = -1;
                ss >> src >> dst;
                auto placed = [&](int unit) {
                    return 0 <= unit && unit < (int)mapping.size() &&
                           mapping[unit] != -1;
                };
                if (!placed(src) || !placed(dst))
                    throw std::runtime_error("TraceProtocol: COMM endpoint is "
                                             "not mapped to a graph node: " +
                                             line);
                op.comm = {src, dst};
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
            if (ops.size() >=
                static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw std::runtime_error(
                    "TraceProtocol: too many operations for integer ids");
            if (uid.size() > uidBytes.max_size() - uidBytes.size())
                throw std::runtime_error(
                    "TraceProtocol: UID byte buffer exceeds maximum size");
            uidBytes.insert(uidBytes.end(), uid.begin(), uid.end());
            uidOffsets.push_back(static_cast<std::uint64_t>(uidBytes.size()));
            ops.push_back(op);
        } else if (tok == (numericIds ? "DEPID" : "DEP")) {
            continue;
        } else {
            throw std::runtime_error("TraceProtocol: bad line: " + line);
        }
    }
    if (in.bad())
        throw std::runtime_error("TraceProtocol: error reading DAG file " + path);

    // UID storage is now immutable for the protocol's lifetime. The temporary
    // lookup owns only views into that storage, not another copy of each name.
    // The exact operation count is known, so reserve buckets once and avoid
    // rehash-growth transients. Named input rejects duplicate UIDs. Numeric
    // input already identifies each OP by position; names are only labels.
    std::unordered_map<std::string_view, int> idOf;
    if (!numericIds) {
        idOf.reserve(ops.size());
        for (int id = 0; id < static_cast<int>(ops.size()); ++id) {
            auto uid = uidName(id);
            if (!idOf.emplace(uid, id).second)
                throw std::runtime_error("TraceProtocol: duplicate uid '" +
                                         std::string(uid) + "'");
        }
    }
    std::cerr << "[dag] dependency IDs: " << (numericIds ? "numeric" : "names")
              << "; name lookup entries: " << idOf.size() << '\n';

    auto lookup = [&](const std::string &uid) {
        if (numericIds) {
            int id = -1;
            const auto parsed = std::from_chars(uid.data(), uid.data() + uid.size(), id);
            if (parsed.ec != std::errc{} || parsed.ptr != uid.data() + uid.size() ||
                id < 0 || static_cast<std::size_t>(id) >= ops.size())
                throw std::runtime_error("TraceProtocol: invalid operation id '" + uid + "' in " + path);
            return id;
        }
        auto it = idOf.find(std::string_view(uid));
        if (it == idOf.end())
            throw std::runtime_error("TraceProtocol: unknown uid '" + uid + "' in " + path);
        return it->second;
    };

    // Rescan using only the current line's names. Targets are looked up even
    // for empty DEP records, so unknown targets cannot silently disappear.
    auto readDependencies = [&](auto addEdge) {
        in.clear();
        in.seekg(0, std::ios::beg);
        if (!in)
            throw std::runtime_error("TraceProtocol: cannot rewind DAG file " + path);
        while (std::getline(in, line)) {
            line = utils::trim(line);
            if (line.empty() || line[0] == '#')
                continue;
            std::istringstream ss(line);
            std::string tok;
            ss >> tok;
            if (tok != (numericIds ? "DEPID" : "DEP"))
                continue;
            std::string uid;
            ss >> uid;
            int id = lookup(uid);
            std::string p;
            while (ss >> p)
                addEdge(lookup(p), id);
        }
        if (in.bad())
            throw std::runtime_error("TraceProtocol: error reading DAG file " + path);
    };

    // Pass 2 counts outgoing edges and pending predecessors. Use wide offsets
    // so a large graph is not limited to 2^32 total edges. Duplicate edges and
    // repeated DEP lines count separately, exactly as in the vector loader.
    successorOffsets.assign(ops.size() + 1, 0);
    readDependencies([&](int pred, int id) {
        if (ops[id].pendingCount == std::numeric_limits<int>::max() ||
            successorOffsets[pred + 1] ==
                std::numeric_limits<std::uint64_t>::max())
            throw std::runtime_error(
                "TraceProtocol: too many dependencies for op '" +
                std::string(uidName(id)) + "'");
        ++successorOffsets[pred + 1];
        ++ops[id].pendingCount;
    });
    for (std::size_t id = 0; id < ops.size(); ++id) {
        if (successorOffsets[id + 1] >
            successors.max_size() - successorOffsets[id])
            throw std::runtime_error(
                "TraceProtocol: dependency array exceeds maximum size");
        successorOffsets[id + 1] += successorOffsets[id];
    }
    successors.resize(static_cast<std::size_t>(successorOffsets.back()));

    // Pass 3 fills each predecessor's contiguous section in original input
    // order. Sorting or deduplicating here would change packet injection order.
    // Cursors are temporary; operations' runtime timestamps remain untouched.
    std::vector<std::uint64_t> cursor(successorOffsets.begin(),
                                      successorOffsets.end() - 1);
    readDependencies([&](int pred, int id) {
        if (cursor[pred] >= successorOffsets[pred + 1])
            throw std::runtime_error(
                "TraceProtocol: dependencies changed while loading " + path);
        successors[cursor[pred]++] = id;
    });
    for (std::size_t id = 0; id < ops.size(); ++id)
        if (cursor[id] != successorOffsets[id + 1])
            throw std::runtime_error(
                "TraceProtocol: dependencies changed while loading " + path);
}

void TraceProtocol::fireOp(int id) {
    Op &op = ops[id];
    if (op.fireCycle != -1)
        throw std::runtime_error("TraceProtocol: op fired more than once: " +
                                 std::string(uidName(id)));
    op.fireCycle = currentCycle;
    switch (op.type) {
    case OpType::COMM: {
        int pid = sim.generatePacket(mapping[op.comm.dst],
                                     mapping[op.comm.src]);
        if (pid >= (int)pidToOp.size())
            pidToOp.resize(pid + 1, -1);
        pidToOp[pid] = id;
        inFlight++;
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
    if (op.endCycle != -1)
        throw std::runtime_error("TraceProtocol: op completed more than once: " +
                                 std::string(uidName(id)));
    op.endCycle = currentCycle;
    completedOps++;
    for (std::uint64_t edge = successorOffsets[id];
         edge < successorOffsets[id + 1]; ++edge) {
        int succ = successors[edge];
        if (--ops[succ].pendingCount == 0)
            fireOp(succ);
    }
}

void TraceProtocol::step() {
    // Packets delivered by the last sim.step() complete their COMM ops
    for (int pid : sim.deliveredLastCycle) {
        inFlight--;
        completeOp(pidToOp[pid]);
    }

    // COMPUTE ops whose timer expired complete
    while (!computeDone.empty() && computeDone.top().first <= currentCycle) {
        runningComputes--;
        completeOp(computeDone.top().second);
        computeDone.pop();
    }

    sim.step();
    currentCycle++;
}

void TraceProtocol::run() {
    // Snapshot roots before firing any of them. A zero-duration root BARRIER
    // may synchronously complete and make successors ready; those successors
    // must not then be mistaken for additional roots by this initialization.
    std::vector<int> roots;
    for (int id = 0; id < (int)ops.size(); id++)
        if (ops[id].pendingCount == 0)
            roots.push_back(id);
    rootOps = static_cast<std::int64_t>(roots.size());
    for (int id : roots)
        fireOp(id);
    for (int id : roots)
        if (ops[id].fireCycle != 0)
            rootViolations++;

    while (completedOps < (int)ops.size()) {
        if (currentCycle && currentCycle % 1000000 == 0)
            std::cerr << "AT CYCLE " << currentCycle << " : completed "
                      << completedOps << "/" << ops.size() << " ops ("
                      << inFlight << " in flight, " << runningComputes
                      << " computing)" << std::endl;

        if (inFlight == 0 && runningComputes == 0) {
            std::string stuck;
            for (int id = 0; id < (int)ops.size() && stuck.size() < 200; id++)
                if (ops[id].fireCycle == -1) {
                    stuck.push_back(' ');
                    auto uid = uidName(id);
                    stuck.append(uid.data(), uid.size());
                }
            throw std::runtime_error(
                "TraceProtocol: deadlock, " +
                std::to_string(ops.size() - completedOps) +
                " ops can never fire, e.g.:" + stuck);
        }

        step();
    }
}

void TraceProtocol::writeMetrics() {
    metrics.writeToFile();

    // Audit the completed dependency graph while its compact integer form is
    // already resident.  The wrapper consumes this small summary instead of
    // rebuilding hundreds of millions of string-keyed Python objects.
    std::int64_t commOps = 0;
    std::int64_t computeOps = 0;
    std::int64_t barrierOps = 0;
    std::int64_t dependencyEdges = 0;
    std::int64_t timingViolations = 0;
    std::int64_t dependencyViolations = 0;
    utils::Cycle maxEnd = -1;

    for (const Op &op : ops) {
        if (op.type == OpType::COMM)
            commOps++;
        else if (op.type == OpType::COMPUTE)
            computeOps++;
        else
            barrierOps++;

        if (op.fireCycle < 0 || op.endCycle < op.fireCycle) {
            timingViolations++;
        } else {
            if (op.type == OpType::COMPUTE &&
                op.endCycle - op.fireCycle != op.cycles)
                timingViolations++;
            if (op.type == OpType::BARRIER && op.endCycle != op.fireCycle)
                timingViolations++;
            maxEnd = std::max(maxEnd, op.endCycle);
        }
    }
    for (int pred = 0; pred < (int)ops.size(); pred++) {
        for (std::uint64_t edge = successorOffsets[pred];
             edge < successorOffsets[pred + 1]; ++edge) {
            int succ = successors[edge];
            dependencyEdges++;
            if (ops[succ].fireCycle < ops[pred].endCycle)
                dependencyViolations++;
        }
    }

    const utils::Cycle makespan = ops.empty() ? 0 : maxEnd + 1;
    const std::int64_t packetCountViolations =
        (metrics.totalPackets != commOps ? 1 : 0) +
        (metrics.deliveredPackets != commOps ? 1 : 0);
    const std::int64_t cycleCountViolations =
        metrics.totalCycles != makespan ? 1 : 0;
    const std::int64_t completionViolations =
        completedOps != (int)ops.size() ? 1 : 0;
    const bool auditPassed =
        timingViolations == 0 && dependencyViolations == 0 &&
        rootViolations == 0 && packetCountViolations == 0 &&
        cycleCountViolations == 0 && completionViolations == 0;

    // Per-op timing, for validation and critical-path analysis
    std::string file = (std::filesystem::path(metrics.resultsDirectory) /
                        ("trace_timing_" + getName()))
                           .string();
    std::ofstream out = utils::getFileStream(file);
    out << "uid type src dst fireCycle endCycle\n";
    for (int id = 0; id < (int)ops.size(); id++) {
        const Op &op = ops[id];
        out << uidName(id) << ' '
            << (op.type == OpType::COMM
                    ? "COMM"
                    : op.type == OpType::COMPUTE ? "COMPUTE" : "BARRIER")
            << ' ' << (op.type == OpType::COMM ? op.comm.src : -1)
            << ' ' << (op.type == OpType::COMM ? op.comm.dst : -1)
            << ' ' << op.fireCycle << ' '
            << op.endCycle << '\n';
    }
    out.close();
    std::cerr << ">>> Created file " << file << std::endl;

    file = (std::filesystem::path(metrics.resultsDirectory) /
            ("trace_validation_" + getName()))
               .string();
    out = utils::getFileStream(file);
    out << "status " << (auditPassed ? "PASS" : "FAIL") << '\n';
    out << "opCount " << ops.size() << '\n';
    out << "dependencyEdges " << dependencyEdges << '\n';
    out << "commOps " << commOps << '\n';
    out << "computeOps " << computeOps << '\n';
    out << "barrierOps " << barrierOps << '\n';
    out << "rootOps " << rootOps << '\n';
    out << "timingViolations " << timingViolations << '\n';
    out << "dependencyViolations " << dependencyViolations << '\n';
    out << "rootViolations " << rootViolations << '\n';
    out << "packetCountViolations " << packetCountViolations << '\n';
    out << "cycleCountViolations " << cycleCountViolations << '\n';
    out << "completionViolations " << completionViolations << '\n';
    out << "makespan " << makespan << '\n';
    out.close();
    std::cerr << ">>> Created file " << file << std::endl;
}
