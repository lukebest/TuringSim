#ifndef COMPONENT_H
#define COMPONENT_H

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>
class Link;

// Abstract base class for all simulation objects
class Component {
  public:
    // Constructor for component data without coordinates
    Component(int id, int cycles, bool faulty)
        : id(id), cycles(cycles), faulty(faulty) {}

    virtual ~Component() = default;

    // Pure virtual functions to be implemented by derived classes
    virtual void process() = 0;
    virtual std::string getType() const = 0;

    // Getter methods
    int getId() const { return id; }
    int getCycles() const { return cycles; }
    bool isFaulty() const { return faulty; }

  protected:
    int id;
    int cycles;
    bool faulty;
};

// A Node is a component with a physical location (x, y)
class Node : public Component {
  public:
    Node(int id, double x, double y, int cycles, bool faulty, int quadrant = 0)
        : Component(id, cycles, faulty), x(x), y(y), quadrant(quadrant) {}

    // Getters for location
    double getX() const { return x; }
    double getY() const { return y; }

    // Quadrant getter and setter
    int getQuadrant() const { return quadrant; }
    void setQuadrant(int q) { quadrant = q; }

    /** @brief Increment the packet count for this node. */
    void incrementPacketCount() { packetCount_++; }
    /** @brief Get the total packet count for this node. */
    long long getPacketCount() const { return packetCount_; }

    void addAdjacency(Node *adjacentNode, Link *connectingLink) {
        adjacencyList.emplace_back(adjacentNode, connectingLink);
        linkByNeighborId_.emplace(adjacentNode->getId(), connectingLink);
    }
    const std::vector<std::pair<Node *, Link *>> &getAdjacencyList() const {
        return adjacencyList;
    }
    Link *getLinkTo(int neighborId) const {
        auto it = linkByNeighborId_.find(neighborId);
        return it != linkByNeighborId_.end() ? it->second : nullptr;
    }
    void removeAdjacency(Node *neighbor) {
        adjacencyList.erase(
            std::remove_if(adjacencyList.begin(), adjacencyList.end(),
                           [neighbor](const std::pair<Node *, Link *> &pair) {
                               return pair.first == neighbor;
                           }),
            adjacencyList.end());
        linkByNeighborId_.erase(neighbor->getId());
    }

    virtual bool isRouter() const { return false; }

    virtual bool canPerformUTurn() const { return false; }
    virtual bool countsAsSkippedUTurn() const { return false; }

  protected:
    double x, y;
    int quadrant; ///< Quadrant assignment: Q1, Q2, Q3, Q4 (or 0 for
                  ///< boundary/unassigned)
    std::vector<std::pair<Node *, Link *>> adjacencyList;
    std::unordered_map<int, Link *> linkByNeighborId_;
    long long packetCount_ =
        0; ///< Total packets that have passed through this node
};

#endif // COMPONENT_H
