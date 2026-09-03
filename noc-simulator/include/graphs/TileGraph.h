#ifndef TILE_GRAPH_H
#define TILE_GRAPH_H

#include "Graph.h"
#include <string>

class TileGraph : public Graph {
  public:
    int tileN, tileM;
    std::string name;

    TileGraph(const std::string &filepath, int n, int m);

    ~TileGraph() override = default;

    inline std::string getName() const override { return name; }
};

#endif
