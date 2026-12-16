#include "graphs/ring/MultiDieTopology.h"
#include "Utils.h"
#include <filesystem>
#include <fstream>
#include <queue>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace ring {

namespace {

std::vector<std::uint32_t> parsePorts(const std::string &s, const std::string &ctx) {
    std::vector<std::uint32_t> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        try {
            out.push_back(static_cast<std::uint32_t>(std::stoul(item, nullptr, 0)));
        } catch (const std::exception &) {
            throw std::runtime_error(ctx + ": bad port '" + item + "'");
        }
    }
    if (out.empty()) throw std::runtime_error(ctx + ": empty port list");
    return out;
}

bool parseBoolToken(const std::string &s, const std::string &ctx) {
    if (s == "true" || s == "1") return true;
    if (s == "false" || s == "0") return false;
    throw std::runtime_error(ctx + ": expected true/false/1/0, got '" + s + "'");
}

} // namespace

DetourConfig DetourConfig::load(const std::string &path) {
    DetourConfig c;
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open detour config " + path);
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        lineNo++;
        auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        std::istringstream ss(line);
        std::string key;
        if (!(ss >> key)) continue;
        const std::string ctx = path + ":" + std::to_string(lineNo);
        if (key == "d2d_sllc_pg_detour_en") {
            for (int ch = 0; ch < kChannelCount; ch++) {
                std::string tok;
                if (!(ss >> tok)) throw std::runtime_error(ctx + ": d2d_sllc_pg_detour_en needs 4 values");
                c.enabled[ch] = parseBoolToken(tok, ctx);
            }
        } else if (key == "d2d_sllc_pg_detour_ha2ha_pct" || key == "d2d_sllc_pg_detour_ha2top_pct" ||
                   key == "d2d_sllc_pg_detour_3dio_pct") {
            auto &arr = (key == "d2d_sllc_pg_detour_ha2ha_pct")    ? c.ha2haPct
                        : (key == "d2d_sllc_pg_detour_ha2top_pct") ? c.ha2topPct
                                                                   : c.io3dPct;
            for (int ch = 0; ch < kChannelCount; ch++) {
                int v = -1;
                if (!(ss >> v) || v < 0 || v > 100)
                    throw std::runtime_error(ctx + ": " + key + " expects 4 integers in [0,100]");
                arr[ch] = v;
            }
        } else if (key == "d2d_sllc_pg_vring_boost") {
            std::string tok;
            if (!(ss >> tok)) throw std::runtime_error(ctx + ": d2d_sllc_pg_vring_boost <0|1>");
            c.pgVringBoost = parseBoolToken(tok, ctx);
        } else if (key == "vring_detour_3dio_map") {
            std::string a, b;
            if (!(ss >> a >> b)) throw std::runtime_error(ctx + ": vring_detour_3dio_map <src> <dst>");
            auto src = static_cast<std::uint32_t>(std::stoul(a, nullptr, 0));
            auto dst = static_cast<std::uint32_t>(std::stoul(b, nullptr, 0));
            c.vringDetour3dioMap[src] = dst;
        } else {
            throw std::runtime_error(ctx + ": unknown detour key '" + key + "'");
        }
    }
    return c;
}

std::shared_ptr<MultiDieTopology> MultiDieTopology::load(const std::string &path) {
    auto t = std::make_shared<MultiDieTopology>();
    t->origin = path;
    const fs::path dir = fs::path(path).parent_path();
    t->name = fs::absolute(dir).filename().string();
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open system file " + path);
    std::map<std::string, std::shared_ptr<const MultiRing>> cache;
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        lineNo++;
        auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        std::istringstream ss(line);
        std::string key;
        if (!(ss >> key)) continue;
        const std::string ctx = path + ":" + std::to_string(lineNo);
        if (key == "die") {
            DieDef d;
            std::string mr, policy, flag;
            if (!(ss >> d.id >> d.name >> mr >> d.nocGHz >> d.flitBytes >> policy))
                throw std::runtime_error(ctx + ": die <id> <name> <manyring> <GHz> <flitBytes> <dv200|any> [top]");
            while (ss >> flag) {
                if (flag == "top") d.topDie = true;
                else throw std::runtime_error(ctx + ": unknown die flag '" + flag + "'");
            }
            if (policy != "dv200" && policy != "any")
                throw std::runtime_error(ctx + ": two-hop policy must be dv200 or any");
            d.manyring = (dir / mr).string();
            const std::string cacheKey = d.manyring + "|" + policy;
            if (!cache.count(cacheKey))
                cache[cacheKey] = MultiRing::load(d.manyring,
                                                  policy == "dv200" ? TwoHopPolicy::DV200 : TwoHopPolicy::Any);
            d.mr = cache[cacheKey];
            for (auto &o : t->dies)
                if (o.id == d.id) throw std::runtime_error(ctx + ": duplicate die id");
            t->dies.push_back(d);
        } else if (key == "link") {
            LinkDef l;
            std::string pa, pb;
            if (!(ss >> l.name >> l.die[0] >> pa >> l.die[1] >> pb))
                throw std::runtime_error(ctx + ": link <name> <dieA> <ports> <dieB> <ports> [io=<port>] [type=3dio|sllc]");
            l.ports[0] = parsePorts(pa, ctx);
            l.ports[1] = parsePorts(pb, ctx);
            bool hasType = false;
            std::string opt;
            while (ss >> opt) {
                if (opt.rfind("io=", 0) == 0 && !l.ioPort) {
                    const auto p = parsePorts(opt.substr(3), ctx);
                    if (p.size() != 1) throw std::runtime_error(ctx + ": io= takes one port");
                    l.ioPort = p[0];
                } else if (opt.rfind("type=", 0) == 0 && !hasType) {
                    const std::string tp = opt.substr(5);
                    if (tp == "3dio") l.kind = LinkKind::Dio3d;
                    else if (tp == "sllc") l.kind = LinkKind::Sllc;
                    else throw std::runtime_error(ctx + ": link type must be 3dio or sllc");
                    hasType = true;
                } else {
                    throw std::runtime_error(ctx + ": unexpected link option '" + opt + "'");
                }
            }
            t->links.push_back(l);
        } else if (key == "3dio") {
            std::string cfg;
            if (!(ss >> cfg)) throw std::runtime_error(ctx + ": 3dio <3Dio.cfg>");
            t->dio3dPath = (dir / cfg).string();
            t->dio3d = dio3d::Dio3dConfig::load(t->dio3dPath);
        } else if (key == "sllc") {
            std::string cfg;
            if (!(ss >> cfg)) throw std::runtime_error(ctx + ": sllc <sllc_d2d.cfg>");
            t->sllcPath = (dir / cfg).string();
            t->sllc = sllc::SllcConfig::load(t->sllcPath);
        } else if (key == "detour") {
            std::string cfg;
            if (!(ss >> cfg)) throw std::runtime_error(ctx + ": detour <detour.cfg>");
            t->detourPath = (dir / cfg).string();
            t->detour = DetourConfig::load(t->detourPath);
        } else if (key == "linkparam") {
            throw std::runtime_error(ctx + ": 'linkparam' was replaced by '3dio <3Dio.cfg>' (flit-level 3DIO model)");
        } else if (key == "role") {
            std::string kind, role;
            if (!(ss >> kind >> role)) throw std::runtime_error(ctx + ": role <device kind> <role>");
            t->roles[kind] = fabric::roleFromString(role);
        } else if (key == "devport") {
            std::string kind;
            DevicePortDef p;
            int compCost = 1;
            if (!(ss >> kind >> p.ghz >> p.txDatFlitsPerCycle >> p.rxDatFlitsPerCycle) || p.ghz <= 0 ||
                p.txDatFlitsPerCycle < 1 || p.rxDatFlitsPerCycle < 1 ||
                ((ss >> compCost) && compCost < 1))
                throw std::runtime_error(ctx + ": devport <kind> <GHz > 0> <write DAT flits/cycle >= 1> "
                                                 "<read DAT flits/cycle >= 1> [CompData flit cost >= 1]");
            p.compDataFlitCost = compCost;
            if (!t->devicePorts.emplace(kind, p).second)
                throw std::runtime_error(ctx + ": duplicate devport for " + kind);
        } else if (key == "mechanisms") {
            std::getline(ss, t->mechanisms);
            t->mechanisms = utils::trim(t->mechanisms);
        } else if (key == "bottom_ncbwr_flit_bytes") {
            int fb = -1;
            if (!(ss >> fb) || fb < 0)
                throw std::runtime_error(ctx + ": bottom_ncbwr_flit_bytes <non-negative integer>");
            t->bottomNcbwrFlitBytes = fb;
        } else {
            throw std::runtime_error(ctx + ": unknown key '" + key + "'");
        }
    }
    if (t->dies.empty()) throw std::runtime_error(path + ": no dies");

    // Validate links against die topologies and link configurations.
    for (auto &l : t->links) {
        if (l.die[0] == l.die[1])
            throw std::runtime_error(path + ": link " + l.name + " cannot connect a die to itself");
        const auto &linkSubs = l.kind == LinkKind::Sllc ? t->sllc.subChannels : t->dio3d.subChannels;
        const char *linkKindName = l.kind == LinkKind::Sllc ? "SLLC sub_channel_cnt" : "3DIO p_sub_channel_cnt";
        for (int s = 0; s < 2; s++) {
            const DieDef &d = t->die(l.die[s]);
            for (auto p : l.ports[s])
                if (!d.mr->device(p))
                    throw std::runtime_error(path + ": link " + l.name + " uses unknown port on die " +
                                             std::to_string(d.id));
            for (int ch = 0; ch < kChannelCount; ch++)
                if (d.mr->subCnt[ch] != linkSubs[ch])
                    throw std::runtime_error(path + ": link " + l.name + ": die " + std::to_string(d.id) + " has " +
                                             std::to_string(d.mr->subCnt[ch]) + " " +
                                             fabric::channelName(static_cast<Channel>(ch)) + " sub-channels, " +
                                             linkKindName + " has " + std::to_string(linkSubs[ch]));
        }
        const bool top0 = t->die(l.die[0]).topDie, top1 = t->die(l.die[1]).topDie;
        if (l.kind == LinkKind::Sllc) {
            if (top0 || top1)
                throw std::runtime_error(path + ": SLLC link " + l.name + " must join two non-top dies");
            if (l.ioPort)
                throw std::runtime_error(path + ": SLLC link " + l.name + " cannot have io=");
            for (int s = 0; s < 2; s++) {
                if (l.ports[s].size() != 1)
                    throw std::runtime_error(path + ": SLLC link " + l.name +
                                             " must have exactly one port per side");
                const DieDef &d = t->die(l.die[s]);
                if (d.mr->kindOf(l.ports[s][0]) != DeviceKind::D2D)
                    throw std::runtime_error(path + ": SLLC link " + l.name + " port on die " +
                                             std::to_string(d.id) + " must be a D2D_SLLC device");
            }
            l.topSide = -1;
            continue;
        }
        if (top0 == top1)
            throw std::runtime_error(path + ": link " + l.name + " must join a top die and a non-top die");
        l.topSide = top0 ? 0 : 1;
        if (l.ports[l.topSide ^ 1].empty())
            throw std::runtime_error(path + ": link " + l.name + " has no bottom port");
        if (l.ioPort) {
            const int topDie = l.die[l.topSide];
            if (t->die(topDie).mr->device(*l.ioPort))
                throw std::runtime_error(path + ": link " + l.name + ": io port is a ring device of die " +
                                         std::to_string(topDie));
            for (auto &o : t->links)
                if (&o != &l && o.topSide >= 0 && o.ioPort == l.ioPort && o.die[o.topSide] == topDie)
                    throw std::runtime_error(path + ": link " + l.name + ": io port also used by link " + o.name);
        }
    }

    // All-pairs next hop via BFS.
    const int n = static_cast<int>(t->dies.size());
    t->next_.assign(n, std::vector<int>(n, -1));
    for (int s = 0; s < n; s++) {
        std::vector<int> prev(n, -1);
        std::vector<bool> seen(n, false);
        std::queue<int> q;
        q.push(s);
        seen[s] = true;
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (auto &l : t->links) {
                int a = t->dieIndex(l.die[0]), b = t->dieIndex(l.die[1]);
                int v = a == u ? b : (b == u ? a : -1);
                if (v < 0 || seen[v]) continue;
                seen[v] = true;
                prev[v] = u;
                q.push(v);
            }
        }
        for (int dst = 0; dst < n; dst++) {
            if (dst == s || !seen[dst]) continue;
            int v = dst;
            while (prev[v] != s) v = prev[v];
            t->next_[s][dst] = t->dies[v].id;
        }
    }
    return t;
}

int MultiDieTopology::dieIndex(int id) const {
    for (std::size_t i = 0; i < dies.size(); i++)
        if (dies[i].id == id) return static_cast<int>(i);
    throw std::runtime_error(origin + ": unknown die " + std::to_string(id));
}

const DieDef &MultiDieTopology::die(int id) const { return dies[dieIndex(id)]; }

int MultiDieTopology::nextHop(int from, int to) const {
    if (from == to) return from;
    int n = next_[dieIndex(from)][dieIndex(to)];
    if (n < 0) throw std::runtime_error("no die path from " + std::to_string(from) + " to " + std::to_string(to));
    return n;
}

std::vector<int> MultiDieTopology::linksBetween(int a, int b) const {
    std::vector<int> out;
    for (std::size_t i = 0; i < links.size(); i++)
        if ((links[i].die[0] == a && links[i].die[1] == b) || (links[i].die[0] == b && links[i].die[1] == a))
            out.push_back(static_cast<int>(i));
    return out;
}

} // namespace ring
