#ifndef CORE_TO_MC_PERMUTATION_GENERATOR_H
#define CORE_TO_MC_PERMUTATION_GENERATOR_H

#include "Generator.h"
#include <iomanip>
#include <sstream>

// Permutation traffic from Cores to MemoryControllers: each Core is assigned two
// unique MCs (no MC is shared between Cores) chosen once from the seed, and sends
// to those two MCs in alternation. Needs at least 2 * (#cores) MCs. READ only.
class CoreToMcPermutationGenerator : public Generator {
  public:
    int packets;
    float rate;

    CoreToMcPermutationGenerator(int packets, float rate, const Graph &g,
                                 int seed);

    ~CoreToMcPermutationGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "CoreToMcPermutationGenerator_" << packets << "Packets_Rate"
           << rate;
        return st.str();
    }
};

#endif
