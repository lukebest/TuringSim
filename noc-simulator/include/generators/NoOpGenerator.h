#ifndef NO_OP_GENERATOR_H
#define NO_OP_GENERATOR_H

#include "Generator.h"

// Generates nothing. Exists so the generator loop in main.cpp runs the
// protocol once, for protocols that drive traffic themselves (TraceProtocol).
class NoOpGenerator : public Generator {
  public:
    std::string getName() const override { return "NoOpGenerator"; }
};

#endif
