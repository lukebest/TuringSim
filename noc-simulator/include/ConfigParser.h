#ifndef CONFIG_PARSER_H
#define CONFIG_PARSER_H

#include "Arbiter.h"
#include "Generator.h"
#include "Protocol.h"
#include "RoutingAlgorithm.h"
#include <vector>

class SimulationConfig {
  public:
    SimulationConfig(const std::string &filepath);

    std::vector<GraphCreator> graphCreators;
    std::vector<RoutingAlgorithmCreator> routingAlgorithmCreators;
    std::vector<ArbiterCreator> arbiterCreators;
    std::vector<GeneratorCreator> generatorCreators;
    std::vector<ProtocolCreator> protocolCreators;

    int numRepeats = 0;
};

#endif // CONFIG_PARSER_H
