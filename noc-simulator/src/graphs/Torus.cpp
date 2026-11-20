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

    LinkRecord link = linkDefaults;
    if (wrapsAroundX) {
        for (int y = 0; y <= maxY; y++) {
            link.from = getId(maxX, y), link.to = getId(0, y);
            link.direction = utils::South;
            addLink(link);
            link.from = getId(0, y), link.to = getId(maxX, y);
            link.direction = utils::North;
            addLink(link);
        }
    }
    if (wrapsAroundY) {
        for (int x = 0; x <= maxX; x++) {
            link.from = getId(x, maxY), link.to = getId(x, 0);
            link.direction = utils::East;
            addLink(link);
            link.from = getId(x, 0), link.to = getId(x, maxY);
            link.direction = utils::West;
            addLink(link);
        }
    }
}
