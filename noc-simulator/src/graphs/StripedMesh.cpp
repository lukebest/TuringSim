#include "StripedMesh.h"
#include <string>

StripedMesh::StripedMesh(int maxX_, int maxY_) : Mesh(maxX_, maxY_, true) {
    name = "StripedMesh" + std::to_string(maxX + 1) + "x" + std::to_string(maxY + 1);
}
