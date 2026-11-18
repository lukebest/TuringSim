#include "coresim/api/CoreParams.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace coresim {

std::uint64_t parseUint(const std::string &text, const std::string &what) {
    std::size_t used = 0;
    std::uint64_t v = 0;
    try {
        if (!text.empty() && text[0] == '-') throw std::invalid_argument("negative");
        v = std::stoull(text, &used, 0);
    } catch (const std::exception &) {
        throw std::runtime_error(what + ": '" + text + "' is not an unsigned integer");
    }
    if (used != text.size()) throw std::runtime_error(what + ": '" + text + "' is not an unsigned integer");
    return v;
}

CoreParams CoreParams::load(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open core params file: " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    return parse(ss.str(), path);
}

CoreParams CoreParams::parse(const std::string &text, const std::string &who) {
    CoreParams p;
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

double CoreParams::num(const std::string &key, double def) const {
    auto it = kv_.find(key);
    if (it == kv_.end()) return def;
    std::size_t used = 0;
    double v = 0;
    try {
        v = std::stod(it->second, &used);
    } catch (const std::exception &) {
        used = 0;
    }
    if (used != it->second.size()) throw std::runtime_error("core param '" + key + "' is not a number: " + it->second);
    return v;
}

std::string CoreParams::str(const std::string &key, const std::string &def) const {
    auto it = kv_.find(key);
    return it == kv_.end() ? def : it->second;
}

std::vector<double> CoreParams::list(const std::string &key, const std::vector<double> &def) const {
    auto it = kv_.find(key);
    if (it == kv_.end()) return def;
    std::vector<double> out;
    std::istringstream in(it->second);
    std::string item;
    while (std::getline(in, item, ',')) {
        std::size_t used = 0;
        try {
            out.push_back(std::stod(item, &used));
        } catch (const std::exception &) {
            used = 0;
        }
        if (item.empty() || used != item.size())
            throw std::runtime_error("core param '" + key + "' is not a number list: " + it->second);
    }
    return out;
}

} // namespace coresim
