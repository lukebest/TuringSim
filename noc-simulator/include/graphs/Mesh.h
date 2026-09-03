#ifndef MESH_H
#define MESH_H

#include "Graph.h"
#include <string>

class Mesh : public Graph {
  public:
    std::string name;

    Mesh(int maxX, int maxY);

    ~Mesh() override = default;

    inline std::string getName() const override { return name; }
};

#endif
