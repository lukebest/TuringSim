#ifndef METRICS_H
#define METRICS_H

#include "Graph.h"
#include "Utils.h"
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

struct PacketInfo {
    utils::Cycle packetLatency = 0;
    utils::Cycle injectionDelay = 0;
    utils::Cycle networkLatency = 0;
    int deflections = 0;
    int source = 0;
};

struct Metrics {

    std::string resultsDirectory;
    std::string protName;
    const Graph &g;

    // regular statistics
    utils::Cycle totalCycles = 0;
    std::int64_t totalPackets = 0;
    std::int64_t deliveredPackets = 0;
    double sumNetworkLatency = 0;
    utils::Cycle minNetworkLatency = std::numeric_limits<utils::Cycle>::max();
    utils::Cycle maxNetworkLatency = 0;
    double sumPacketLatency = 0;
    utils::Cycle minPacketLatency = std::numeric_limits<utils::Cycle>::max();
    utils::Cycle maxPacketLatency = 0;
    double sumInjectionDelay = 0;
    utils::Cycle minInjectionDelay = std::numeric_limits<utils::Cycle>::max();
    utils::Cycle maxInjectionDelay = 0;
    double sumDeflections = 0;
    int maxDeflections = 0;
    int minDeflections = utils::INF;

    // heatmap
    std::vector<double> nodeUsage;
    std::vector<std::vector<std::array<std::int64_t, 4>>> edgeUsage;
    std::vector<std::int64_t> totalPacketsPerSource;
    std::vector<double> sumPacketLatencyPerSource;
    std::vector<utils::Cycle> maxPacketLatencyPerSource;

    // animation
    std::ofstream animationStream;
    int animationBeginning = 0;
    int animationEnd = 100;

    Metrics(int nLayers, const Graph &g, const std::string &dir)
        : resultsDirectory(dir), g(g) {
        nodeUsage.resize(g.n);
        edgeUsage.resize(nLayers);
        for (auto &layer : edgeUsage) {
            layer.resize(g.n, {0, 0, 0, 0});
        }
        totalPacketsPerSource.resize(g.n);
        sumPacketLatencyPerSource.resize(g.n);
        maxPacketLatencyPerSource.resize(g.n);
    }

    Metrics(int nLayers, const Graph &g, const std::string &dir,
            const std::string protName)
        : Metrics(nLayers, g, dir) {
        addName(protName);
    };

    auto addPacket(PacketInfo &pinfo) {
        sumPacketLatencyPerSource[pinfo.source] += pinfo.packetLatency;
        totalPacketsPerSource[pinfo.source]++;
        maxPacketLatencyPerSource[pinfo.source] = std::max(
            maxPacketLatencyPerSource[pinfo.source], pinfo.packetLatency);

        sumDeflections += pinfo.deflections;
        minDeflections = std::min(minDeflections, pinfo.deflections);
        maxDeflections = std::max(maxDeflections, pinfo.deflections);

        sumNetworkLatency += pinfo.networkLatency;
        minNetworkLatency = std::min(minNetworkLatency, pinfo.networkLatency);
        maxNetworkLatency = std::max(maxNetworkLatency, pinfo.networkLatency);

        sumPacketLatency += pinfo.packetLatency;
        minPacketLatency = std::min(minPacketLatency, pinfo.packetLatency);
        maxPacketLatency = std::max(maxPacketLatency, pinfo.packetLatency);

        sumInjectionDelay += pinfo.injectionDelay;
        minInjectionDelay = std::min(minInjectionDelay, pinfo.injectionDelay);
        maxInjectionDelay = std::max(maxInjectionDelay, pinfo.injectionDelay);
    };

    void addName(const std::string &protName_) {
        protName = protName_;
        animationStream =
            utils::getFileStream((std::filesystem::path(resultsDirectory) /
                                  ("animation_" + protName))
                                     .string());
    }

    void writeToFile() {

        std::string file = (std::filesystem::path(resultsDirectory) /
                            ("statistics_" + protName))
                               .string();
        std::ofstream out = utils::getFileStream(file);

        // Jain's fairness index J = (sum x_i)^2 / (n * sum x_i^2) over the
        // per-source (core) packet latency, computed for both the average and
        // the maximum latency x_i of each source. J == 1 is perfectly fair.
        auto jainFairness = [&](auto perSourceValue) {
            double sum = 0, sumSq = 0;
            int n = 0;
            for (int i = 0; i < g.n; i++) {
                if (totalPacketsPerSource[i] == 0)
                    continue;
                double x = perSourceValue(i);
                sum += x;
                sumSq += x * x;
                n++;
            }
            return n ? sum * sum / (n * sumSq) : 0.0;
        };
        double jainAvgLatency = jainFairness([&](int i) {
            return sumPacketLatencyPerSource[i] / totalPacketsPerSource[i];
        });
        double jainMaxLatency = jainFairness(
            [&](int i) { return (double)maxPacketLatencyPerSource[i]; });

        // Channel load = fraction of cycles a directed link carried a packet,
        // averaged and maxed over every link of every subnetwork layer.
        double channelLoadSum = 0, maxChannelLoad = 0;
        int channelCount = 0;
        for (int layer = 0; layer < (int)edgeUsage.size(); layer++)
            for (int i = 0; i < g.n; i++)
                for (auto dir : utils::allDirections) {
                    if (g.adjacencyList[i][dir] == -1)
                        continue;
                    double load =
                        totalCycles
                            ? (double)edgeUsage[layer][i][dir] / totalCycles
                            : 0;
                    channelLoadSum += load;
                    maxChannelLoad = std::max(maxChannelLoad, load);
                    channelCount++;
                }
        double averageChannelLoad =
            channelCount ? channelLoadSum / channelCount : 0;

        out << "totalCycles " << totalCycles << std::endl;
        out << "totalPackets " << totalPackets << std::endl;
        out << "deliveredPackets " << deliveredPackets << std::endl;
        out << "averageNetworkLatency " << sumNetworkLatency / totalPackets
            << std::endl;
        out << "minNetworkLatency " << minNetworkLatency << std::endl;
        out << "maxNetworkLatency " << maxNetworkLatency << std::endl;
        out << "averagePacketLatency " << sumPacketLatency / totalPackets
            << std::endl;
        out << "minPacketLatency " << minPacketLatency << std::endl;
        out << "maxPacketLatency " << maxPacketLatency << std::endl;
        out << "jainFairnessAveragePacketLatency " << jainAvgLatency
            << std::endl;
        out << "jainFairnessMaxPacketLatency " << jainMaxLatency << std::endl;
        out << "averageInjectionDelay " << sumInjectionDelay / totalPackets
            << std::endl;
        out << "minInjectionDelay " << minInjectionDelay << std::endl;
        out << "maxInjectionDelay " << maxInjectionDelay << std::endl;
        out << "averageDeflections " << sumDeflections / totalPackets
            << std::endl;
        out << "maxDeflections " << maxDeflections << std::endl;
        out << "minDeflections " << minDeflections << std::endl;
        out << "averageChannelLoad " << averageChannelLoad << std::endl;
        out << "maxChannelLoad " << maxChannelLoad << std::endl;

        out.close();
        std::cerr << ">>> Created file " << file << std::endl;

        file =
            (std::filesystem::path(resultsDirectory) / ("heatmap_" + protName))
                .string();
        out = utils::getFileStream(file);

        out << "Value nodeUsage\n";
        for (int i = 0; i < g.n; i++) {
            if (nodeUsage[i] == 0)
                continue;
            out << "Node " << i << ' ' << nodeUsage[i] << '\n';
        }

        for (int layer = 0; layer < (int)edgeUsage.size(); layer++) {
            out << "Value edgeUsage" << layer << '\n';
            for (int i = 0; i < g.n; i++) {
                for (auto dir : utils::allDirections) {
                    int j = g.adjacencyList[i][dir];
                    if (j == -1)
                        continue;
                    if (edgeUsage[layer][i][dir] == 0)
                        continue;
                    double normalizedEdgeUsage = edgeUsage[layer][i][dir];
                    normalizedEdgeUsage /= totalCycles;
                    out << "Edge " << i << ' ' << j << ' '
                        << normalizedEdgeUsage << '\n';
                }
            }
        }

        out << "Value packetLatencyPerSource\n";
        for (int i = 0; i < g.n; i++) {
            if (totalPacketsPerSource[i] == 0)
                continue;
            out << "Node " << i << ' '
                << sumPacketLatencyPerSource[i] / totalPacketsPerSource[i]
                << std::endl;
        }

        out.close();
        std::cerr << ">>> Created file " << file << std::endl;
    }
};

#endif
