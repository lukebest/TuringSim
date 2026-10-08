#ifndef BEST_EFFORT_XY_ROUTING_H
#define BEST_EFFORT_XY_ROUTING_H

#include "RoutingAlgorithm.h"
#include "Utils.h"
#include <string>

// Best-Effort dimension-ordered (XY / YX) routing. A simple, self-contained
// geometric router: no shortest-path tables, no precomputation, O(degree) per
// call. It only looks at the current node's coordinates, the destination's
// coordinates, and the port the packet came in through.
//
// Coordinate / direction convention of this simulator (see Mesh.cpp):
//     South = +x      North = -x          (x is the first coordinate)
//     East  = +y      West  = -y          (y is the second coordinate)
//
// getPreferences() returns a cost per direction; the arbiter then assigns each
// packet at a router a distinct output direction minimising total cost. There
// are only two levels:
//     0    preferred  - the single dimension-ordered XY/YX direction
//     1    other      - every other legal direction, all equally non-preferred
//   INF    no link, or a U-turn at a router that cannot U-turn
// There is deliberately NO ranking among the non-preferred directions: once the
// packet cannot take its XY/YX direction, any remaining legal output is just as
// good. "Best-effort": the packet takes its preferred direction when it can,
// and is pushed onto some other (arbitrary) legal direction only when contention
// forces it.
//
// Torus: on an axis that wraps (Graph::wrapsAroundX/Y) the productive direction
// is whichever way round closes the coordinate gap in fewer hops.
//
// Non-mesh U-turn trick: on a router that cannot U-turn, if the dimension-
// ordered direction would send the packet straight back out its entry port (a
// U-turn, e.g. after it was deflected past its destination row/column), prefer
// the other dimension instead. On the mesh/torus every node can U-turn, so this
// never triggers there.
class BestEffortXYRouting : public RoutingAlgorithm {
  public:
    enum class Order { XY, YX };

    Order order;

    // Two levels only (lower = preferred). No ranking among non-preferred
    // directions.
    static constexpr int COST_PREFERRED = 0;
    static constexpr int COST_OTHER = 1;

    BestEffortXYRouting(const Graph &g, Order order = Order::XY)
        : RoutingAlgorithm(g), order(order) {}

    ~BestEffortXYRouting() override = default;

    std::string getName() const override {
        return std::string("BestEffortXYRouting") +
               (order == Order::XY ? "XY" : "YX");
    }

    // The single dimension-ordered productive direction for a packet at `node`,
    // applying the non-mesh U-turn dimension-switch trick. utils::None only when
    // no further movement is needed on either axis (i.e. already at the
    // destination, which the simulator delivers before routing).
    utils::Direction preferredDirection(const Packet &packet, int node) const;

    std::array<int, 4> getPreferences(const Packet &packet,
                                      int node) const override;

    // Stateless: nothing to propagate or reset between cycles.
    void updateWeights(int, utils::PropagationInfo) override {}
    void clear() override {}
};

#endif
