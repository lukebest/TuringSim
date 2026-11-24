#ifndef CONFIG_PARSER_H
#define CONFIG_PARSER_H

#include "Arbiter.h"
#include "Generator.h"
#include "Protocol.h"
#include "RoutingAlgorithm.h"
#include <filesystem>
#include <vector>

class SimulationConfig {
  public:
    SimulationConfig(const std::string &filepath,
                     const std::filesystem::path &dataDirectory);

    std::vector<GraphCreator> graphCreators;
    std::vector<RoutingAlgorithmCreator> routingAlgorithmCreators;
    std::vector<ArbiterCreator> arbiterCreators;
    std::vector<GeneratorCreator> generatorCreators;
    std::vector<ProtocolCreator> protocolCreators;

    // Composable-fabric extensions. `MultiRing <system.cfg>` is a topology of
    // the same kind as Mesh/StripedMesh/TileGraph/Graph; it only runs with
    // FabricProtocol (the other protocols need a 4-direction Graph).
    std::vector<std::string> multiRingSystems;
    std::vector<std::string> fabricTrafficSpecs;
    // `CoreProtocol key=value ...`: closed-loop AI core workloads, MultiRing only.
    std::vector<std::string> coreWorkloadSpecs;

    int numRepeats = 1;
};

#endif // CONFIG_PARSER_H
