#ifndef RATE_WITH_FIXED_CYCLES_GENERATOR_H
#define RATE_WITH_FIXED_CYCLES_GENERATOR_H

#include "Generator.h"
#include <sstream>

// WARNING: only generates READ requests
class RateWithFixedCyclesGenerator : public Generator {
  public:
    utils::Cycle cycles;
    float rate;

    RateWithFixedCyclesGenerator(utils::Cycle cycles, float rate,
                                 const Graph &g, int seed);

    ~RateWithFixedCyclesGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "RateWithFixedCyclesGenerator_" << cycles << "Cycles_Rate"
           << rate;
        return st.str();
    }
};

#endif
