#include "Utils.h"
#include <sstream>

#include <stdexcept>
#include <string>

namespace utils {

namespace fs = std::filesystem;

std::string joinOutputPath(const std::string &outputDir,
                           const std::string &fileName) {
    if (outputDir.empty() || outputDir == ".") {
        return fileName;
    }
    return (fs::path(outputDir) / fileName).string();
}

std::string trim(const std::string &s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b])))
        ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])))
        --e;
    return s.substr(b, e - b);
}

std::string insertBeforeExtension(const std::string &filepath,
                                  const std::string &suffix) {
    size_t dotPos = filepath.rfind('.');
    if (dotPos != std::string::npos)
        return filepath.substr(0, dotPos) + suffix;
    return filepath + suffix;
}

std::string buildScenarioFilename(const std::string &prefix,
                                  const std::string &algoShortName,
                                  const std::string &trafficName,
                                  const std::string &topoLabel, int repeat,
                                  const std::string &extension) {
    std::stringstream params;
    params << '_' << algoShortName << '_' << trafficName << '_' << topoLabel
           << "_repeat" << repeat;
    return prefix + params.str() + extension;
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

Direction nextDirection(Direction dir) {
    return static_cast<Direction>((dir + 1) % 4);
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
