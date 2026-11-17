#include "fabric/Fabric.h"
#include "Utils.h"
#include <cmath>
#include <iomanip>
#include <sstream>

namespace fabric {

std::string GlobalPortId::str() const {
    std::ostringstream os;
    os << "die" << die << ".0x" << std::hex << port;
    return os.str();
}

Role roleFromString(const std::string &s) {
    if (s == "requester") return Role::Requester;
    if (s == "memory") return Role::Memory;
    if (s == "forwarder") return Role::Forwarder;
    if (s == "other") return Role::Other;
    throw std::runtime_error("unknown port role: " + s);
}

const char *roleName(Role r) {
    switch (r) {
    case Role::Requester: return "requester";
    case Role::Memory: return "memory";
    case Role::Forwarder: return "forwarder";
    default: return "other";
    }
}

void Fabric::buildIndex() {
    if (!byId_.empty())
        return;
    for (NocPort *p : ports()) {
        ASSERT(!byId_.count(p->info().id), "duplicate port id " << p->info().id.str());
        byId_[p->info().id] = p;
        byName_[p->info().name] = p;
    }
}

NocPort *Fabric::port(const GlobalPortId &id) {
    buildIndex();
    auto it = byId_.find(id);
    return it == byId_.end() ? nullptr : it->second;
}

NocPort *Fabric::port(const std::string &name) {
    buildIndex();
    auto it = byName_.find(name);
    return it == byName_.end() ? nullptr : it->second;
}

std::vector<NocPort *> Fabric::portsWithRole(Role r) {
    std::vector<NocPort *> out;
    for (NocPort *p : ports())
        if (p->info().role == r)
            out.push_back(p);
    return out;
}

// ---------------------------------------------------------------- Stats

static std::string fmt(double v) {
    if (std::isfinite(v) && v == std::floor(v) && std::fabs(v) < 1e15) {
        std::ostringstream os;
        os << static_cast<long long>(v);
        return os.str();
    }
    std::ostringstream os;
    os << std::setprecision(10) << v;
    return os.str();
}

void Stats::put(const std::string &key, const std::string &text, double v) {
    auto it = index_.find(key);
    if (it == index_.end()) {
        index_[key] = rows_.size();
        rows_.push_back({key, text});
    } else {
        rows_[it->second].second = text;
    }
    values_[key] = v;
}

void Stats::set(const std::string &key, double v) { put(key, fmt(v), v); }

void Stats::add(const std::string &key, double v) {
    double cur = has(key) ? values_.at(key) : 0.0;
    set(key, cur + v);
}

void Stats::accum(const std::string &prefix, const Accum &a) {
    set(prefix + "Count", static_cast<double>(a.n));
    set("average" + prefix, a.avg());
    set("min" + prefix, a.n ? a.min : 0.0);
    set("max" + prefix, a.n ? a.max : 0.0);
}

void Stats::histogram(const std::string &key, const std::map<std::int64_t, std::int64_t> &h) {
    std::ostringstream os;
    bool first = true;
    for (auto &kv : h) {
        if (!first) os << ' ';
        os << kv.first << ':' << kv.second;
        first = false;
    }
    put(key, os.str(), 0);
}

double Stats::get(const std::string &key) const {
    auto it = values_.find(key);
    return it == values_.end() ? 0.0 : it->second;
}

void Stats::write(std::ostream &out) const {
    for (const auto &r : rows_)
        out << r.first << ' ' << r.second << '\n';
}

} // namespace fabric
