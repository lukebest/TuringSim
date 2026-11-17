#include "Utils.h"
#include <sstream>

#include <stdexcept>
#include <string>

namespace utils {

std::string trim(const std::string &s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b])))
        ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])))
        --e;
    return s.substr(b, e - b);
}

std::ofstream getFileStream(const std::string &file) {
    std::ofstream out(file);
    if (!out.is_open()) {
        throw std::runtime_error("Error: Could not open file " + file +
                                 " for writing.");
    }
    return out;
}

Direction opposite(Direction dir) {
    return static_cast<Direction>((dir + 2) % 4);
}

Direction directionFromString(const std::string &s) {
    for (auto &[t, type] : stringDirectionPairs) {
        if (s == t) {
            return type;
        }
    }
    throw std::runtime_error("Unknown node type string: " + s);
}

std::string stringFromDirection(const Direction &type) {
    for (auto &[s, t] : stringDirectionPairs) {
        if (type == t) {
            return s;
        }
    }
    throw std::runtime_error("Unknown Direction: " + std::to_string(type));
}

NodeType nodeTypeFromString(const std::string &s) {
    for (auto &[t, type] : stringTypePairs) {
        if (s == t) {
            return type;
        }
    }
    throw std::runtime_error("Unknown node type string: " + s);
}

std::string stringFromNodeType(const NodeType &type) {
    for (auto &[s, t] : stringTypePairs) {
        if (type == t) {
            return s;
        }
    }
    throw std::runtime_error("Unknown NodeType: " + std::to_string(type));
}

} // namespace utils
