#ifndef PERMUTATION_GENERATOR_H
#define PERMUTATION_GENERATOR_H

#include "Generator.h"
#include <iomanip>
#include <sstream>

// Permutation traffic over all processing elements (Cores and MemoryControllers
// treated alike): a fixed random bijection in which every PE sends to one unique
// other PE and receives from one unique PE (no self-traffic). The permutation is
// chosen once from the seed and held for the whole run. READ requests only.
class PermutationGenerator : public Generator {
  public:
    int packets;
    float rate;

    PermutationGenerator(int packets, float rate, const Graph &g, int seed);

    ~PermutationGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "PermutationGenerator_" << packets << "Packets_Rate" << rate;
        return st.str();
    }
};

#endif
