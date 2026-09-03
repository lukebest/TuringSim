#ifndef TRANSPOSE_GENERATOR_H
#define TRANSPOSE_GENERATOR_H

#include "Generator.h"
#include <iomanip>
#include <sstream>

// Transpose traffic, defined only for a square Mesh / Torus: the PE at (x, y)
// sends to the PE at (y, x). Diagonal PEs (x == y) map to themselves and so
// have no traffic. Aborts (ASSERT) on any non-Mesh/Torus topology or a
// non-square grid. READ requests only.
class TransposeGenerator : public Generator {
  public:
    int packets;
    float rate;

    TransposeGenerator(int packets, float rate, const Graph &g, int seed);

    ~TransposeGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "TransposeGenerator_" << packets << "Packets_Rate" << rate;
        return st.str();
    }
};

#endif
