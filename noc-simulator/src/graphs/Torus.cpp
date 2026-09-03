#include "Torus.h"
#include "Utils.h"
#include <string>

Torus::Torus(int maxX_, int maxY_) : Mesh(maxX_, maxY_) {
    // Start from the mesh built by the base constructor, then rename and add the
    // wrap-around links.
    name = "Torus" + std::to_string(maxX + 1) + "x" + std::to_string(maxY + 1);

    // Wrap an axis with at least 2 nodes. A single-node axis is skipped (the
    // wrap would be a self-loop); a 2-node axis gets the wrap link too, which
    // together with the mesh link forms the two parallel links of a 2-node ring.
    wrapsAroundX = (maxX + 1) >= 2;
    wrapsAroundY = (maxY + 1) >= 2;

    auto getId = [&](int x, int y) { return y * (maxX + 1) + x; };

    if (wrapsAroundX) {
        for (int y = 0; y <= maxY; y++) {
            addDirectedLink(getId(maxX, y), utils::South, getId(0, y));
            addDirectedLink(getId(0, y), utils::North, getId(maxX, y));
        }
    }
    if (wrapsAroundY) {
        for (int x = 0; x <= maxX; x++) {
            addDirectedLink(getId(x, maxY), utils::East, getId(x, 0));
            addDirectedLink(getId(x, 0), utils::West, getId(x, maxY));
        }
    }
}
