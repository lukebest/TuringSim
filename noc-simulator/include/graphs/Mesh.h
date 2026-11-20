#ifndef MESH_H
#define MESH_H

#include "Graph.h"
#include <string>

// 2D mesh of MeshCore nodes, numbered row by row (id = y * X + x).
class Mesh : public Graph {
  public:
    Mesh(int maxX, int maxY) : Mesh(maxX, maxY, false) {}

    ~Mesh() override = default;

  protected:
    // striped: MeshCore where (x - y) mod 3 == 1, MeshMC elsewhere
    Mesh(int maxX, int maxY, bool striped);
};

#endif
