#ifndef TORNADO_GENERATOR_H
#define TORNADO_GENERATOR_H

#include "Generator.h"
#include <iomanip>
#include <sstream>

// Tornado traffic, defined only for a Mesh / Torus: the PE at (x, y) sends to
// the PE at ((x + ceil(X/2) - 1) mod X, (y + ceil(Y/2) - 1) mod Y), i.e. it
// shifts almost half-way around each ring (Dally & Towles). Works for any grid
// size, square or not, power of two or not, as long as at least one axis has
// size >= 3 (otherwise both shifts are 0 and there is no traffic). Aborts
// (ASSERT) on any non-Mesh/Torus topology. READ requests only.
class TornadoGenerator : public Generator {
  public:
    int packets;
    float rate;

    TornadoGenerator(int packets, float rate, const Graph &g, int seed);

    ~TornadoGenerator() override = default;

    inline std::string getName() const override {
        std::ostringstream st;
        st << std::fixed << std::setprecision(2);
        st << "TornadoGenerator_" << packets << "Packets_Rate" << rate;
        return st.str();
    }
};

#endif
