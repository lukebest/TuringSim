#ifndef TILE_GRAPH_H
#define TILE_GRAPH_H

#include "Graph.h"
#include <string>

class TileGraph : public Graph {
  public:
    int tileN, tileM;

    TileGraph(const std::string &filepath, int n, int m);

    ~TileGraph() override = default;
};

#endif
