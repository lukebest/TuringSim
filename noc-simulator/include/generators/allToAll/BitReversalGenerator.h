#ifndef BIT_REVERSAL_GENERATOR_H
#define BIT_REVERSAL_GENERATOR_H

#include "Generator.h"
#include <iomanip>
#include <sstream>

// Bit-reversal traffic, defined only for a Mesh / Torus: the PE with id i sends
// to the PE whose id is i with its ceil(log2(N)) address bits reversed.
// Palindromic ids map to themselves; when N is not a power of two, ids whose
// reversal lands outside [0, N) also have no partner. Both carry no traffic.
// Aborts (ASSERT) on any non-Mesh/Torus topology. READ requests only.
class BitReversalGenerator : public Generator {
  public:
    int packets;
    float rate;

    BitReversalGenerator(int packets, float rate, const Graph &g, int seed);

    ~BitReversalGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "BitReversalGenerator_" << packets << "Packets_Rate" << rate;
        return st.str();
    }
};

#endif
