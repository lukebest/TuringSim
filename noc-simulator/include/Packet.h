#ifndef PACKET_H
#define PACKET_H

#include "Utils.h"

struct Packet {
    int destination;
    utils::Direction previousDirection;
    int source;
};

#endif // PACKET_H
