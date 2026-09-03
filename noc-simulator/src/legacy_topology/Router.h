#ifndef ROUTER_H
#define ROUTER_H

#include "Component.h"

/**
 * @class Router
 * @brief Represents a router node in the network.
 *
 * Routers forward packets between links. They have processing delays
 * and can handle injection/ejection of packets.
 */
class Router : public Node {
  public:
    using Node::Node; // Inherit Node's constructor
    void process() override;
    bool isRouter() const override { return true; }
};

/**
 * @class LargeRouter
 * @brief High-capacity or complex router variant.
 */
class LargeRouter : public Router {
  public:
    using Router::Router; // Inherit Router's constructor
    void process() override;
    std::string getType() const override { return "LargeRouter"; }
};

/**
 * @class SmallRouter
 * @brief Low-power or simple router variant.
 */
class SmallRouter : public Router {
  public:
    using Router::Router; // Inherit Router's constructor
    void process() override;
    std::string getType() const override { return "SmallRouter"; }
};

/**
 * @class UTurnRouter
 * @brief Specialized router allowing immediate U-turns.
 *
 * Used in specific topologies where packets may need to reverse direction
 * (e.g., leaf nodes or special bypass links).
 */
class UTurnRouter : public Router {
  public:
    using Router::Router;
    void process() override { /* Standard process */ }
    std::string getType() const override { return "UTurnRouter"; }

    /**
     * @brief Checks if U-turns are allowed.
     * @return true for UTurnRouter.
     */
    bool canPerformUTurn() const override { return true; }

    /**
     * @brief Checks if skipping this router counts as a missed opportunity.
     * @return true.
     */
    bool countsAsSkippedUTurn() const override { return true; }
};

#endif // ROUTER_H
