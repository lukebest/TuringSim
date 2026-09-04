#ifndef RATE_WITH_FIXED_PACKETS_GENERATOR_H
#define RATE_WITH_FIXED_PACKETS_GENERATOR_H

#include "Generator.h"
#include <sstream>

// WARNING: only generates READ requests
class RateWithFixedPacketsGenerator : public Generator {
  public:
    int packets;
    float rate;

    RateWithFixedPacketsGenerator(int packets, float rate, const Graph &g,
                                  int seed);

    ~RateWithFixedPacketsGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "RateWithFixedPacketsGenerator_" << packets << "Packets_Rate"
           << rate;
        return st.str();
    }
};

#endif
