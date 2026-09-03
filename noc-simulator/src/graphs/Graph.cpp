#include "Graph.h"
#include "Utils.h"

Graph::Graph(const std::string &filepath) : name(filepath) {

    name = filepath;
    while (true) {
        auto x = name.find('/');
        if (x == name.npos)
            break;
        name = name.substr(x + 1);
    }

    std::ifstream in(filepath);

    if (!in.is_open()) {
        throw std::runtime_error("Failed to open topology file: " + filepath);
    }

    std::string line;
    while (std::getline(in, line)) {
        line = utils::trim(line);

        if (line.empty())
            continue;

        if (line[0] == '#') {
            continue;
        }

        std::istringstream iss(line);
        std::string lineId;
        iss >> lineId;

        if (lineId == "HeadLine") {

            iss >> n >> maxX >> maxY;

            coordinates.resize(n);
            nodeType.resize(n);
            adjacencyList.resize(n, {-1, -1, -1, -1});
            areConnected.resize(n);
            for (auto &row : areConnected) {
                row.resize(n);
            }

        } else if (lineId == "NodeLine") {

            int id, x, y;
            std::string typeS;

            iss >> id >> x >> y >> typeS;

            utils::NodeType type = utils::nodeTypeFromString(typeS);
            addNode(id, x, y, type);

        } else if (lineId == "EdgeLine") {

            int srcId, dstId;
            std::string directionS;

            iss >> srcId >> directionS >> dstId;

            utils::Direction direction = utils::directionFromString(directionS);
            addDirectedLink(srcId, direction, dstId);
        }
    }
}

int Graph::addNode(int id, int x, int y, utils::NodeType type) {
    ASSERT(0 <= x && x <= maxX,
           "Node x-coordinate out of bounds: " + std::to_string(x));
    ASSERT(0 <= y && y <= maxY,
           "Node y-coordinate out of bounds: " + std::to_string(y));
    ASSERT(0 <= id && id < n, "Node ID out of bounds: " + std::to_string(id));

    coordinates[id] = {x, y};
    nodeType[id] = type;

    if (type == utils::NodeType::Core || type == utils::NodeType::MeshCore) {
        cores.push_back(id);
    }
    if (type == utils::NodeType::MemoryController ||
        type == utils::NodeType::MeshMC) {
        memoryControllers.push_back(id);
    }

    return id;
}

void Graph::writeToFile(const std::string &resultsDirectory) {
    auto out = utils::getFileStream(std::filesystem::path(resultsDirectory) /
                                    getName());

    out << "HeadLine " << n << ' ' << maxX << ' ' << maxY << '\n';
    for (int nid = 0; nid < n; nid++) {
        auto [x, y] = coordinates[nid];
        out << "NodeLine " << nid << ' ' << x << ' ' << y << ' '
            << utils::stringFromNodeType(nodeType[nid]) << '\n';
    }
    for (int uid = 0; uid < n; uid++) {
        for (auto dir : utils::allDirections) {
            int vid = adjacencyList[uid][dir];
            if (vid == -1)
                continue;
            out << "EdgeLine " << uid << ' ' << utils::stringFromDirection(dir)
                << ' ' << vid << '\n';
        }
    }

    out.close();
    std::cerr << "Wrote file "
              << std::filesystem::path(resultsDirectory) / getName()
              << std::endl;
}
