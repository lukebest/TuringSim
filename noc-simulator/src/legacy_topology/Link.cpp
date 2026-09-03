#include "Link.h"
#include "Component.h" // Include the full definition of Node
#include <iostream>

Link::Link(int id, Node *source, Node *destination, int cycles, bool faulty)
    : Component(id, cycles, faulty), source(source), destination(destination) {}

void Link::process() {
    if (source && destination) {
        std::cout << "Processing in Link connecting Node " << source->getId()
                  << " to Node " << destination->getId() << std::endl;
    } else {
        std::cout << "Processing in Link with missing endpoints" << std::endl;
    }
}
