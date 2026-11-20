#ifndef STRIPED_MESH_H
#define STRIPED_MESH_H

#include "Mesh.h"

// 2D mesh with diagonal stripes of roles: MeshCore where (x - y) mod 3 == 1,
// MeshMC elsewhere, so core-to-MC generators have memory controllers.
class StripedMesh : public Mesh {
  public:
    StripedMesh(int maxX, int maxY);

    ~StripedMesh() override = default;
};

#endif
