#include "Arbiter.h"
#include "ConfigParser.h"
#include "DijkstraRouting.h"
#include "FabricProtocol.h"
#include "Generator.h"
#include "Graph.h"
#include "MinimumAverageArbiter.h"
#include "Packet.h"
#include "Protocol.h"
#include "ReqRepProtocol.h"
#include "RoutingAlgorithm.h"
#include "Simulator.h"
#include "Utils.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>

// #undef _OPENMP
#ifdef _OPENMP
#include <omp.h>
#endif

void testing(const std::string &results) {

    Graph g("data/Mesh4x4");
    RoutingAlgorithmCreator algoc = [](const Graph &g) {
        return std::make_unique<DijkstraRouting>(g);
    };
    ArbiterCreator arbc = [](RoutingAlgorithm &algo) {
        return std::make_unique<MinimumAverageArbiter>(algo);
    };

    struct MyGen : Generator {
        std::string getName() const override { return "MyGen_Rate0.00"; }
    };

    MyGen gen;
    gen.loadPacket(3, 8, Generator::Read, 0);

    ReqRepProtocol prot(2, {0, 1, 0, 1}, g, algoc, arbc, gen, 0, results);
    prot.run();
    prot.writeMetrics();
}

int main(int argc, char **argv) {

    std::string resultsDirectory;

    int argIter = 1;
    while (argIter < argc) {
        std::string arg = argv[argIter];
        if (arg == "--results-dir" && argIter + 1 < argc) {
            resultsDirectory = argv[argIter + 1];
            argIter += 2;
            continue;
        }
        argIter++;
    }

    if (resultsDirectory.size() == 0) {
        throw std::runtime_error(
            "Results directory should be passed after flag --results-dir");
    }

    std::cerr << ">>> RESULTS DIRECTORY : " << resultsDirectory << std::endl;

    // testing(resultsDirectory);
    // return 0;

    SimulationConfig config("config.txt");
    std::cerr << ">>> PARSED CONFIG" << std::endl;

    std::filesystem::copy_file("config.txt",
                               std::filesystem::path(resultsDirectory) / "config.txt",
                               std::filesystem::copy_options::overwrite_existing);

// #undef _OPENMP
#ifdef _OPENMP

    int numThreads = omp_get_max_threads();
    // int numThreads = 24;
    // omp_set_num_threads(numThreads);
    std::cerr << ">>> Using " << numThreads << " parallel threads" << std::endl;
#else
    std::cerr << ">>> Running sequentially (OpenMP not available)" << std::endl;
#endif

    // Multi-ring systems (fabric layer): FabricProtocol x repeat. Routing
    // algorithms, arbiters and generators belong to the grid engine and do
    // not apply here.
    if (!config.multiRingSystems.empty()) {
        if (config.fabricTrafficSpecs.empty())
            throw std::runtime_error("MultiRing topologies need at least one FabricProtocol line");
        if (config.protocolCreators.size() > config.fabricTrafficSpecs.size())
            std::cerr << ">>> NOTE: only FabricProtocol runs on MultiRing topologies" << std::endl;
        for (const auto &system : config.multiRingSystems)
            for (const auto &specText : config.fabricTrafficSpecs) {
                auto spec = FabricTrafficSpec::parse(specText);
                for (int repeat = 0; repeat < config.numRepeats; repeat++)
                    runMultiRingExperiment(system, spec, repeat, resultsDirectory);
            }
    }

    // FabricProtocol drives its own traffic; on grid topologies it still runs
    // inside the generator loop, so it needs NoOpGenerator (like TraceProtocol).
    if (!config.fabricTrafficSpecs.empty() && !config.graphCreators.empty() &&
        config.generatorCreators.empty())
        throw std::runtime_error(
            "FabricProtocol on Mesh/Torus/TileGraph/Graph needs a generator line; add NoOpGenerator");

    for (const auto &graphCreator : config.graphCreators) {
        const auto g = graphCreator();
        g->writeToFile(resultsDirectory);

#ifdef _OPENMP
#pragma omp parallel for collapse(5) schedule(dynamic)
#endif
        for (const auto &protocolCreator : config.protocolCreators) {

            for (const auto &routingAlgorithmCreator :
                 config.routingAlgorithmCreators) {

                for (const auto &arbiterCreator : config.arbiterCreators) {

                    for (const auto &generatorCreator :
                         config.generatorCreators) {

                        for (int repeat = 0; repeat < config.numRepeats;
                             repeat++) {

                            auto generator = generatorCreator(*g, 42 + repeat);

                            std::cerr << "CREATING PROTOCOL" << std::endl;
                            auto prot = protocolCreator(
                                *g, routingAlgorithmCreator, arbiterCreator,
                                *generator, repeat, resultsDirectory);
                            std::cerr << "CREATED PROTOCOL" << std::endl;

#ifdef _OPENMP
#pragma omp critical
#endif
                            {
                                std::cerr << ">>> RUNNING " << prot->getName()
                                          << std::endl;
                            }

                            prot->run();

                            prot->writeMetrics();
                            // prot->writeStatistics(resultsDirectory);
                            // prot->writeHeatmap(resultsDirectory);
                            // prot->writeAnimation(resultsDirectory, 70'000,
                            //                     70'100);
                        }
                    }
                }
            }
        }
    }
}
