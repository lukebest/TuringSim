#ifndef MESH_H
#define MESH_H

#include "Graph.h"
#include <string>

class Mesh : public Graph {
  public:
    Mesh(int maxX, int maxY);

    ~Mesh() override = default;
};

#endif
