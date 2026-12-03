#include "TraceFlitProtocol.h"
#include "Graph.h"
#include "Utils.h"
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/CocNodeIf.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/api/MemParams.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {

// The trace carries the CHI opcode of the model (ReadNoSnp = 4, CompData =
// 1028, ...); the external HA implements the CHI-lite subset of
// endpoints/Protocol.h, so map by channel:
//   REQ: ReadNoSnp / WriteNoSnp / Atom* stay CHI, the HA accepts both forms
//   DAT: WriteData (CHI) <-> NCBWrData, CompData <-> CompData
//   RSP: DBIDResp / Comp are shared
// Interleave-related keys of the model's daw.cfg (TDaw::parseFile); every
// other keyword (InstSpace, Cube_DAW_entry, domain/coalesce lists, ...) is
// not part of the HA interleaver.
bool isDawKey(const std::string &k) {
    static const std::set<std::string> keys = {
        "interleave_log_size", "hha_intlv_mode", "hha_intlv_mod_bits",  "zhuque_en",
        "cob_intlv_vh_seperate", "HApartitionNum", "msd_size_msb",      "dmc_per_hha",
        "intlv_seed",            "hha_intlv_hash_opt",
    };
    return keys.count(k) > 0 || k.compare(0, 17, "ipoly_bit_config_") == 0;
}

// The model's daw.cfg (TDaw::parseFile) is keyword based: `Name ( args )`
// entries and `key value` lines. The external HA model takes `key=value`
// lines, so a daw.cfg is reduced to the keys it knows:
//   HHA entry      -> `HApartitionNum <devCnt>` (one DAW domain per HHA)
//   ipoly_bit_config rows -> `ipoly_bit_config_<n> <bits>`
//   hha_intlv_* / interleave_log_size / HApartitionNum / msd_size_msb / ...
//                     -> as-is
// Other entries (Cube_DAW_entry, InstSpace, ...) do not reach the interleaver.
void appendDawCfg(const std::string &path, memsim::MemParams &out) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open DAW file " + path);
    std::string line;
    int lineNo = 0;
    bool inRows = false;
    while (std::getline(in, line)) {
        lineNo++;
        auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        // A blank line (or comment-only line) carries no token; rows may be
        // indented, so the row parser below must not require a leading key.
        std::string key;
        {
            std::istringstream head(line);
            if (!(head >> key)) {
                if (!inRows) continue;
                key.clear();
            }
        }
        if (key == "ipoly_bit_config_begin") {
            inRows = true;
            continue;
        }
        if (key == "ipoly_bit_config_end") {
            inRows = false;
            continue;
        }
        if (inRows) {
            if (key.empty()) continue;
            // `<n> <bits...>` -> ipoly_bit_config_<n> `b0,b1,...`
            std::ostringstream bits;
            std::string tok;
            int n = -1;
            std::istringstream row(line);
            while (row >> tok) {
                if (n < 0) {
                    char *end = nullptr;
                    const long v = std::strtol(tok.c_str(), &end, 0);
                    if (!end || *end) throw std::runtime_error(path + ":" + std::to_string(lineNo) + ": bad row " + line);
                    n = static_cast<int>(v);
                    continue;
                }
                bits << (bits.tellp() > 0 ? "," : "") << tok;
            }
            if (n >= 0) out.set("ipoly_bit_config_" + std::to_string(n), bits.str());
            continue;
        }
        std::istringstream ss(line);
        ss >> key;
        std::string rest;
        std::getline(ss, rest);
        while (!rest.empty() && std::isspace(static_cast<unsigned char>(rest.back()))) rest.pop_back();
        auto paren = rest.find('(');
        if (paren == std::string::npos) {
            // `key value` line.
            std::istringstream vs(rest);
            std::string v;
            if (!(vs >> v)) continue;
            // A key=value line of the external model wins over the same key
            // in the model's daw.cfg.
            if (!isDawKey(key) || out.has(key)) continue;
            out.set(key, v);
            continue;
        }
        if (rest.back() != ')') throw std::runtime_error(path + ":" + std::to_string(lineNo) + ": " + key + " ( unbalanced");
        std::istringstream args(rest.substr(paren + 1, rest.size() - paren - 1));
        std::vector<std::string> toks;
        std::string tok;
        while (std::getline(args, tok, ',')) {
            std::istringstream ts(tok);
            std::string w;
            while (ts >> w) toks.push_back(w);
        }
        if (toks.size() < 2) continue;
        // Cube_DAW_entry (type, nocId, [device, mode, domainNum | mode],
        // start, end, intlvOpt, devCnt, portList...). Only the HHA entry
        // defines the interleave partition count; the other entries (G_L2,
        // 3DIO, COALESCE_BUFFER, ...) do not reach the external interleaver.
        const std::string &type = toks[0];
        std::size_t base = 4;
        if (type == "HHA" || type == "HHA_dummy") base = 7;
        else if (type == "HWTS") base = 3;
        // The HHA entry is listed before the explicit HApartitionNum of the
        // file, so it only fills a value the file does not give.
        if ((type == "HHA" || type == "HHA_dummy") && toks.size() > base && !out.has("HApartitionNum"))
            out.set("HApartitionNum", toks[base]);
    }
}

// `parameter_base/msd.cfg` (TMsdCtrlMgr::parseFile): window bases and sizes
// in one `(a, b, c)` list; `msd_window_enable` marks the valid ones.
void appendMsdCfg(const std::string &path, memsim::MemParams &out) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open MSD file " + path);
    std::string line, bases, sizes;
    unsigned long long enable = ~0ULL;
    while (std::getline(in, line)) {
        auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key, val;
        {
            std::istringstream ks(line.substr(0, eq));
            ks >> key;
        }
        {
            std::istringstream vs(line.substr(eq + 1));
            vs >> val;
        }
        if (key == "msd_window_base_addr_list") bases = val;
        else if (key == "msd_window_size_list") sizes = val;
        else if (key == "msd_window_enable") enable = std::strtoull(val.c_str(), nullptr, 0);
    }
    auto listOf = [&path](const std::string &text) {
        std::vector<std::uint64_t> v;
        auto open = text.find('('), close = text.rfind(')');
        if (open == std::string::npos || close == std::string::npos || close < open)
            throw std::runtime_error(path + ": expected a (a, b, ...) list");
        std::string body = text.substr(open + 1, close - open - 1);
        std::istringstream in(body);
        std::string tok;
        while (std::getline(in, tok, ',')) {
            std::istringstream ts(tok);
            std::string w;
            if (!(ts >> w)) continue;
            v.push_back(std::strtoull(w.c_str(), nullptr, 0));
        }
        return v;
    };
    if (bases.empty() || sizes.empty()) return;
    const auto b = listOf(bases), sz = listOf(sizes);
    if (b.size() != sz.size()) throw std::runtime_error(path + ": window base/size count differ");
    std::string windows;
    for (std::size_t i = 0; i < b.size(); i++) {
        if (!((enable >> i) & 1ULL) || sz[i] == 0) continue;
        if (!windows.empty()) windows += ";";
        windows += std::to_string(b[i]) + "," + std::to_string(sz[i]);
    }
    if (!windows.empty()) out.set("msd_window", windows);
}

std::shared_ptr<const memsim::Interleaver> loadDawInterleaver(const std::string &path, int hhaNum,
                                                              const std::string &who) {
    memsim::MemParams p;
    try {
        p = TraceFlitProtocol::dawCfgParams(path);
    } catch (const std::exception &e) {
        std::cerr << "[trace] WARNING: cannot read DAW file " << path << " (" << e.what() << ")" << std::endl;
        return nullptr;
    }
    if (!p.has("msd_size_msb") && !p.has("msd_window")) p.set("msd_size_msb", "48");
    if (!p.has("dmc_per_hha")) p.set("dmc_per_hha", "8");
    if (!p.has("interleave_log_size")) p.set("interleave_log_size", "9");

    try {
        return memsim::makeInterleaver(p, hhaNum);
    } catch (const std::exception &e) {
        // The model's IPoly keeps the whole word of rows (8..11 included);
        // the external HA's IPoly permutes only its interleave bits (rows
        // 0..7). Addresses, and so the HHA selection, are the same as long
        // as the permuted bits do not overlap the selected bits; with more
        // rows the HA falls back to the default DV200 rows.
        if (p.has("ipoly_bit_config_8") && !p.has("ipoly_bit_config_0")) {
            p.set("hha_intlv_mode", "1");
            try {
                return memsim::makeInterleaver(p, hhaNum);
            } catch (const std::exception &) {
            }
        }
        std::cerr << "[trace] WARNING: DAW file " << path << " is not modelled by the external " << who << " ("
                  << e.what() << "), destination falls back to source die round robin" << std::endl;
        return nullptr;
    }
}

} // namespace

memsim::MemParams TraceFlitProtocol::dawCfgParams(const std::string &path) {
    memsim::MemParams p;
    appendDawCfg(path, p);
    // The windows of the HA's die decide sizeMsb and addrLinearize; every
    // exported die carries `parameter_base/msd.cfg` next to its daw.cfg.
    if (!p.has("msd_window")) {
        const std::filesystem::path msd = std::filesystem::path(path).parent_path().parent_path() / "parameter_base/msd.cfg";
        if (std::filesystem::exists(msd)) {
            try {
                appendMsdCfg(msd.string(), p);
            } catch (const std::exception &e) {
                std::cerr << "[trace] WARNING: cannot read MSD file " << msd << " (" << e.what() << ")" << std::endl;
            }
        }
    }
    return p;
}

// toOpcode keeps the trace opcode whenever it is already one of the
// endpoints::Opcode values, else picks the protocol opcode of that channel.
endpoints::Opcode toOpcode(fabric::Channel ch, std::uint16_t op) {
    using namespace endpoints;
    switch (op) {
    case ReadNoSnp:
    case WriteNoSnp:
    case CompData:
    case DBIDResp:
    case NCBWrData:
    case AtomicStore:
    case AtomicLoad:
        return static_cast<Opcode>(op);
    default:
        break;
    }
    switch (ch) {
    case fabric::Channel::REQ: return ReadNoSnp;
    case fabric::Channel::RSP: return DBIDResp;
    case fabric::Channel::SNP: return DBIDResp;
    case fabric::Channel::DAT: return NCBWrData;
    }
    return ReadNoSnp;
}

// CHI REQ opcode -> endpoints::Opcode. The external HA/COC/COC implement the
// CHI-lite subset of endpoints/Protocol.h, so the model's wire codes are
// mapped onto it:
//   0x04 ReadNoSnp / 0x05 WriteNoSnp / 0x00 ReqLCrd (credit, no data: read)
//   0x10/0x11/0x12/0x13 = ReadNoSnp* with ordering/snoop bits
//   0x1c WriteUnique*, 0x1d WriteNoSnpFull, 0x2b/0x2c AtomStore, 0x30 AtomLoad
// (exact CHI 6.x codes to be confirmed against the model headers).
endpoints::Opcode reqOpcode(std::uint16_t op) {
    using namespace endpoints;
    switch (op) {
    case 0x00:
    case 0x04:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
        return ReadNoSnp;
    case 0x05:
    case 0x1c:
    case 0x1d:
        return WriteNoSnp;
    case 0x2b:
    case 0x2c:
        return AtomicStore;
    case 0x30:
    case 0x31:
        return AtomicLoad;
    default:
        return ReadNoSnp;
    }
}

std::string deviceKey(const char *kind, std::uint32_t port) {
    // "0x1a" (no leading zeros beyond one), matching the device labels of the
    // MultiRing topology dump.
    std::ostringstream os;
    os << std::hex << "0x" << port;
    return std::string(kind) + "." + os.str();
}

constexpr int kPktColumns = 15;
constexpr int kFlitsetColumns = 18;
constexpr int kDevInKind = 10;

std::vector<std::string> splitCsv(const std::string &line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ',') {
            out.push_back(utils::trim(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(utils::trim(cur));
    return out;
}

bool allDigits(const std::string &s) {
    if (s.empty()) return false;
    for (char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

// Accepts decimal as well as the 0x form some exports use.
bool toU64(const std::string &s, std::uint64_t &v) {
    try {
        std::size_t used = 0;
        v = std::stoull(s, &used, 0);
        return used == s.size();
    } catch (const std::exception &) {
        return false;
    }
}

bool toI32(const std::string &s, int &v) {
    std::uint64_t u = 0;
    if (s.size() > 1 && s[0] == '-') {
        if (!toU64(s.substr(1), u) || u > 2147483648ull) return false;
        v = -static_cast<int>(u);
        return true;
    }
    if (!toU64(s, u) || u > 2147483647ull) return false;
    v = static_cast<int>(u);
    return true;
}

bool toDouble(const std::string &s, double &v) {
    try {
        std::size_t used = 0;
        v = std::stod(s, &used);
        return used == s.size();
    } catch (const std::exception &) {
        return false;
    }
}


TraceFlitProtocol::Params TraceFlitProtocol::parseParams(const std::string &text) {
    Params p;
    std::istringstream in(text);
    std::string tok;
    auto number = [&](const std::string &k, const std::string &v) {
        double d = 0;
        if (!toDouble(v, d)) throw std::runtime_error("TraceFlitProtocol: '" + k + "' is not a number: " + v);
        return d;
    };
    while (in >> tok) {
        auto eq = tok.find('=');
        if (eq == std::string::npos || eq == 0 || eq + 1 == tok.size())
            throw std::runtime_error("TraceFlitProtocol: expected key=value, got '" + tok + "'");
        const std::string k = tok.substr(0, eq), v = tok.substr(eq + 1);
        if (k == "trace") p.traceFile = v;
        else if (k == "channel") p.channelNode = v;
        else if (k == "mem") p.mem = v;
        else if (k == "maxNs") p.maxNs = number(k, v);
        else if (k == "traceStart") p.traceStart = static_cast<int>(number(k, v));
        else if (k == "memNs") p.memNs = number(k, v);
        else if (k == "hacfg" || k == "hacfgFile") p.haCfg = v;
        else if (k == "traceCount") p.traceCount = static_cast<int>(number(k, v));
        else if (k == "limit") p.limit = static_cast<int>(number(k, v));
        else throw std::runtime_error("TraceFlitProtocol: unknown key '" + k + "'");
    }
    if (p.traceFile.empty()) throw std::runtime_error("TraceFlitProtocol: missing key 'trace'");
    return p;
}

namespace {
// Minimal routing/arbitration for MultiRing runs: the ring engine routes by
// its own Route tables, so these only satisfy the shared Simulator interface.
class PlaceholderRouting : public RoutingAlgorithm {
  public:
    using RoutingAlgorithm::RoutingAlgorithm;
    std::string getName() const override { return "PlaceholderRouting"; }
    std::array<int, 4> getPreferences(const Packet &, int) const override {
        return {{utils::INF, utils::INF, utils::INF, utils::INF}};
    }
    void clear() override {}
};

class PlaceholderArbiter : public Arbiter {
  public:
    using Arbiter::Arbiter;
    std::string getName() const override { return "PlaceholderArbiter"; }
    std::vector<int> arbitrate(const std::vector<Packet> &, const std::vector<int> &, int) const override {
        throw std::runtime_error("PlaceholderArbiter: MultiRing runs do not arbitrate on the graph");
    }
};

// Trace sink: drops whatever a device that the trace does not model receives
// (forwarded traffic, unmodelled sources) and records the arrival.
class TraceSink : public fabric::Endpoint {
  public:
    explicit TraceSink(std::string name) : Endpoint(std::move(name)) {}
    void deliver(fabric::TxnPtr t, fabric::Tick now) override {
        arrivals.erase(t->tag);
        received++;
        const fabric::Tick at = t->injected >= 0 ? t->injected : t->created;
        if (at >= 0) {
            latencySamples++;
            latencySum += fabric::ticksToNs(now - at);
        }
    }
    bool busy() const override { return !arrivals.empty(); }
    std::set<std::uint64_t> arrivals;
    std::int64_t received = 0;
    std::int64_t missingTag = 0;
    std::int64_t latencySamples = 0;
    double latencySum = 0;
};

}  // namespace

std::string TraceFlitProtocol::bridgeNameToNode(const std::string &bridge) {
    // ManyRing_0_0_0_1x1bridge_0x1a -> die0.Generic.0x1a, the MultiRing device
    // naming "die<d>.<kind>.<port>" that die deviceType reports.
    std::string b = utils::trim(bridge);
    if (b.empty()) return {};
    std::vector<std::string> parts;
    std::string cur;
    for (char c : b) {
        if (c == '_') {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    parts.push_back(cur);
    if (parts.size() < 5 || parts[0] != "ManyRing") return {};
    // parts: ManyRing <chip> <top die> <die> <n> <kind> 0x<portId>
    const std::string &dieS = parts[3];
    const std::string &rest = parts.back();  // 0x<portId>
    if (rest.size() < 3 || rest[0] != '0' || (rest[1] != 'x' && rest[1] != 'X')) return {};
    std::uint64_t port = 0;
    if (!toU64(rest, port) || !allDigits(dieS)) return {};
    return "die" + dieS + "." + deviceKey("Generic", static_cast<std::uint32_t>(port));
}

bool TraceFlitProtocol::parseLine(const std::string &raw, int lineNo, Flit &f, std::string &why) {
    std::string line = utils::trim(raw);
    why.clear();
    if (line.empty() || line[0] == '#') return false;
    std::vector<std::string> c = splitCsv(line);
    bool flitset = static_cast<int>(c.size()) == kFlitsetColumns;
    if (flitset) {
        int kind = 0;
        if (!toI32(c[7], kind)) {
            why = "line " + std::to_string(lineNo) + ": bad event kind";
            return false;
        }
        if (kind != kDevInKind) return false;  // ring events repeat the flit
        f.name = c[17];
    } else if (static_cast<int>(c.size()) == kPktColumns) {
        f.name = c[3];
    } else {
        why = "line " + std::to_string(lineNo) + ": expected " + std::to_string(kPktColumns) + " (PKT) or " +
              std::to_string(kFlitsetColumns) + " (FLITSET) columns, got " + std::to_string(c.size());
        return false;
    }
    std::uint64_t u = 0;
    bool ok = toDouble(c[0], f.ns) && toI32(c[1], f.chip) && toI32(c[2], f.die) && toI32(c[4], f.channel) &&
              toI32(c[5], f.sub);
    // A FLITSET dst port names the port group (0x2c7, 0x230, ...), a PKT dst
    // carries the final device port (void in the CHI semantics).
    const int opcCol = flitset ? 11 : 8;
    ok = ok && toU64(c[opcCol], u);
    f.opcode = static_cast<std::uint16_t>(u & 0xffffu);
    ok = ok && toU64(c[opcCol + 1], u);
    f.size = static_cast<std::uint32_t>(u);
    ok = ok && toU64(c[opcCol + 2], f.addr);
    ok = ok && toU64(c[opcCol + 3], u);
    f.srcId = static_cast<std::uint16_t>(u & 0xffffu);
    ok = ok && toU64(c[12], u);
    f.tgtId = static_cast<std::uint16_t>(u & 0xffffu);
    ok = ok && toU64(c[13], u);
    f.txnId = static_cast<std::uint16_t>(u & 0xffffu);
    if (!ok) {
        why = "line " + std::to_string(lineNo) + ": bad numeric field";
        return false;
    }
    if (f.channel < 0 || f.channel >= fabric::kChannelCount) {
        why = "line " + std::to_string(lineNo) + ": channel " + c[4] + " outside REQ/RSP/SNP/DAT";
        return false;
    }
    if (f.ns < 0) {
        why = "line " + std::to_string(lineNo) + ": negative ns";
        return false;
    }
    if (flitset) {
        // kind-10 argA is 4294967295 (none) and argB is the flit id.
        std::uint64_t flitId = 0;
        if (!toU64(c[10], flitId) || flitId > 0xffffffffull) {
            why = "line " + std::to_string(lineNo) + ": bad flitID";
            return false;
        }
        f.flitId = flitId;
        f.portId = static_cast<std::uint32_t>(flitId);
        f.key = static_cast<std::uint64_t>(lineNo);
        return true;
    }
    if (!toU64(c[6], u)) {
        why = "line " + std::to_string(lineNo) + ": bad portId";
        return false;
    }
    f.portId = static_cast<std::uint32_t>(u);
    // The header says flitID, but TBridge passes the device port id and
    // srcid (TRC_PKT -> ringdbgns::pkt: `unsigned long long fid`), and the
    // reference CSVs show columns 6/11 equal and column 7 equal to column 12
    // (e.g. 24.64,...,640,0,4,...,640,604,...). So columns 6/7 are not an id.
    // Rows are keyed by their position instead: trace order pairs a flit's
    // injection with its delivery at the same (bridge, txnid).
    if (!toU64(c[7], u)) {
        why = "line " + std::to_string(lineNo) + ": bad column 7";
        return false;
    }
    f.flitId = u;
    f.key = static_cast<std::uint64_t>(lineNo);
    return true;
}


std::vector<TraceFlitProtocol::Flit> TraceFlitProtocol::loadTrace(const std::string &path, int start, int count) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("TraceFlitProtocol: cannot open trace file " + path);
    std::vector<Flit> out;
    std::string line;
    int lineNo = 0, dataLine = 0, skipped = 0, malformed = 0;
    std::string firstError;
    while (std::getline(in, line)) {
        lineNo++;
        Flit f;
        std::string why;
        if (!parseLine(line, lineNo, f, why)) {
            if (!why.empty() && malformed++ == 0) firstError = why;
            continue;
        }
        if (start > 0 && skipped++ < start) continue;
        out.push_back(std::move(f));
        if (++dataLine == count) break;
    }
    if (in.bad()) throw std::runtime_error("TraceFlitProtocol: error reading " + path);
    if (malformed > 0)
        throw std::runtime_error("TraceFlitProtocol: " + std::to_string(malformed) + " malformed line(s) in " + path +
                                 " (first: " + firstError + ")");
    return out;
}

namespace {
// One Device node for the graph-independent Simulator interface; MultiRing
// runs never route on it.
std::unique_ptr<Graph> makePlaceholderGraph() {
    auto g = std::make_unique<Graph>();
    g->n = 1;
    g->maxX = g->maxY = 1;
    g->name = "placeholder";
    g->coordinates.assign(1, {0, 0});
    g->nodeType.assign(1, utils::LargeRouter);
    // Every node needs one outgoing port: the graph Simulator sizes its
    // entering/exiting lists from this count.
    g->adjacencyList.assign(1, {0, -1, -1, -1});
    g->areConnected.assign(1, std::vector<int>(1, 0));
    return g;
}
}  // namespace

TraceFlitProtocol::TraceFlitProtocol(const Params &p, const Graph &g, const RoutingAlgorithmCreator &algoc,
                                     const ArbiterCreator &arbc, Generator &, int repeat,
                                     const std::string &resultsDirectory, bool multiRing)
    : p_(std::make_unique<Params>(p)), graph_(multiRing ? makePlaceholderGraph() : nullptr) {
    if (multiRing) {
        routing_ = std::make_unique<PlaceholderRouting>(*graph_);
        arb_ = std::make_unique<PlaceholderArbiter>(*routing_);
    } else {
        routing_ = algoc(g);
        arb_ = arbc(*routing_);
    }
    simPtr_ = std::make_unique<Simulator>(*arb_);
    sim = simPtr_.get();
    if (!multiRing) gName_ = std::make_shared<std::string>(g.getName());
    if (repeat != 0)
        throw std::runtime_error("TraceFlitProtocol: numRepeats must be 1 (trace replay is deterministic, got repeat " +
                                 std::to_string(repeat) + ")");
    if (p_->traceFile.empty()) throw std::runtime_error("TraceFlitProtocol: missing key 'trace'");
    if (p_->mem != "none" && p_->mem != "tlm" && p_->mem != "cycle" && p_->mem != "ha")
        throw std::runtime_error("TraceFlitProtocol: mem must be none, tlm, cycle or ha");
    flits_ = loadTrace(p_->traceFile, p_->traceStart, p_->traceCount);
    simPtr_->metrics.resultsDirectory = resultsDirectory;
    simPtr_->metrics.protName = getName();
}

TraceFlitProtocol::~TraceFlitProtocol() = default;

std::string TraceFlitProtocol::getName() const {
    // MultiRing runs use a placeholder graph; the trace file names the run.
    const bool graph = gName_ != nullptr && !gName_->empty();
    return "TraceFlitProtocol_" + std::filesystem::path(p_->traceFile).stem().string() + "_" +
           (graph ? *gName_ + "_" + sim->algo.getName() + "_" + sim->arb.getName() : std::string("MultiRing"));
}

// ------------------------------------------------------------------- graph

void TraceFlitProtocol::collectGraphNodes(const Graph &g) {
    for (int n = 0; n < g.n; n++) {
        // Mesh/torus dump: every non-router endpoint can send or receive; the
        // trace's own (die, port) is mapped in trace order (resolveGraph).
        const int t = static_cast<int>(g.nodeType[n]);
        if (t == utils::MemoryController || t == utils::MeshMC)
            memoryNodes_.push_back(n);
        else if (t == utils::LargeRouter || t == utils::SmallRouter || t == utils::UTurnRouter)
            continue;
        else
            senderNodes_.push_back(n);
    }
}

void TraceFlitProtocol::resolveGraph() {
    // Named dumps (MultiRing nodes written as "die<d>.<kind>.<port>") carry
    // the same name as the trace bridge name.
    std::size_t s = 0, m = 0;
    for (Flit &f : flits_) {
        int pick = -1;
        const bool fromSource = f.channel == fabric::idx(fabric::Channel::REQ) ||
                                f.channel == fabric::idx(fabric::Channel::SNP);
        if (fromSource) {
            if (!senderNodes_.empty()) pick = senderNodes_[s++ % senderNodes_.size()];
            else if (!memoryNodes_.empty()) pick = memoryNodes_[m++ % memoryNodes_.size()];
        } else {
            if (!memoryNodes_.empty()) pick = memoryNodes_[m++ % memoryNodes_.size()];
            else if (!senderNodes_.empty()) pick = senderNodes_[s++ % senderNodes_.size()];
        }
        if (pick < 0) {
            unresolved_++;
            continue;
        }
        f.dstNode = pick;
    }
    if (unresolved_ > 0)
        std::cerr << "[trace] WARNING: " << unresolved_ << " flit(s) have no graph destination (not replayed)" << std::endl;
}

void TraceFlitProtocol::run() {
    // Graph path: the deflection engine has no memory loop, so the trace is
    // replayed one-way (injection latency only). Use `MultiRing` for the
    // end-to-end latency of the external implementation.
    collectGraphNodes(sim->g);
    resolveGraph();
    if (memoryNodes_.empty() && senderNodes_.empty())
        throw std::runtime_error("TraceFlitProtocol: graph " + sim->g.getName() + " has no endpoint node");
    // One flit at a time, so the trace time is the injection time (entries
    // without a graph node are not lost: they are stepped over, not
    // injected).
    std::size_t row = 0;
    while (row < flits_.size() && (p_->limit < 0 || injected_ < p_->limit)) {
        const Flit &f = flits_[row++];
        if (f.dstNode < 0 || f.dstNode >= sim->g.n) continue;
        sim->generatePacket(f.dstNode, f.dstNode);
        injected_++;
        sim->step();
    }
    if (injected_ == 0)
        throw std::runtime_error("TraceFlitProtocol: no flit could be mapped onto graph " + sim->g.getName());
    const utils::Cycle maxCycles = static_cast<utils::Cycle>(std::ceil(p_->maxNs)) + 1;
    std::int64_t delivered = 0;
    utils::Cycle cycle = 0;
    while (delivered < injected_ && cycle < maxCycles) {
        sim->step();
        delivered += static_cast<std::int64_t>(sim->deliveredLastCycle.size());
        cycle++;
    }
    simPtr_->metrics.totalCycles = cycle;
    simPtr_->metrics.totalPackets = injected_;
    simPtr_->metrics.deliveredPackets = delivered;
    terminalArrivals_ = delivered;
    if (delivered < injected_)
        std::cerr << "[trace] WARNING: " << (injected_ - delivered) << " of " << injected_
                  << " flit(s) still in flight after " << p_->maxNs << " ns" << std::endl;
    std::cerr << "[trace] graph " << sim->g.getName() << ": injected " << injected_ << " flit(s) from " << p_->traceFile
              << std::endl;
}

void TraceFlitProtocol::writeMetrics() {
    simPtr_->metrics.writeToFile();
    std::string file = (std::filesystem::path(simPtr_->metrics.resultsDirectory) / ("trace_flit_" + getName())).string();
    std::ofstream out = utils::getFileStream(file);
    out << "status " << (unresolved_ == 0 && skipped_ == 0 ? "PASS" : "WARN") << '\n';
    out << "mem " << p_->mem << '\n';
    out << "traceFlits " << flits_.size() << '\n';
    out << "injectedFlits " << injected_ << '\n';
    out << "unresolvedFlits " << unresolved_ << '\n';
    out << "skippedFlits " << skipped_ << '\n';
    out << "symbolicTrsdFlits " << symbolicFlits_ << '\n';
    out << "terminalArrivals " << terminalArrivals_ << '\n';
    out << "waitingFlits " << waiting_ << '\n';
    out << "avgFlitLatencyNs " << terminalLatencyAvgNs_ << '\n';
    out << "responseRows " << responseRows_ << '\n';
    out << "responseRowsUnanswered " << responseRowsUnanswered_ << '\n';
    out << "totalCycles " << simPtr_->metrics.totalCycles << '\n';
    out << "deliveredPackets " << simPtr_->metrics.deliveredPackets << '\n';
    out.close();
    std::cerr << ">>> Created file " << file << std::endl;
}

// --------------------------------------------------------------- MultiRing

void TraceFlitProtocol::collectPorts(const std::string &systemPath, const std::string &topologyDir) {
    auto topo = ring::MultiDieTopology::load(systemPath, topologyDir);
    // Trace die numbering: the bottom chips (isTopDie false) are numbered
    // first, one per chip, the top dies follow in system order. The system
    // file may list fewer bottom chips than the trace (6-top = 1, 12-top = 2);
    // extra trace dies are folded onto the first bottom die of the system as
    // a symbolic TRSD (to be confirmed).
    std::vector<int> bottoms, tops;
    for (const ring::DieDef &d : topo->dies) {
        if (!d.topDie) bottoms.push_back(d.id);
        else tops.push_back(d.id);
    }
    {
        std::set<std::pair<int, int>> traceDies;
        for (const Flit &f : flits_) traceDies.insert({f.chip, f.die});
        int nBottom = 0;
        for (const auto &cd : traceDies)
            if (static_cast<std::size_t>(cd.second) < bottoms.size()) dieMap_[cd] = bottoms[cd.second];
            else dieMap_[cd] = tops[std::min(static_cast<std::size_t>(cd.second - bottoms.size()), tops.size() - 1)];
        nBottom = static_cast<int>(bottoms.size());
        if (nBottom == 0 && !tops.empty())
            for (auto &kv : dieMap_) kv.second = tops.front();
    }
    for (const ring::DieDef &d : topo->dies) {
        for (const ring::DeviceAttach &dev : d.mr->devices) {
            const std::string name = "die" + std::to_string(d.id) + "." + deviceKey(dev.kind.c_str(), dev.portId);
            if (portIndex_.count(name)) continue;
            const int idx = static_cast<int>(portId_.size());
            portIndex_[name] = idx;
            portId_.push_back({d.id, dev.portId});
            portName_.push_back(name);
            portByKind_[{d.id, dev.kind}].push_back(idx);
            if (!portByPort_.count({d.id, dev.portId})) portByPort_[{d.id, dev.portId}] = idx;
        }
        // COC IO ports (3DIO gateways on the TOP die) are valid sinks too.
        for (const ring::LinkDef &l : topo->links) {
            if (!l.ioPort) continue;
            const int dieIdx = l.topSide == 0 ? l.die[0] : l.die[1];
            const std::string name = "die" + std::to_string(dieIdx) + "." + deviceKey("IO3D", *l.ioPort);
            if (portIndex_.count(name)) continue;
            const int idx = static_cast<int>(portId_.size());
            portIndex_[name] = idx;
            portId_.push_back({dieIdx, *l.ioPort});
            portName_.push_back(name);
            portByKind_[{dieIdx, "IO3D"}].push_back(idx);
            if (!portByPort_.count({dieIdx, *l.ioPort})) portByPort_[{dieIdx, *l.ioPort}] = idx;
        }
    }
}

int TraceFlitProtocol::mapDie(int chip, int die) const {
    auto it = dieMap_.find({chip, die});
    return it == dieMap_.end() ? -1 : it->second;
}

int TraceFlitProtocol::resolveDevicePort(int die, std::uint32_t rawPort) const {
    auto exact = portByPort_.find({die, rawPort});
    if (exact != portByPort_.end()) return static_cast<int>(exact->first.second);
    // Otherwise a device id of that die that is a byte of the raw bridge
    // port id. The model ORs higher bits into the bridge's portId
    // (e.g. 0x2c70259 -> 0x259, 0x230025c -> 0x25c; evidence:
    // docs/dv200_external_impl/11_af01_trace_and_perf.md, exact bit layout
    // to be confirmed). Prefer the smallest encoded value.
    int best = -1;
    int bestExtra = 1 << 20;
    for (const auto &kv : portByPort_) {
        if (kv.first.first != die) continue;
        const std::uint32_t p = kv.first.second;
        if (p == 0) continue;
        for (int shift = 8; shift < 32; shift += 8) {
            if (p != ((rawPort >> shift) & 0xffu)) continue;
            const int extra = static_cast<int>(rawPort >> (shift + 8));
            if (extra < bestExtra) {
                bestExtra = extra;
                best = static_cast<int>(p);
            }
        }
    }
    return best;
}

void TraceFlitProtocol::resolvePorts() {
    // The bridge name is authoritative: "ManyRing_<chip>_<top>_<die>_<n>_
    // <kind>_0x<port>" names the top die of the bridge's die and the die
    // inside it. PortId 0 is valid (the IO bridges of the top die).
    std::map<std::uint32_t, int> bridgePort;
    for (Flit &f : flits_) {
        const std::string node = bridgeNameToNode(f.name);
        if (node.empty()) continue;
        // The trace filter does not drop DAT/RSP rows a device injected, so
        // every row of this file was net-injected at that bridge.
        auto it = portIndex_.find(node);
        if (it == portIndex_.end()) {
            // Dropping the leading group/type bits of the bridge port id.
            std::uint64_t raw64 = 0;
            const std::uint32_t raw = (toU64(node.substr(node.rfind('.') + 1), raw64) && raw64 <= 0xffffffffull)
                                          ? static_cast<std::uint32_t>(raw64)
                                          : 0xffffffffu;
            if (raw != 0xffffffffu) {
                const int id = resolveDevicePort(f.die, raw);
                bridgePort.emplace(raw, -1);
                if (id >= 0) {
                    auto pit = portByPort_.find({f.die, static_cast<std::uint32_t>(id)});
                    if (pit != portByPort_.end()) bridgePort[raw] = pit->second;
                }
                auto bp = bridgePort.find(raw);
                if (bp != bridgePort.end() && bp->second >= 0) f.srcPort = portId_[bp->second];
            }
            continue;
        }
        f.srcPort = portId_[it->second];
    }
    // Rows without a name (FLITSET) inherit from the same flit id / txn.
    std::map<std::uint64_t, fabric::GlobalPortId> keyed;
    for (const Flit &f : flits_)
        if (f.srcPort.valid()) keyed[f.key] = f.srcPort;
    for (Flit &f : flits_) {
        if (f.srcPort.valid()) continue;
        auto it = keyed.find(f.key);
        if (it != keyed.end()) f.srcPort = it->second;
    }
    // Otherwise use the row's own (die, port) when the topology has it.
    for (Flit &f : flits_) {
        if (f.srcPort.valid()) continue;
        std::uint64_t raw64 = 0;
        if (!toU64(f.name.substr(f.name.rfind('.') + 1), raw64) || raw64 > 0xffffffffu) continue;
        const int id = resolveDevicePort(f.die, static_cast<std::uint32_t>(raw64));
        if (id < 0) continue;
        auto pit = portByPort_.find({f.die, static_cast<std::uint32_t>(id)});
        if (pit != portByPort_.end()) f.srcPort = portId_[pit->second];
    }
    unresolved_ = 0;
    for (const Flit &f : flits_)
        if (!f.srcPort.valid()) unresolved_++;
    if (unresolved_)
        std::cerr << "[trace] WARNING: " << unresolved_ << " of " << flits_.size()
                  << " flit(s) do not name a port of this topology (not replayed)" << std::endl;
}

void TraceFlitProtocol::runMultiRing(const std::string &systemPath, const std::string &topologyDir) {
    using namespace endpoints;
    using namespace fabric;
    auto topo = ring::MultiDieTopology::load(systemPath, topologyDir);
    collectPorts(systemPath, topologyDir);
    if (portId_.empty()) throw std::runtime_error("TraceFlitProtocol: " + systemPath + " has no device ports");
    if (p_->channelNode.empty() && !portByKind_.empty()) {
        for (const auto &e : portByKind_)
            if (e.first.second == "HA") {
                p_->channelNode = "HA";
                break;
            }
    }
    resolvePorts();
    if (p_->channelNode.empty())
        throw std::runtime_error("TraceFlitProtocol: key 'channel=<DeviceKind>' is needed for DAT/RSP rows");
    // Destinations: DAT/RSP are answered by a memory-kind port; REQ/SNP go
    // to the HA the model's DAW picks for the address (one Interleaver over
    // the sorted HA ports, as CoreProtocol does) when the HA parameters are
    // available, otherwise to the HA of the source die, round robin by the
    // source port.
    std::map<int, std::vector<GlobalPortId>> memOfDie;
    for (const auto &e : portByKind_) {
        if (e.first.second != p_->channelNode) continue;
        for (int idx : e.second) memOfDie[e.first.first].push_back(portId_[idx]);
    }
    if (memOfDie.empty())
        throw std::runtime_error("TraceFlitProtocol: no '" + p_->channelNode + "' port in " + systemPath);
    std::map<int, std::vector<GlobalPortId>> reqSinks;
    for (const auto &e : portByKind_) {
        if (e.first.second != "HA") continue;
        for (int idx : e.second) reqSinks[e.first.first].push_back(portId_[idx]);
    }
    if (reqSinks.empty()) reqSinks = memOfDie;
    std::vector<GlobalPortId> memPortsSorted;
    for (const auto &e : memOfDie)
        for (const GlobalPortId &id : e.second) memPortsSorted.push_back(id);
    std::sort(memPortsSorted.begin(), memPortsSorted.end());
    memPortsSorted.erase(std::unique(memPortsSorted.begin(), memPortsSorted.end()), memPortsSorted.end());
    std::shared_ptr<const memsim::Interleaver> intlv;
    if (!p_->haCfg.empty()) {
        try {
            intlv = loadDawInterleaver(p_->haCfg, static_cast<int>(memPortsSorted.size()), "HA");
        } catch (const std::exception &e) {
            std::cerr << "[trace] WARNING: cannot load HA DAW parameters from " << p_->haCfg << " (" << e.what()
                      << "), destination HA falls back to source die round robin" << std::endl;
        }
    }
    for (Flit &f : flits_) {
        if (!f.srcPort.valid()) continue;
        // A memory-kind source (HA, COC, IO) starts traffic for a real
        // device and was already net-injected at its final target; a device
        // bridge (AIC, STARS, ...) starts a request that goes to a memory.
        const bool memSource = std::any_of(memPortsSorted.begin(), memPortsSorted.end(),
                                           [&](const GlobalPortId &id) { return id == f.srcPort; });
        if (memSource) {
            f.dstPort = f.srcPort;
            continue;
        }
        if (intlv) {
            try {
                f.dstPort = memPortsSorted.at(static_cast<std::size_t>(intlv->daw(f.addr).haId) % memPortsSorted.size());
            } catch (const std::out_of_range &) {
                f.dstPort = memPortsSorted[static_cast<std::size_t>(f.srcPort.port) % memPortsSorted.size()];
            }
        } else {
            std::vector<GlobalPortId> &c = reqSinks[f.srcPort.die];
            const std::vector<GlobalPortId> &s2 = c.empty() ? memOfDie.begin()->second : c;
            f.dstPort = s2[static_cast<std::size_t>(f.srcPort.port) % s2.size()];
        }
    }
    ring::Mechanisms mech;
    mech.apply(topo->mechanisms);
    ring::MultiRingFabric fab(topo, mech, ring::GatewaySelect::Interleave);
    SimKernel kernel;
    fab.elaborate(kernel);
    NodeSet nodes(fab);

    // The model's DEV_IN rows carry the flit the device injected, so the
    // trace supplies the request side and its time. The response side is the
    // end-to-end latency that the comparison cares about, produced by the
    // memory model (mem=ha) or by the fixed latency (mem=tlm/cycle).
    // The model's DEV_IN rows carry the flit the device injected, so the
    // trace supplies the request side and its time. The response side is the
    // end-to-end latency the comparison cares about, produced by the memory
    // model (mem=ha) or by the fixed latency (mem=tlm/cycle).
    // Rows are replayed in trace order per source port; the trace itself
    // orders a flit's request before its delivery, so no cross-port pairing
    // is needed here.
    std::map<GlobalPortId, std::vector<const Flit *>> bySrc;
    for (const Flit &f : flits_)
        if (f.srcPort.valid() && (f.channel == fabric::idx(Channel::REQ) || f.srcPort == f.dstPort))
            bySrc[f.srcPort].push_back(&f);

    class Injector : public fabric::Endpoint {
      public:
        Injector(TraceFlitProtocol &p, SimKernel &k, NocPort &np, TraceSink &sink, std::vector<const Flit *> rows)
            : Endpoint("trace_" + np.info().name), proto_(p), kernel_(k), port_(np), sink_(sink),
              rows_(std::move(rows)) {}
        ~Injector() override {
            if (proto_.waiting_blocks_) proto_.waiting_blocks_--;
        }
        void deliver(TxnPtr t, Tick now) override { sink_.deliver(std::move(t), now); }
        bool busy() const override { return next_ < rows_.size(); }
        void start() override { schedule(); }
        // A row is ready when the trace time passed and its port takes the
        // flit this cycle.
        enum class State { Injected, Waiting, Blocked };
        State tryRow(const Flit &f) {
            if (nsToTicks(f.ns) > kernel_.now()) return State::Blocked;
            if (!port_.canSend(static_cast<Channel>(f.channel), f.sub)) return State::Blocked;
            return State::Injected;
        }
        void poll() {
            if (next_ >= rows_.size()) return;
            const State st = tryRow(*rows_[next_]);
            if (st == State::Injected) {
                fire();
                return;
            }
            if (st == State::Waiting && !proto_.waiting_blocks_++) proto_.waiting_++;
            schedulePoll();
        }
        // Back-pressure: retry once per NoC cycle instead of once per ns.
        void schedulePoll() {
            ++polls_;
            kernel_.scheduleIn(port_.info().nocDomain.period, [this] { poll(); });
        }
        void releaseWait() {
            if (proto_.waiting_blocks_) proto_.waiting_blocks_--;
            if (!proto_.waiting_blocks_) proto_.waiting_ = 0;
        }
        void fire() {
            if (next_ >= rows_.size()) return;
            const Flit &f = *rows_[next_];
            // Late rows (trace time already passed, back-pressure included)
            // are injected as soon as possible and counted as back-pressure.
            if (polls_) {
                proto_.injectBackpressureNs_ += ticksToNs(kernel_.now() - nsToTicks(f.ns));
                proto_.injectPolls_ += polls_;
                polls_ = 0;
            }

            // A bridge that starts a request is a requester: the HA model
            // wants the CHI-lite opcode of the access, not the CHI wire code.
            // Rows a memory-kind port injected are the response side of a
            // transaction (CompData/DBIDResp/...), replayed as such.
            const bool fromMemory = f.srcPort == f.dstPort;
            const auto op = fromMemory ? toOpcode(static_cast<Channel>(f.channel), f.opcode)
                                       : reqOpcode(f.opcode);
            // The trace only orders flits; tags pair nothing in this run.
            auto t = makeTxn(static_cast<Channel>(f.channel), op, port_.info().id, f.dstPort, ++tagSeq_,
                             f.size ? f.size : 64);
            auto info = std::make_shared<ReqInfo>();
            info->addr = f.addr;
            info->size = f.size ? f.size : 64;
            t->payload = info;
            t->created = kernel_.now();
            sink_.arrivals.insert(f.key);
            port_.send(std::move(t));
            proto_.injected_++;
            ++next_;
            schedule();
        }

      private:
        void schedule() {
            if (next_ >= rows_.size()) return;
            const Tick at = std::max(nsToTicks(rows_[next_]->ns), kernel_.now());
            kernel_.scheduleAt(at, [this] { poll(); });
        }
        TraceFlitProtocol &proto_;
        SimKernel &kernel_;
        NocPort &port_;
        TraceSink &sink_;
        std::uint64_t tagSeq_ = 0;
        std::vector<const Flit *> rows_;
        std::size_t next_ = 0;
        std::uint64_t polls_ = 0;
    };
    // One injector per port: a device with several trace sources (the top
    // die's COC IO ports all appear as the same IO3D socket) gets one
    // endpoint, whose rows stay in trace order.
    auto &sink = nodes.add<TraceSink>("trace_sink");
    std::vector<Injector *> injectors;
    for (auto *np : fab.ports()) {
        auto it = bySrc.find(np->info().id);
        if (it == bySrc.end()) continue;
        Injector &inj = nodes.add<Injector>(*this, kernel, *np, sink, it->second);
        nodes.bind(inj, *np);
        injectors.push_back(&inj);
    }
    // Terminal side: the trace says where every flit goes, so no device the
    // trace does not model must answer. Every unbound port gets the sink.
    nodes.bind(sink, *fab.port(fabric::GlobalPortId{0, 0}));
    nodes.finalize(kernel);
    const Tick limit = nsToTicks(p_->maxNs);
    // Run until the trace is replayed and the network is empty (or maxNs).
    // Rows the trace starts at a memory port are net-injected at that port and
    // answered by the sink there, so they do not keep the run alive.
    int steps = 0;
    Tick idleSince = -1;
    kernel.runUntil(
        [&] {
            const bool nb = nodes.busy();
            const bool ni = !fab.networkIdle();
            const bool active = nb || ni;
            if (active) {
                idleSince = -1;
            } else if (idleSince < 0) {
                idleSince = kernel.now();
            }
            if (!active && kernel.now() - idleSince > fabric::nsToTicks(1000)) return true;
            return ++steps % 256 == 0 && !active && sink.arrivals.empty();
        },
        limit);
    const double ns = ticksToNs(kernel.now());
    const double ghz = topo->dies.empty() ? 1.0 : topo->dies.front().nocGHz;
    simPtr_->metrics.totalCycles = static_cast<utils::Cycle>(std::llround(ns * ghz));
    simPtr_->metrics.totalPackets = injected_;
    terminalArrivals_ = sink.received;
    // Rows still in flight: the rows of source ports that were never
    // replayed (unsatisfied rows do not keep the run alive), plus the flits
    // this run injected that have not reached their endpoint.
    simPtr_->metrics.deliveredPackets = terminalArrivals_;
    std::int64_t unanswered = 0;
    for (const Flit &f : flits_) unanswered += sink.arrivals.count(f.key) ? 1 : 0;
    unanswered += static_cast<std::int64_t>(flits_.size()) - unresolved_ - injected_;
    terminalLatencyAvgNs_ = sink.latencySamples ? sink.latencySum / static_cast<double>(sink.latencySamples) : 0;
    responseRows_ = 0;
    responseRowsUnanswered_ = 0;
    for (const Flit &f : flits_) {
        if (!f.srcPort.valid() || f.srcPort == f.dstPort) continue;
        responseRows_++;
        responseRowsUnanswered_ += sink.arrivals.count(f.key) ? 1 : 0;
    }
    const bool drained = !nodes.busy() && fab.networkIdle() && unanswered == 0;
    std::cerr << "[trace] MultiRing: injected " << injected_ << " flit(s) from " << bySrc.size() << " source port(s) of "
              << p_->traceFile << " (" << skipped_ << " skipped), simulated " << ns << " ns ("
              << simPtr_->metrics.totalCycles << " cycles, mem=" << p_->mem << "); back-pressure "
              << injectBackpressureNs_ << " ns over " << injectPolls_ << " poll(s)" << std::endl;
    const double avgLat = terminalLatencyAvgNs_;
    std::cerr << "[trace] terminal: " << sink.received << " of " << injected_ << " injected + " << responseRows_
              << " response row(s) arrived, latency avg " << avgLat << " ns ("
              << sink.latencySamples << " sampled, " << sink.missingTag << " tag 0)" << std::endl;
    if (!drained)
        std::cerr << "[trace] WARNING: did not drain (" << unanswered << " flit(s) still in flight after " << p_->maxNs
                  << " ns)" << std::endl;
}

