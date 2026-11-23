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

static const char *const usage =
    "Usage: simulator --config <file> --data <dir> --results-dir <dir>\n"
    "  --config <file>      simulation config\n"
    "  --data <dir>         base folder for relative paths in the config\n"
    "  --results-dir <dir>  output folder (must exist)\n";

static int run(int argc, char **argv) {
    namespace fs = std::filesystem;

    std::string configFile, dataDirectory, resultsDirectory;

    for (int argIter = 1; argIter < argc; argIter++) {
        std::string arg = argv[argIter];
        if (arg == "--help") {
            std::cout << usage;
            return 0;
        }
        std::string *value = arg == "--config"        ? &configFile
                             : arg == "--data"        ? &dataDirectory
                             : arg == "--results-dir" ? &resultsDirectory
                                                      : nullptr;
        if (value == nullptr || argIter + 1 >= argc) {
            std::cerr << "error: "
                      << (value == nullptr ? "unknown argument "
                                           : "missing value for ")
                      << arg << "\n"
                      << usage;
            return 2;
        }
        *value = argv[++argIter];
    }

    if (configFile.empty() || dataDirectory.empty() ||
        resultsDirectory.empty()) {
        std::cerr << "error: --config, --data and --results-dir are required\n"
                  << usage;
        return 2;
    }

    if (!fs::is_regular_file(configFile))
        throw std::runtime_error("config file not found: " + configFile);
    if (!fs::is_directory(dataDirectory))
        throw std::runtime_error("data folder not found: " + dataDirectory);
    if (!fs::is_directory(resultsDirectory))
        throw std::runtime_error("results folder not found: " +
                                 resultsDirectory);

    std::cerr << ">>> CONFIG FILE : " << fs::absolute(configFile).string()
              << std::endl;
    std::cerr << ">>> DATA DIRECTORY : "
              << fs::absolute(dataDirectory).string() << std::endl;
    std::cerr << ">>> RESULTS DIRECTORY : "
              << fs::absolute(resultsDirectory).string() << std::endl;

    SimulationConfig config(configFile, dataDirectory);
    std::cerr << ">>> PARSED CONFIG" << std::endl;

    // Keep a copy of the config with the results, unless it already is that
    // copy (copying a file onto itself fails).
    const fs::path configCopy = fs::path(resultsDirectory) / "config.txt";
    if (!fs::exists(configCopy) || !fs::equivalent(configFile, configCopy))
        fs::copy_file(configFile, configCopy,
                      fs::copy_options::overwrite_existing);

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
            "FabricProtocol on Mesh/StripedMesh/TileGraph/Graph needs a generator line; add NoOpGenerator");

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

    return 0;
}

int main(int argc, char **argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception &e) {
        std::cerr << "error: " << e.what() << std::endl;
        return 1;
    }
}
