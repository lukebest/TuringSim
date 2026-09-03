#include "RTTProtocol.h"
#include "Arbiter.h"
#include "Metrics.h"
#include <map>
#include <set>

RTTProtocol::RTTProtocol(const Graph &g, const RoutingAlgorithmCreator &algoc,
                         const ArbiterCreator &arbc, Generator &gen, int repeat)
    : Protocol(), _ownerAlgo(algoc(g)), _ownerArb(arbc(*_ownerAlgo)), g(g),
      algo(*_ownerAlgo), arb(*_ownerArb), sim(arb), gen(gen), repeat(repeat) {}

void RTTProtocol::writeStatistics(const std::string &resultsDirectory) const {

    Metrics metrics;

    metrics.totalCycles = sim.currentCycle;
    metrics.totalPackets = sim.packetsInSimulation / 2;
    metrics.deliveredPackets = sim.deliveredPacketsCount / 2;

    for (int pid = 0; pid < sim.packetsInSimulation; pid++) {
        if (isRTTPacket[pid])
            continue;

        int rttPid = rttCounterpart[pid];

        int networkLatency = sim.deliveryCycle[pid] - sim.injectionCycle[pid] +
                             sim.deliveryCycle[rttPid] -
                             sim.injectionCycle[rttPid];

        int packetLatency =
            sim.deliveryCycle[rttPid] - sim.generationCycle[pid];

        int injectionDelay = sim.injectionCycle[pid] - sim.generationCycle[pid];

        metrics.sumNetworkLatency += networkLatency;
        metrics.minNetworkLatency =
            std::min(metrics.minNetworkLatency, networkLatency);
        metrics.maxNetworkLatency =
            std::max(metrics.maxNetworkLatency, networkLatency);

        metrics.sumPacketLatency += packetLatency;
        metrics.minPacketLatency =
            std::min(metrics.minPacketLatency, packetLatency);
        metrics.maxPacketLatency =
            std::max(metrics.maxPacketLatency, packetLatency);

        metrics.sumInjectionDelay += injectionDelay;
        metrics.minInjectionDelay =
            std::min(metrics.minInjectionDelay, injectionDelay);
        metrics.maxInjectionDelay =
            std::max(metrics.maxInjectionDelay, injectionDelay);
    }

    std::string file =
        (std::filesystem::path(resultsDirectory) / ("statistics_" + getName()))
            .string();
    metrics.writeMetricsToFile(file);
}

void RTTProtocol::writeAnimation(const std::string &resultsDirectory,
                                 int animationBeginning,
                                 int animationEnd) const {
    std::ofstream out = utils::getFileStream(
        (std::filesystem::path(resultsDirectory) / ("animation_" + getName()))
            .string());

    std::vector<std::stringstream> frames(animationEnd - animationBeginning +
                                          1);
    for (int pid = 0; pid < sim.packetsInSimulation; pid++) {
        auto &packet = sim.packets[pid];

        int rep = pid;
        if (isRTTPacket[pid])
            rep = rttCounterpart[pid];

        int injection = sim.injectionCycle[pid];

        int animationEndPos = animationEnd - injection + 1;
        if (animationEndPos < 0)
            continue;

        int animationBeginningPos = animationBeginning - injection + 1;
        if (animationBeginningPos >= (int)sim.packetHistory.size())
            continue;

        for (int fi = animationBeginning; fi <= animationEnd; fi++) {
            int pos = fi - injection + 1;
            if (pos >= ((int)sim.packetHistory[pid].size()) - 1)
                break;
            if (pos < 1)
                continue;

            frames[fi - animationBeginning]
                << rep << ' ' << packet.source << ' ' << packet.destination
                << ' ' << 0 << ' ' << sim.packetHistory[pid][pos] << '\n';
        }
    }

    for (auto &frame : frames) {
        auto str = frame.str();
        if (str.size() == 0)
            break;
        out << str;
        out << "!!!\n";
    }

    out.close();
}

void RTTProtocol::writeHeatmap(const std::string &resultsDirectory) const {

    std::ofstream out = utils::getFileStream(
        (std::filesystem::path(resultsDirectory) / ("heatmap_" + getName()))
            .string());

    {
        std::map<int, int> ping;

        for (int pid = 0; pid < sim.packetsInSimulation; pid++) {
            for (auto x : sim.packetHistory[pid]) {
                ping[x]++;
            }
        }

        out << "Value nodeUsage\n";
        for (auto [source, count] : ping) {
            out << "Node " << source << ' '
                << ((double)count) / g.adjacencyList[source].size() << '\n';
        }
    }

    {

        std::map<std::array<int, 2>, int> edgePing;
        for (int pid = 0; pid < sim.packetsInSimulation; pid++) {

            for (int i = 0; i + 1 < (int)sim.packetHistory[pid].size(); i++) {
                auto x = sim.packetHistory[pid][i];
                auto y = sim.packetHistory[pid][i + 1];

                if (g.isDeadEnd(x) || g.isDeadEnd(y))
                    continue;

                if (x > y)
                    std::swap(x, y);

                edgePing[{x, y}]++;
            }
        }

        out << "Value edgeUsage\n";
        for (auto [edge, count] : edgePing) {
            auto [x, y] = edge;
            out << "Edge " << x << ' ' << y << ' ' << count << '\n';
        }
    }

    {
        std::map<int, int> packetLatencySum;
        std::map<int, int> packetCount;
        std::set<int> sources;

        for (int pid = 0; pid < sim.packetsInSimulation; pid++) {
            if (isRTTPacket[pid])
                continue;

            int rttPid = rttCounterpart[pid];

            int packetLatency =
                sim.deliveryCycle[rttPid] - sim.generationCycle[pid];

            int source = sim.packets[pid].source;

            packetLatencySum[source] += packetLatency;
            packetCount[source]++;
            sources.insert(source);
        }

        out << "Value packetLatency\n";
        for (auto source : sources) {
            out << "Node " << source << ' '
                << ((double)packetLatencySum[source]) / packetCount[source]
                << '\n';
        }
    }

    out.close();
}

int RTTProtocol::generatePacket(int destination, int source) {
    int pid = sim.generatePacket(destination, source);
    ASSERT(pid == (int)isRTTPacket.size(),
           "Issue with RTTProtocol, there's a packet ID mismatch");

    isRTTPacket.push_back(false);
    rttCounterpart.push_back(-1);

    return pid;
}

void RTTProtocol::step() {

    // Generate the packets of `gen` in the simulator
    if (sim.currentCycle < gen.generationLimit) {
        for (auto [destination, node, type] :
             gen.toGenerateAtCycle[sim.currentCycle]) {

            // type is ignored
            generatePacket(destination, node);
            pureGenerated++;
        }
    }

    // Generate the RTT packets in the simulator
    for (auto pid : sim.deliveredLastCycle) {
        if (isRTTPacket[pid]) {
            pureDelivered++;
            continue;
        }

        int rttPid = generatePacket(sim.packets[pid].source,
                                    sim.packets[pid].destination);

        isRTTPacket[rttPid] = true;
        rttCounterpart[pid] = rttPid;
        rttCounterpart[rttPid] = pid;
    }

    sim.step();
}

void RTTProtocol::run() {
    while (sim.currentCycle < gen.generationLimit ||
           pureDelivered != pureGenerated) {

        if (sim.currentCycle && sim.currentCycle % 10000 == 0) {
            std::cerr << "AT CYCLE " << sim.currentCycle << " : generated "
                      << sim.generatedPackets << ", injected "
                      << sim.injectedPackets << ", delivered "
                      << sim.deliveredPacketsCount << " ("
                      << sim.generatedPackets - sim.injectedPackets
                      << " in queue, " << sim.activePackets.size()
                      << " in the network)" << std::endl;
        }

        step();
    }

    ASSERT(2 * gen.totalGeneratedPackets == sim.deliveredPacketsCount,
           "Packets generated and delivered "
           "mismatch! Some packet was dropped!");
}
