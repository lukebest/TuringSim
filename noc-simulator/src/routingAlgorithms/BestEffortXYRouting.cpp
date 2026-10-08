#include "BestEffortXYRouting.h"
#include "Utils.h"

// Minimal-hop direction along one axis: `forward` increases the coordinate,
// `backward` decreases it. On a wrapped axis (torus) we take whichever way round
// is shorter. Returns utils::None when the coordinate is already matched.
static utils::Direction axisDirection(int from, int to, int size, bool wrap,
                                      utils::Direction forward,
                                      utils::Direction backward) {
    if (from == to)
        return utils::None;
    if (!wrap)
        return to > from ? forward : backward;
    int fwd = ((to - from) % size + size) % size; // hops going forward
    return fwd <= size - fwd ? forward : backward;
}

utils::Direction
BestEffortXYRouting::preferredDirection(const Packet &packet, int node) const {
    auto [cx, cy] = g.coordinates[node];
    auto [tx, ty] = g.coordinates[packet.destination];

    // Minimal direction on each axis (South = +x / North = -x, East = +y /
    // West = -y), wrap-aware where the topology wraps.
    utils::Direction xDir = axisDirection(cx, tx, g.maxX + 1, g.wrapsAroundX,
                                          utils::South, utils::North);
    utils::Direction yDir = axisDirection(cy, ty, g.maxY + 1, g.wrapsAroundY,
                                          utils::East, utils::West);

    // Dimension order: resolve the primary axis first, then the secondary.
    utils::Direction primary = (order == Order::XY) ? xDir : yDir;
    utils::Direction secondary = (order == Order::XY) ? yDir : xDir;
    utils::Direction dir = (primary != utils::None) ? primary : secondary;

    // Asymmetric-topology workaround: if that direction would U-turn back out
    // the entry port at a router that cannot U-turn, take the other dimension
    // instead. Mesh / torus nodes can U-turn, so this never triggers there.
    if (dir == utils::opposite(packet.previousDirection) && !g.canUTurn(node))
        dir = secondary;

    return dir;
}

std::array<int, 4>
BestEffortXYRouting::getPreferences(const Packet &packet, int node) const {
    utils::Direction preferred = preferredDirection(packet, node);
    utils::Direction entryPort = utils::opposite(packet.previousDirection);

    std::array<int, 4> preferences{utils::INF, utils::INF, utils::INF,
                                   utils::INF};

    for (auto dir : utils::allDirections) {
        if (g.adjacencyList[node][dir] == -1)
            continue; // no link this way

        // A U-turn (exit == entry port) is only legal at U-turn-capable routers.
        // It must be excluded here because, when three packets meet, the arbiter
        // allows full permutations and only an INF cost rules a U-turn out.
        if (dir == entryPort && !g.canUTurn(node))
            continue;

        // Two levels only: the preferred XY/YX direction, or an equally
        // non-preferred (but legal) direction. No ranking among the rest.
        preferences[dir] = (dir == preferred) ? COST_PREFERRED : COST_OTHER;
    }

    return preferences;
}
