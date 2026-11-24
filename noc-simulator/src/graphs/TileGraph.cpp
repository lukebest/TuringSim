#include "TileGraph.h"
#include "Utils.h"
#include <set>
#include <stdexcept>

TileGraph::TileGraph(const std::string &filepath, int tileN, int tileM)
    : Graph(filepath), tileN(tileN), tileM(tileM) {

    name =
        std::to_string(tileN) + "x" + std::to_string(tileM) + Graph::getName();

    int originalN = n;
    int originalMaxX = maxX;
    int originalMaxY = maxY;

    n = n * tileN * tileM;
    maxX = maxX * tileN + (tileN - 1);
    maxY = maxY * tileM + (tileM - 1);

    coordinates.resize(n, {-1, -1});
    nodeType.resize(n);
    ejectionLatency.resize(n);
    injectionPorts.resize(n);
    ejectionPorts.resize(n);
    adjacencyList.resize(n, {-1, -1, -1, -1});
    linkLatency.resize(n, {0, 0, 0, 0});
    areConnected.resize(n);
    for (auto &row : areConnected) {
        row.resize(n);
    }

    for (int row = 0; row < tileN; row++) {
        for (int col = 0; col < tileM; col++) {
            if (row == 0 && col == 0)
                continue;

            for (int nid = 0; nid < originalN; nid++) {

                int newId = (row * tileM + col) * originalN + nid;

                NodeRecord node = nodeDefaults;
                node.id = newId;
                node.x = coordinates[nid].first + (originalMaxX + 1) * row;
                node.y = coordinates[nid].second + (originalMaxY + 1) * col;
                node.role = nodeType[nid];
                node.ejectionLatency = ejectionLatency[nid];
                node.injectionPorts = injectionPorts[nid];
                node.ejectionPorts = ejectionPorts[nid];
                addNode(node);
            }

            for (int uid = 0; uid < originalN; uid++) {
                for (auto dir : utils::allDirections) {
                    int vid = adjacencyList[uid][dir];
                    if (vid == -1)
                        continue;

                    LinkRecord link = linkDefaults;
                    link.from = (row * tileM + col) * originalN + uid;
                    link.to = (row * tileM + col) * originalN + vid;
                    link.direction = dir;
                    link.latency = linkLatency[uid][dir];
                    addLink(link);
                }
            }
        }
    }

    std::set<std::array<int, 2>> left, right, top, bottom;
    for (int nid = 0; nid < originalN; nid++) {
        auto [x, y] = coordinates[nid];
        if (x == 0)
            top.insert({y, nid});
        if (x == originalMaxX)
            bottom.insert({y, nid});
        if (y == 0)
            left.insert({x, nid});
        if (y == originalMaxY)
            right.insert({x, nid});
    }

    if (top.size() != bottom.size() || left.size() != right.size()) {
        throw std::runtime_error("Can't tile graph");
    }

    for (int row = 0; row < tileN; row++) {
        for (int col = 0; col < tileM - 1; col++) {
            auto rightIter = right.begin();
            auto leftIter = left.begin();

            while (rightIter != right.end()) {

                auto [y1, uid] = *rightIter;
                uid = (row * tileM + col) * originalN + uid;

                auto [y2, vid] = *leftIter;
                vid = (row * tileM + (col + 1)) * originalN + vid;

                LinkRecord link = linkDefaults;
                link.from = uid, link.to = vid, link.direction = utils::East;
                addLink(link);
                link.from = vid, link.to = uid, link.direction = utils::West;
                addLink(link);

                rightIter++;
                leftIter++;
            }
        }
    }

    for (int col = 0; col < tileM; col++) {
        for (int row = 0; row < tileN - 1; row++) {
            auto bottomIter = bottom.begin();
            auto topIter = top.begin();

            while (topIter != top.end()) {

                auto [x1, uid] = *bottomIter;
                uid = (row * tileM + col) * originalN + uid;

                auto [x2, vid] = *topIter;
                vid = ((row + 1) * tileM + col) * originalN + vid;

                LinkRecord link = linkDefaults;
                link.from = uid, link.to = vid, link.direction = utils::South;
                addLink(link);
                link.from = vid, link.to = uid, link.direction = utils::North;
                addLink(link);

                topIter++;
                bottomIter++;
            }
        }
    }
}
