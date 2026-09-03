#ifndef ALL_TO_ALL_READ_PROBABILITY_GENERATOR_H
#define ALL_TO_ALL_READ_PROBABILITY_GENERATOR_H

#include "Generator.h"
#include <iomanip>
#include <sstream>

// All-to-all traffic: every processing element (Core *and* MemoryController) is
// a potential source, and each generated packet targets a uniformly random
// *other* PE. This is the all-to-all counterpart of
// RateWithFixedPacketsReadProbabilityGenerator (which is Core->MC only); same
// parameters (total packets, per-source per-cycle rate, read probability) so
// the two traffic patterns are directly comparable.
class AllToAllReadProbabilityGenerator : public Generator {
  public:
    int packets;
    float rate, rProb;

    AllToAllReadProbabilityGenerator(int packets, float rate, float rProb,
                                     const Graph &g, int seed);

    ~AllToAllReadProbabilityGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "AllToAllReadProbabilityGenerator-" << rProb << "_" << packets
           << "Packets_Rate" << rate;
        return st.str();
    }
};

#endif
