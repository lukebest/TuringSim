#include "memsim/api/MemParams.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace memsim {

MemParams MemParams::load(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open mem params file: " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    MemParams p = parse(ss.str(), path);
    p.originDir_ = std::filesystem::path(path).parent_path().string();
    return p;
}

MemParams MemParams::parse(const std::string &text, const std::string &who) {
    MemParams p;
    std::istringstream lines(text);
    std::string line;
    int lineNo = 0;
    while (std::getline(lines, line)) {
        lineNo++;
        auto hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        std::istringstream in(line);
        std::string tok;
        while (in >> tok) {
            auto eq = tok.find('=');
            if (eq == std::string::npos || eq == 0 || eq + 1 == tok.size())
                throw std::runtime_error(who + ":" + std::to_string(lineNo) + ": expected key=value, got '" + tok + "'");
            p.set(tok.substr(0, eq), tok.substr(eq + 1));
        }
    }
    return p;
}

double MemParams::num(const std::string &key, double def) const {
    auto it = kv_.find(key);
    if (it == kv_.end()) return def;
    std::size_t used = 0;
    double v = 0;
    try {
        v = std::stod(it->second, &used);
    } catch (const std::exception &) {
        used = 0;
    }
    if (used != it->second.size()) throw std::runtime_error("mem param '" + key + "' is not a number: " + it->second);
    return v;
}

bool MemParams::flag(const std::string &key, bool def) const {
    auto it = kv_.find(key);
    if (it == kv_.end()) return def;
    if (it->second == "1" || it->second == "true") return true;
    if (it->second == "0" || it->second == "false") return false;
    throw std::runtime_error("mem param '" + key + "' must be 0, 1, true or false: " + it->second);
}

std::string MemParams::str(const std::string &key, const std::string &def) const {
    auto it = kv_.find(key);
    return it == kv_.end() ? def : it->second;
}

} // namespace memsim
