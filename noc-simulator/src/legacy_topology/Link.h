#ifndef LINK_H
#define LINK_H

#include "Component.h"

/**
 * @class Link
 * @brief Physical connection between two nodes.
 *
 * Links represent the wires/channels in the NoC. They are valid only if
 * they connect two non-faulty nodes. They have a specific delay (in cycles).
 */
class Link : public Component {
  public:
    /**
     * @brief Constructor.
     * @param id Unique Link ID.
     * @param source Pointer to source Node.
     * @param destination Pointer to destination Node.
     * @param cycles Latency of the link (cycles to traverse).
     * @param faulty Initial fault status.
     */
    Link(int id, Node *source, Node *destination, int cycles, bool faulty);

    void process() override;
    std::string getType() const override { return "Link"; }

    /** @brief Get the source node. */
    Node *getSource() const { return source; }
    /** @brief Get the destination node. */
    Node *getDestination() const { return destination; }

    /** @brief Increment the packet count for this link. */
    void incrementPacketCount() { packetCount_++; }
    /** @brief Get the total packet count for this link. */
    long long getPacketCount() const { return packetCount_; }

  private:
    Node *source;
    Node *destination;
    long long packetCount_ = 0; ///< Total packets that have traversed this link
};

#endif // LINK_H
