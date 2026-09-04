#ifndef RATE_WITH_FIXED_PACKETS_READ_PROBABILITY_GENERATOR_H
#define RATE_WITH_FIXED_PACKETS_READ_PROBABILITY_GENERATOR_H

#include "Generator.h"
#include <sstream>

class RateWithFixedPacketsReadProbabilityGenerator : public Generator {
  public:
    int packets;
    float rate, rProb;

    RateWithFixedPacketsReadProbabilityGenerator(int packets, float rate,
                                                 float rProb, const Graph &g,
                                                 int seed);

    ~RateWithFixedPacketsReadProbabilityGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "RateWithFixedPacketsReadProbabilityGenerator-" << rProb << "_"
           << packets << "Packets_Rate" << rate;
        return st.str();
    }
};

#endif
