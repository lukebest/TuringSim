#include "ConfigParser.h"
#include "CoreProtocol.h"
#include "FabricProtocol.h"
#include "Graph.h"
#include "Protocol.h"
#include "Utils.h"
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

// #undef _OPENMP
#ifdef _OPENMP
#include <omp.h>
#endif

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

    // Multi-ring systems (fabric layer): (FabricProtocol | CoreProtocol) x
    // repeat. Routing algorithms, arbiters and generators belong to the grid
    // engine and do not apply here.
    if (!config.coreWorkloadSpecs.empty() && config.multiRingSystems.empty())
        throw std::runtime_error("CoreProtocol needs a MultiRing topology");
    if (!config.multiRingSystems.empty()) {
        if (config.fabricTrafficSpecs.empty() && config.coreWorkloadSpecs.empty())
            throw std::runtime_error("MultiRing topologies need at least one FabricProtocol or CoreProtocol line");
        if (config.protocolCreators.size() > config.fabricTrafficSpecs.size())
            std::cerr << ">>> NOTE: only FabricProtocol and CoreProtocol run on MultiRing topologies" << std::endl;
        for (const auto &system : config.multiRingSystems) {
            for (const auto &specText : config.fabricTrafficSpecs) {
                auto spec = FabricTrafficSpec::parse(specText);
                for (int repeat = 0; repeat < config.numRepeats; repeat++)
                    runMultiRingExperiment(system, spec, repeat, resultsDirectory);
            }
            for (const auto &specText : config.coreWorkloadSpecs) {
                auto spec = CoreWorkloadSpec::parse(specText);
                for (int repeat = 0; repeat < config.numRepeats; repeat++)
                    runMultiRingCoreExperiment(system, spec, repeat, resultsDirectory);
            }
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

                            auto prot = protocolCreator(
                                *g, routingAlgorithmCreator, arbiterCreator,
                                *generator, repeat, resultsDirectory);

#ifdef _OPENMP
#pragma omp critical
#endif
                            {
                                std::cerr << ">>> RUNNING " << prot->getName()
                                          << std::endl;
                            }

                            prot->run();

                            prot->writeMetrics();
                        }
                    }
                }
            }
        }
    }
}
