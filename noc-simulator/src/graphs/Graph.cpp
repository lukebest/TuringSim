#include "Graph.h"
#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include "Utils.h"

// Topology file format, version 2 (see README "Topology files"):
//   topology version=2 name=<name>
//   default node <key>=<value>        (one parameter per line)
//   default link <key>=<value>
//   node id=<id> x=<x> y=<y> [role=<role>] [ejectionLatency=<cycles>]
//        [injectionPorts=<n>] [ejectionPorts=<n>]
//   link from=<id> to=<id> direction=<east|north|west|south> [latency=<cycles>]
// The node count and grid size are derived from the nodes.
namespace {

const std::vector<std::pair<std::string, utils::Direction>> fileDirections{
    {"east", utils::East},
    {"north", utils::North},
    {"west", utils::West},
    {"south", utils::South},
};

struct Record {
    int line;
    std::string kind;
    std::map<std::string, std::string> fields;
};

void failAt(const std::string &file, int line,
                         const std::string &message) {
    throw std::runtime_error(file + ":" + std::to_string(line) + ": " +
                             message);
    return;
}

bool isInteger(const std::string &value) {
    size_t used = 0;
    try {
        std::stoi(value, &used);
    } catch (const std::exception &) {
        return false;
    }
    return used == value.size();
}

bool isRole(const std::string &value) {
    try {
        utils::nodeTypeFromString(value);
    } catch (const std::exception &) {
        return false;
    }
    return true;
}

utils::Direction toDirection(const std::string &value) {
    for (auto &[name, direction] : fileDirections)
        if (name == value)
            return direction;
    return utils::None;
}

std::string directionName(int direction) {
    for (auto &[name, d] : fileDirections)
        if (d == direction)
            return name;
    return "none";
}

// Set one key of a record; the value was checked by the first pass.
void fill(NodeRecord &node, const std::string &key, const std::string &value) {
    if (key == "id")
        node.id = std::stoi(value);
    else if (key == "x")
        node.x = std::stoi(value);
    else if (key == "y")
        node.y = std::stoi(value);
    else if (key == "role")
        node.role = utils::nodeTypeFromString(value);
    else if (key == "ejectionLatency")
        node.ejectionLatency = std::stoi(value);
    else if (key == "injectionPorts")
        node.injectionPorts = std::stoi(value);
    else if (key == "ejectionPorts")
        node.ejectionPorts = std::stoi(value);
}

void fill(LinkRecord &link, const std::string &key, const std::string &value) {
    if (key == "from")
        link.from = std::stoi(value);
    else if (key == "to")
        link.to = std::stoi(value);
    else if (key == "direction")
        link.direction = toDirection(value);
    else if (key == "latency")
        link.latency = std::stoi(value);
}

} // namespace

Graph::Graph(const std::string &filepath) {

    std::ifstream in(filepath);

    if (!in.is_open()) {
        throw std::runtime_error("Failed to open topology file: " + filepath);
    }

    auto fail = [&filepath](int line, const std::string &message) {
        failAt(filepath, line, message);
    };

    // Read every record first: the node count is only known at the end.
    std::vector<Record> records;
    std::string line;
    int lineNumber = 0;
    while (std::getline(in, line)) {
        lineNumber++;
        line = utils::trim(line);

        if (line.empty() || line[0] == '#')
            continue;

        std::istringstream iss(line);
        Record r{lineNumber, "", {}};
        iss >> r.kind;
        if (r.kind == "HeadLine" || r.kind == "NodeLine" ||
            r.kind == "EdgeLine")
            fail(lineNumber, "old topology format; convert it with "
                             "scripts/convert_topology.py");
        
        if (r.kind == "default") {
            std::string scope;
            iss >> scope;
            r.kind = "default " + scope;
        }
        std::string token;
        while (iss >> token) {
            auto eq = token.find('=');
            if (eq == std::string::npos || eq == 0)
                fail(lineNumber, "expected key=value, got: " + token);
            if (!r.fields.emplace(token.substr(0, eq), token.substr(eq + 1))
                     .second)
                fail(lineNumber, "duplicate key: " + token.substr(0, eq));
        }
        records.push_back(std::move(r));
    }

    // 1. Check that every record parses.
    if (records.empty() || records[0].kind != "topology")
        fail(records.empty() ? lineNumber : records[0].line,
             "the first record must be: topology version=2 name=<name>");

    std::set<std::string> defaultsSet;
    for (const auto &r : records) {
        if (r.kind == "topology") {
            if (&r != &records[0])
                fail(r.line, "topology must appear once, as the first record");
            for (auto &[key, value] : r.fields)
                if (key != "version" && key != "name")
                    fail(r.line, "unknown key in topology: " + key);
            auto version = r.fields.find("version");
            if (version == r.fields.end() || version->second != "2")
                fail(r.line, "unsupported topology version (expected 2)");
            auto it = r.fields.find("name");
            if (it == r.fields.end() || it->second.empty())
                fail(r.line, "topology needs name=");
            name = it->second;
            continue;
        }

        bool isNode = r.kind == "node" || r.kind == "default node";
        bool isDefault = r.kind == "default node" || r.kind == "default link";
        if (!isNode && r.kind != "link" && r.kind != "default link")
            fail(r.line, "unknown record: " + r.kind);
        if (isDefault) {
            if (r.fields.size() != 1)
                fail(r.line, r.kind + " sets exactly one key=value");
            auto &key = r.fields.begin()->first;
            if (!defaultsSet.insert(r.kind + " " + key).second)
                fail(r.line, r.kind + " " + key + " is set twice");
        }

        for (auto &[key, value] : r.fields) {
            // id/x/y and from/to place a node or link: never a default
            bool placement =
                !isDefault && (isNode ? key == "id" || key == "x" || key == "y"
                                      : key == "from" || key == "to");
            std::string expected;
            bool valid = false;
            if (placement) {
                expected = "an integer";
                valid = isInteger(value);
            } else if (isNode && key == "role") {
                expected = "a known role";
                valid = isRole(value);
            } else if (isNode && (key == "ejectionLatency" ||
                                  key == "injectionPorts" ||
                                  key == "ejectionPorts")) {
                expected = "a non-negative integer";
                valid = isInteger(value) && std::stoi(value) >= 0;
            } else if (!isNode && !isDefault && key == "direction") {
                expected = "east, north, west or south";
                valid = toDirection(value) != utils::None;
            } else if (!isNode && key == "latency") {
                expected = "a positive integer";
                valid = isInteger(value) && std::stoi(value) >= 1;
            } else {
                fail(r.line, "unknown key in " + r.kind + ": " + key);
            }
            if (!valid)
                fail(r.line, key + " must be " + expected + ": " + value);
        }

        if (!isDefault)
            for (auto key : isNode ? std::vector<std::string>{"id", "x", "y"}
                                   : std::vector<std::string>{"from", "to",
                                                              "direction"})
                if (!r.fields.count(key))
                    fail(r.line, r.kind + " needs " + key + "=");
    }

    // 2. Handle the data: default lines apply to every node and link line.
    n = 0;
    for (const auto &r : records) {
        if (r.kind == "default node")
            fill(nodeDefaults, r.fields.begin()->first,
                 r.fields.begin()->second);
        else if (r.kind == "default link")
            fill(linkDefaults, r.fields.begin()->first,
                 r.fields.begin()->second);
        else if (r.kind == "node")
            n++;
    }
    if (n == 0)
        fail(lineNumber, "topology has no nodes");

    maxX = maxY = 0;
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

    for (const auto &r : records) {
        try {
            if (r.kind == "node") {
                NodeRecord node = nodeDefaults;
                for (auto &[key, value] : r.fields)
                    fill(node, key, value);
                addNode(node);
            } else if (r.kind == "link") {
                LinkRecord link = linkDefaults;
                for (auto &[key, value] : r.fields)
                    fill(link, key, value);
                addLink(link);
            }
        } catch (const std::runtime_error &e) {
            fail(r.line, e.what());
        }
    }
}

int Graph::addNode(const NodeRecord &node) {
    if (node.id < 0 || node.id >= n)
        throw std::runtime_error("node ids must be 0.." +
                                 std::to_string(n - 1) + ", got " +
                                 std::to_string(node.id));
    if (coordinates[node.id].first != -1)
        throw std::runtime_error("duplicate node id " +
                                 std::to_string(node.id));
    if (node.x < 0 || node.y < 0)
        throw std::runtime_error("coordinates must be non-negative");
    if (!node.role)
        throw std::runtime_error(
            "node has no role and there is no default node role");

    maxX = std::max(maxX, node.x);
    maxY = std::max(maxY, node.y);
    coordinates[node.id] = {node.x, node.y};
    nodeType[node.id] = *node.role;
    ejectionLatency[node.id] = node.ejectionLatency;
    injectionPorts[node.id] = node.injectionPorts;
    ejectionPorts[node.id] = node.ejectionPorts;

    if (*node.role == utils::NodeType::Core ||
        *node.role == utils::NodeType::MeshCore) {
        cores.push_back(node.id);
    }
    if (*node.role == utils::NodeType::MemoryController ||
        *node.role == utils::NodeType::MeshMC) {
        memoryControllers.push_back(node.id);
    }

    return node.id;
}

void Graph::addLink(const LinkRecord &link) {
    if (link.from < 0 || link.from >= n || link.to < 0 || link.to >= n)
        throw std::runtime_error("link to a node that does not exist");
    if (adjacencyList[link.from][link.direction] != -1)
        throw std::runtime_error("node " + std::to_string(link.from) +
                                 " already has a " +
                                 directionName(link.direction) + " link");

    adjacencyList[link.from][link.direction] = link.to;
    linkLatency[link.from][link.direction] = link.latency;
    areConnected[link.from][link.to] = 1;
}

void Graph::writeToFile(const std::string &resultsDirectory) {
    auto out = utils::getFileStream(
        (std::filesystem::path(resultsDirectory) / getName()).string());

    // The most common role becomes the default (ties: alphabetical order).
    std::map<std::string, int> roleCount;
    for (int nid = 0; nid < n; nid++)
        roleCount[utils::stringFromNodeType(nodeType[nid])]++;
    std::string defaultRole;
    int defaultCount = 0;
    for (auto &[role, count] : roleCount)
        if (count > defaultCount) {
            defaultRole = role;
            defaultCount = count;
        }

    // Latency and port defaults are the declared ones; built-in ones are not
    // written.
    out << "topology version=2 name=" << getName() << '\n';
    out << "default node role=" << defaultRole << '\n';
    if (nodeDefaults.ejectionLatency != NodeRecord{}.ejectionLatency)
        out << "default node ejectionLatency=" << nodeDefaults.ejectionLatency
            << '\n';
    if (nodeDefaults.injectionPorts != NodeRecord{}.injectionPorts)
        out << "default node injectionPorts=" << nodeDefaults.injectionPorts
            << '\n';
    if (nodeDefaults.ejectionPorts != NodeRecord{}.ejectionPorts)
        out << "default node ejectionPorts=" << nodeDefaults.ejectionPorts
            << '\n';
    if (linkDefaults.latency != LinkRecord{}.latency)
        out << "default link latency=" << linkDefaults.latency << '\n';
    for (int nid = 0; nid < n; nid++) {
        auto [x, y] = coordinates[nid];
        out << "node id=" << nid << " x=" << x << " y=" << y;
        auto role = utils::stringFromNodeType(nodeType[nid]);
        if (role != defaultRole)
            out << " role=" << role;
        if (ejectionLatency[nid] != nodeDefaults.ejectionLatency)
            out << " ejectionLatency=" << ejectionLatency[nid];
        if (injectionPorts[nid] != nodeDefaults.injectionPorts)
            out << " injectionPorts=" << injectionPorts[nid];
        if (ejectionPorts[nid] != nodeDefaults.ejectionPorts)
            out << " ejectionPorts=" << ejectionPorts[nid];
        out << '\n';
    }
    for (int uid = 0; uid < n; uid++) {
        for (auto [direction, dir] : fileDirections) {
            int vid = adjacencyList[uid][dir];
            if (vid == -1)
                continue;
            out << "link from=" << uid << " to=" << vid
                << " direction=" << direction;
            if (linkLatency[uid][dir] != linkDefaults.latency)
                out << " latency=" << linkLatency[uid][dir];
            out << '\n';
        }
    }

    out.close();
    std::cerr << "Wrote file "
              << std::filesystem::path(resultsDirectory) / getName()
              << std::endl;
}
