#include "Graph.h"
#include <algorithm>
#include <map>
#include <sstream>
#include "Utils.h"

// Topology file format, version 2 (see README "Topology files"):
//   topology version=2 name=<name>
//   default node <key>=<value>        (one parameter per line)
//   default link <key>=<value>
//   node id=<id> x=<x> y=<y> [role=<role>] [ejectionLatency=<cycles>]
//   link from=<id> to=<id> direction=<east|north|west|south>
// The node count and grid size are derived from the nodes.
namespace {

const std::vector<std::pair<std::string, utils::Direction>> fileDirections{
    {"east", utils::East},
    {"north", utils::North},
    {"west", utils::West},
    {"south", utils::South},
};

// Parameters that may be set on a node or link line, or by a default line.
const std::vector<std::string> nodeParameters{"role", "ejectionLatency"};
const std::vector<std::string> linkParameters{};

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

bool contains(const std::vector<std::string> &keys, const std::string &key) {
    for (auto &k : keys)
        if (k == key)
            return true;
    return false;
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
    auto toInt = [&filepath](const Record &r, const std::string &key) {
        auto it = r.fields.find(key);
        if (it == r.fields.end())
            failAt(filepath, r.line, r.kind + " needs " + key + "=");
        size_t used = 0;
        int value = 0;
        try {
            value = std::stoi(it->second, &used);
        } catch (const std::exception &) {
            used = 0;
        }
        if (used == 0 || used != it->second.size())
            failAt(filepath, r.line, key + " must be an integer: " + it->second);
        return value;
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

    if (records.empty() || records[0].kind != "topology")
        fail(records.empty() ? lineNumber : records[0].line,
             "the first record must be: topology version=2 name=<name>");

    std::map<std::string, std::string> nodeDefaults, linkDefaults;
    std::vector<const Record *> nodeRecords, linkRecords;
    for (const auto &r : records) {
        auto checkKeys = [&](const std::vector<std::string> &allowed,
                             const std::vector<std::string> &parameters) {
            for (auto &[key, value] : r.fields)
                if (!contains(allowed, key) && !contains(parameters, key))
                    fail(r.line, "unknown key in " + r.kind + ": " + key);
        };
        
        if (r.kind == "topology") {
            if (&r != &records[0])
                fail(r.line, "topology must appear once, as the first record");
            checkKeys({"version", "name"}, {});
            auto version = r.fields.find("version");
            if (version == r.fields.end() || version->second != "2")
                fail(r.line, "unsupported topology version (expected 2)");
            auto it = r.fields.find("name");
            if (it == r.fields.end() || it->second.empty())
                fail(r.line, "topology needs name=");
            name = it->second;
        } else if (r.kind == "default node" || r.kind == "default link") {
            bool isNode = r.kind == "default node";
            if (r.fields.size() != 1)
                fail(r.line, r.kind + " sets exactly one key=value");
            auto &[key, value] = *r.fields.begin();
            checkKeys({}, isNode ? nodeParameters : linkParameters);
            auto &defaults = isNode ? nodeDefaults : linkDefaults;
            if (!defaults.emplace(key, value).second)
                fail(r.line, r.kind + " " + key + " is set twice");
        } else if (r.kind == "node") {
            checkKeys({"id", "x", "y"}, nodeParameters);
            nodeRecords.push_back(&r);
        } else if (r.kind == "link") {
            checkKeys({"from", "to", "direction"}, linkParameters);
            linkRecords.push_back(&r);
        } else {
            fail(r.line, "unknown record: " + r.kind);
        }
    }

    if (nodeRecords.empty())
        fail(lineNumber, "topology has no nodes");

    n = (int)nodeRecords.size();
    maxX = maxY = 0;
    std::vector<int> seen(n, 0);
    for (auto *r : nodeRecords) {
        int id = toInt(*r, "id"), x = toInt(*r, "x"), y = toInt(*r, "y");
        if (id < 0 || id >= n)
            fail(r->line, "node ids must be 0.." + std::to_string(n - 1) +
                              ", got " + std::to_string(id));
        if (seen[id]++)
            fail(r->line, "duplicate node id " + std::to_string(id));
        if (x < 0 || y < 0)
            fail(r->line, "coordinates must be non-negative");
        maxX = std::max(maxX, x);
        maxY = std::max(maxY, y);
    }

    coordinates.resize(n);
    nodeType.resize(n);
    ejectionLatency.resize(n);
    adjacencyList.resize(n, {-1, -1, -1, -1});
    areConnected.resize(n);
    for (auto &row : areConnected) {
        row.resize(n);
    }

    for (auto *r : nodeRecords) {
        auto it = r->fields.find("role");
        if (it == r->fields.end()) {
            it = nodeDefaults.find("role");
            if (it == nodeDefaults.end())
                fail(r->line, "node has no role and there is no default "
                              "node role");
        }
        utils::NodeType type = utils::NodeType::Dummy;
        try {
            type = utils::nodeTypeFromString(it->second);
        } catch (const std::exception &) {
            fail(r->line, "unknown role: " + it->second);
        }
        addNode(toInt(*r, "id"), toInt(*r, "x"), toInt(*r, "y"), type);

        std::string latency = "1";
        if (auto own = r->fields.find("ejectionLatency"); own != r->fields.end())
            latency = own->second;
        else if (auto def = nodeDefaults.find("ejectionLatency");
                 def != nodeDefaults.end())
            latency = def->second;
        size_t used = 0;
        int cycles = -1;
        try {
            cycles = std::stoi(latency, &used);
        } catch (const std::exception &) {
            used = 0;
        }
        if (used == 0 || used != latency.size() || cycles < 0)
            fail(r->line,
                 "ejectionLatency must be a non-negative integer: " + latency);
        ejectionLatency[toInt(*r, "id")] = cycles;
    }

    for (auto *r : linkRecords) {
        int from = toInt(*r, "from"), to = toInt(*r, "to");
        if (from < 0 || from >= n || to < 0 || to >= n)
            fail(r->line, "link to a node that does not exist");
        auto it = r->fields.find("direction");
        if (it == r->fields.end())
            fail(r->line, "link needs direction=");
        int direction = -1;
        for (auto &[s, d] : fileDirections)
            if (it->second == s)
                direction = d;
        if (direction == -1)
            fail(r->line, "direction must be east, north, west or south: " +
                              it->second);
        if (adjacencyList[from][direction] != -1)
            fail(r->line, "node " + std::to_string(from) + " already has a " +
                              it->second + " link");
        addDirectedLink(from, static_cast<utils::Direction>(direction), to);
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

    // The most common ejection latency becomes the default (ties: the smaller
    // one); 1 is the built-in default and is not written.
    std::map<int, int> latencyCount;
    for (int nid = 0; nid < n; nid++)
        latencyCount[ejectionLatency[nid]]++;
    int defaultLatency = 1;
    int latencyDefaultCount = 0;
    for (auto &[latency, count] : latencyCount)
        if (count > latencyDefaultCount) {
            defaultLatency = latency;
            latencyDefaultCount = count;
        }

    out << "topology version=2 name=" << getName() << '\n';
    out << "default node role=" << defaultRole << '\n';
    if (defaultLatency != 1)
        out << "default node ejectionLatency=" << defaultLatency << '\n';
    for (int nid = 0; nid < n; nid++) {
        auto [x, y] = coordinates[nid];
        out << "node id=" << nid << " x=" << x << " y=" << y;
        auto role = utils::stringFromNodeType(nodeType[nid]);
        if (role != defaultRole)
            out << " role=" << role;
        if (ejectionLatency[nid] != defaultLatency)
            out << " ejectionLatency=" << ejectionLatency[nid];
        out << '\n';
    }
    for (int uid = 0; uid < n; uid++) {
        for (auto [direction, dir] : fileDirections) {
            int vid = adjacencyList[uid][dir];
            if (vid == -1)
                continue;
            out << "link from=" << uid << " to=" << vid
                << " direction=" << direction << '\n';
        }
    }

    out.close();
    std::cerr << "Wrote file "
              << std::filesystem::path(resultsDirectory) / getName()
              << std::endl;
}
