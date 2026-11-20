#include "ConfigParser.h"

#include "AllToAllReadProbabilityGenerator.h"
#include "Arbiter.h"
#include "BestEffortXYRouting.h"
#include "BitReversalGenerator.h"
#include "CHIProtocol.h"
#include "CollectiveProtocol.h"
#include "CoreProtocol.h"
#include "CoreToMcPermutationGenerator.h"
#include "DijkstraRouting.h"
#include "DijkstraRoutingPropagateDeflectionValues.h"
#include "DijkstraRoutingPropagateQueueSize.h"
#include "DijkstraRoutingThresholdPropagation.h"
#include "DirectionalArbiter.h"
#include "FabricProtocol.h"
#include "Mesh.h"
#include "MinimumAverageArbiter.h"
#include "NoOpGenerator.h"
#include "PermutationGenerator.h"
#include "RateWithFixedCyclesGenerator.h"
#include "RateWithFixedPacketsGenerator.h"
#include "RateWithFixedPacketsReadProbabilityGenerator.h"
#include "ReqRepProtocol.h"
#include "RequestProtocol.h"
#include "RoutingAlgorithm.h"
#include "StripedMesh.h"
#include "TileGraph.h"
#include "TornadoGenerator.h"
#include "Torus.h"
#include "TraceProtocol.h"
#include "TransposeGenerator.h"
#include <iostream>
#include <vector>

SimulationConfig::SimulationConfig(
    const std::string &filepath, const std::filesystem::path &dataDirectory) {

    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open config file: " + filepath);
    }

    std::string line;

    // A missing file is reported here, before any simulation starts.
    auto resolve = [&dataDirectory, &line](const std::string &name) {
        std::filesystem::path path(name);
        if (path.is_relative())
            path = dataDirectory / path;
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("file not found: " + path.string() +
                                     " (config line: " + line + ")");
        return path.string();
    };

    while (std::getline(file, line)) {

        line = utils::trim(line);

        if (line.size() == 0)
            continue;

        if (line[0] == '#')
            continue;

        std::stringstream stream(line);
        std::string token;
        stream >> token;

        if (token == "numRepeats") {
            int val;
            stream >> val;
            numRepeats = val;
        } else if (token == "CHIProtocol") {
            protocolCreators.push_back(
                [](const Graph &g, const RoutingAlgorithmCreator &algoc,
                   const ArbiterCreator &arbc, Generator &gen, int repeat,
                   const std::string &resultsDirectory) {
                    return std::make_unique<CHIProtocol>(
                        g, algoc, arbc, gen, repeat, resultsDirectory);
                });
        } else if (token == "RequestProtocol") {
            protocolCreators.push_back(
                [](const Graph &g, const RoutingAlgorithmCreator &algoc,
                   const ArbiterCreator &arbc, Generator &gen, int repeat,
                   const std::string &resultsDirectory) {
                    return std::make_unique<RequestProtocol>(
                        g, algoc, arbc, gen, repeat, resultsDirectory);
                });
        } else if (token == "ReqRepProtocol") {
            int nSims;
            std::vector<int> targetSims(4);
            stream >> nSims;
            for (auto &x : targetSims)
                stream >> x;
            protocolCreators.push_back(
                [nSims, targetSims](
                    const Graph &g, const RoutingAlgorithmCreator &algoc,
                    const ArbiterCreator &arbc, Generator &gen, int repeat,
                    const std::string &resultsDirectory) {
                    return std::make_unique<ReqRepProtocol>(
                        nSims, targetSims, g, algoc, arbc, gen, repeat,
                        resultsDirectory);
                });
        } else if (token == "CollectiveProtocol") {
            std::string file;
            utils::Cycle addCycles = -1;
            if (!(stream >> file >> addCycles) || addCycles < 0)
                throw std::runtime_error(
                    "CollectiveProtocol needs <file> <addCycles >= 0>: " + line);
            file = resolve(file);
            protocolCreators.push_back(
                [file, addCycles](const Graph &g,
                                  const RoutingAlgorithmCreator &algoc,
                                  const ArbiterCreator &arbc, Generator &gen,
                                  int repeat,
                                  const std::string &resultsDirectory) {
                    return std::make_unique<CollectiveProtocol>(
                        file, addCycles, g, algoc, arbc, gen, repeat,
                        resultsDirectory);
                });
        } else if (token == "TraceProtocol") {
            std::string dagFile, mappingFile;
            stream >> dagFile >> mappingFile;
            dagFile = resolve(dagFile);
            if (!mappingFile.empty())
                mappingFile = resolve(mappingFile);
            protocolCreators.push_back(
                [dagFile, mappingFile](
                    const Graph &g, const RoutingAlgorithmCreator &algoc,
                    const ArbiterCreator &arbc, Generator &gen, int repeat,
                    const std::string &resultsDirectory) {
                    return std::make_unique<TraceProtocol>(
                        dagFile, mappingFile, g, algoc, arbc, gen, repeat,
                        resultsDirectory);
                });
        } else if (token == "FabricProtocol") {
            std::string rest;
            std::getline(stream, rest);
            auto spec = FabricTrafficSpec::parse(rest); // validate early
            fabricTrafficSpecs.push_back(rest);
            protocolCreators.push_back(
                [spec](const Graph &g, const RoutingAlgorithmCreator &algoc,
                       const ArbiterCreator &arbc, Generator &, int repeat,
                       const std::string &resultsDirectory) {
                    return std::make_unique<FabricProtocol>(
                        spec, g, algoc, arbc, repeat, resultsDirectory);
                });
        } else if (token == "CoreProtocol") {
            std::string rest;
            std::getline(stream, rest);
            CoreWorkloadSpec::parse(rest); // validate early
            coreWorkloadSpecs.push_back(rest);
        } else if (token == "MultiRing") {
            std::string file;
            stream >> file;
            if (file.empty())
                throw std::runtime_error("MultiRing needs a system file");
            multiRingSystems.push_back(file);
        } else if (token == "Graph") {
            std::string file;
            stream >> file;
            file = resolve(file);
            graphCreators.push_back(
                [file]() { return std::make_unique<Graph>(file); });
        } else if (token == "TileGraph") {
            std::string file;
            int tileN, tileM;
            stream >> file >> tileN >> tileM;
            file = resolve(file);
            graphCreators.push_back([file, tileN, tileM]() {
                return std::make_unique<TileGraph>(file, tileN, tileM);
            });
        } else if (token == "Mesh") {
            int maxX, maxY;
            stream >> maxX >> maxY;
            graphCreators.push_back(
                [maxX, maxY]() { return std::make_unique<Mesh>(maxX, maxY); });
        } else if (token == "StripedMesh") {
            int maxX, maxY;
            stream >> maxX >> maxY;
            graphCreators.push_back([maxX, maxY]() {
                return std::make_unique<StripedMesh>(maxX, maxY);
            });
        } else if (token == "Torus") {
            int maxX, maxY;
            stream >> maxX >> maxY;
            graphCreators.push_back(
                [maxX, maxY]() { return std::make_unique<Torus>(maxX, maxY); });

        } else if (token == "DijkstraRouting") {
            routingAlgorithmCreators.push_back([](const Graph &g) {
                return std::make_unique<DijkstraRouting>(g);
            });
        } else if (token == "BestEffortXYRouting") {
            // Optional order argument: "XY" (default) or "YX".
            std::string orderS;
            stream >> orderS;
            BestEffortXYRouting::Order order = BestEffortXYRouting::Order::XY;
            if (orderS == "YX") {
                order = BestEffortXYRouting::Order::YX;
            } else if (!orderS.empty() && orderS != "XY") {
                throw std::runtime_error(
                    "BestEffortXYRouting order must be XY or YX, got: " + orderS);
            }
            routingAlgorithmCreators.push_back([order](const Graph &g) {
                return std::make_unique<BestEffortXYRouting>(g, order);
            });
        } else if (token == "DijkstraRoutingPropagateQueueSize") {
            int maxDepth;
            stream >> maxDepth;
            routingAlgorithmCreators.push_back([maxDepth](const Graph &g) {
                return std::make_unique<DijkstraRoutingPropagateQueueSize>(
                    g, maxDepth);
            });
        } else if (token == "DijkstraRoutingPropagateDeflectionValues") {
            int maxDepth;
            stream >> maxDepth;
            routingAlgorithmCreators.push_back([maxDepth](const Graph &g) {
                return std::make_unique<
                    DijkstraRoutingPropagateDeflectionValues>(g, maxDepth);
            });
        } else if (token == "DijkstraRoutingThresholdPropagation") {
            std::vector<int> thresholds;
            int value;
            while (stream >> value) {
                thresholds.push_back(value);
            }
            routingAlgorithmCreators.push_back([thresholds](const Graph &g) {
                return std::make_unique<DijkstraRoutingThresholdPropagation>(
                    g, thresholds);
            });
        } else if (token == "MinimumAverageArbiter") {
            arbiterCreators.push_back([](RoutingAlgorithm &algo) {
                return std::make_unique<MinimumAverageArbiter>(algo);
            });
        } else if (token == "DirectionalArbiter") {
            std::string order;
            stream >> order;
            arbiterCreators.push_back([order](RoutingAlgorithm &algo) {
                return std::make_unique<DirectionalArbiter>(algo, order);
            });
        } else if (token == "RateWithFixedCyclesGenerator") {
            utils::Cycle cycles;
            float rate;
            stream >> cycles >> rate;
            generatorCreators.push_back(
                [cycles, rate](const Graph &g, int seed) {
                    return std::make_unique<RateWithFixedCyclesGenerator>(
                        cycles, rate, g, seed);
                });
        } else if (token == "RateWithFixedPacketsReadProbabilityGenerator") {
            int packets;
            float rate, rProb;
            stream >> packets >> rate >> rProb;
            generatorCreators.push_back(
                [packets, rate, rProb](const Graph &g, int seed) {
                    return std::make_unique<
                        RateWithFixedPacketsReadProbabilityGenerator>(
                        packets, rate, rProb, g, seed);
                });
        } else if (token == "AllToAllReadProbabilityGenerator") {
            int packets;
            float rate, rProb;
            stream >> packets >> rate >> rProb;
            generatorCreators.push_back(
                [packets, rate, rProb](const Graph &g, int seed) {
                    return std::make_unique<AllToAllReadProbabilityGenerator>(
                        packets, rate, rProb, g, seed);
                });
        } else if (token == "PermutationGenerator") {
            int packets;
            float rate;
            stream >> packets >> rate;
            generatorCreators.push_back(
                [packets, rate](const Graph &g, int seed) {
                    return std::make_unique<PermutationGenerator>(packets, rate,
                                                                  g, seed);
                });
        } else if (token == "CoreToMcPermutationGenerator") {
            int packets;
            float rate;
            stream >> packets >> rate;
            generatorCreators.push_back(
                [packets, rate](const Graph &g, int seed) {
                    return std::make_unique<CoreToMcPermutationGenerator>(
                        packets, rate, g, seed);
                });
        } else if (token == "TransposeGenerator") {
            int packets;
            float rate;
            stream >> packets >> rate;
            generatorCreators.push_back(
                [packets, rate](const Graph &g, int seed) {
                    return std::make_unique<TransposeGenerator>(packets, rate, g,
                                                                seed);
                });
        } else if (token == "TornadoGenerator") {
            int packets;
            float rate;
            stream >> packets >> rate;
            generatorCreators.push_back(
                [packets, rate](const Graph &g, int seed) {
                    return std::make_unique<TornadoGenerator>(packets, rate, g,
                                                              seed);
                });
        } else if (token == "BitReversalGenerator") {
            int packets;
            float rate;
            stream >> packets >> rate;
            generatorCreators.push_back(
                [packets, rate](const Graph &g, int seed) {
                    return std::make_unique<BitReversalGenerator>(packets, rate,
                                                                  g, seed);
                });
        } else if (token == "RateWithFixedPacketsGenerator") {
            int packets;
            float rate;
            stream >> packets >> rate;
            generatorCreators.push_back(
                [packets, rate](const Graph &g, int seed) {
                    return std::make_unique<RateWithFixedPacketsGenerator>(
                        packets, rate, g, seed);
                });
        } else if (token == "NoOpGenerator") {
            generatorCreators.push_back([](const Graph &, int) {
                return std::make_unique<NoOpGenerator>();
            });
        } else {
            throw std::runtime_error("Invalid config line : " + line);
        }
    }
    file.close();
}
