#ifndef TORUS_H
#define TORUS_H

#include "Mesh.h"

// 2D torus: a Mesh plus wrap-around links joining the first and last node of
// every row and column, so every node has degree 4. Wrap is added on any axis
// with at least 2 nodes; a single-node axis is skipped (the wrap would be a
// self-loop). On a 2-node axis the wrap and mesh links are the two parallel
// links of a 2-node ring.
class Torus : public Mesh {
  public:
    Torus(int maxX, int maxY);

    ~Torus() override = default;
};

#endif
