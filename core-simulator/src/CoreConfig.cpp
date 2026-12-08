#include "coresim/CoreConfig.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>

namespace coresim {

namespace {

const std::set<std::string> kKeys = {
    "core_ghz",      "frac",          "cycle_ratio",        "l1_buffers",          "l0ab_buffers",
    "l0c_buffers",   "mte1_bytes_per_cycle", "mte3_bytes_per_cycle", "vec_elems_per_cycle", "rd_burst",
    "wr_burst",      "read_ostd_64b", "rob_depth",          "stb_depth",           "task_ostd_num",
    "kick_latency",  "boot_probe_cycles", "boot_probe_addr", "interleave", "cbusy_en", "cbusy_update_win_num",
    "cbusy_rd_ostd_waterline", "cbusy_rd_ostd_most_en", "cbusy_ostd_most_step",
    "issue_interval_cycles", "overhead_cycles", "port_select", "top_use_snp_channel_for_req"};

int positiveInt(const CoreParams &p, const std::string &k, int def) {
    double v = p.num(k, def);
    if (v < 1 || v != std::floor(v)) throw std::runtime_error("core param '" + k + "' must be a positive integer");
    return static_cast<int>(v);
}

double positive(const CoreParams &p, const std::string &k, double def) {
    double v = p.num(k, def);
    if (!(v > 0)) throw std::runtime_error("core param '" + k + "' must be positive");
    return v;
}

bool flag(const CoreParams &p, const std::string &k, bool def) {
    double v = p.num(k, def ? 1 : 0);
    if (v != 0 && v != 1) throw std::runtime_error("core param '" + k + "' must be 0 or 1");
    return v == 1;
}

std::vector<std::uint32_t> bursts(const CoreParams &p, const std::string &k, const std::vector<std::uint32_t> &def) {
    std::vector<double> d(def.begin(), def.end());
    std::vector<std::uint32_t> out;
    for (double v : p.list(k, d)) {
        auto b = static_cast<std::uint32_t>(v);
        if (v != b || b < 1 || (b & (b - 1)) != 0)
            throw std::runtime_error("core param '" + k + "' entries must be powers of two");
        out.push_back(b);
    }
    if (out.empty()) throw std::runtime_error("core param '" + k + "' is empty");
    std::sort(out.rbegin(), out.rend());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::vector<int> fourInts(const CoreParams &p, const std::string &k, const std::vector<int> &def) {
    std::vector<double> d(def.begin(), def.end());
    std::vector<int> out;
    for (double v : p.list(k, d)) {
        if (v < 1 || v != std::floor(v)) throw std::runtime_error("core param '" + k + "' entries must be positive integers");
        out.push_back(static_cast<int>(v));
    }
    if (out.size() != 4) throw std::runtime_error("core param '" + k + "' needs exactly 4 entries (cbusy levels 0..3)");
    return out;
}

} // namespace

CoreConfig CoreConfig::from(const CoreParams &p) {
    for (const auto &kv : p.values())
        if (!kKeys.count(kv.first)) throw std::runtime_error("unknown core param '" + kv.first + "'");
    CoreConfig c;
    c.ghz = positive(p, "core_ghz", c.ghz);
    c.frac = static_cast<std::uint32_t>(positiveInt(p, "frac", c.frac));
    c.cycleRatio = static_cast<std::uint32_t>(positiveInt(p, "cycle_ratio", c.cycleRatio));
    c.l1Buffers = positiveInt(p, "l1_buffers", c.l1Buffers);
    c.l0abBuffers = positiveInt(p, "l0ab_buffers", c.l0abBuffers);
    c.l0cBuffers = positiveInt(p, "l0c_buffers", c.l0cBuffers);
    c.mte1BytesPerCycle = positive(p, "mte1_bytes_per_cycle", c.mte1BytesPerCycle);
    c.mte3BytesPerCycle = positive(p, "mte3_bytes_per_cycle", c.mte3BytesPerCycle);
    c.vecElemsPerCycle = positive(p, "vec_elems_per_cycle", c.vecElemsPerCycle);
    c.rdBursts = bursts(p, "rd_burst", c.rdBursts);
    c.wrBursts = bursts(p, "wr_burst", c.wrBursts);
    c.readOstd64B = positiveInt(p, "read_ostd_64b", c.readOstd64B);
    c.robDepth = positiveInt(p, "rob_depth", c.robDepth);
    c.stbDepth = positiveInt(p, "stb_depth", c.stbDepth);
    c.taskOstd = positiveInt(p, "task_ostd_num", c.taskOstd);
    c.kickLatency = positiveInt(p, "kick_latency", c.kickLatency);
    if (p.has("boot_probe_cycles")) {
        const double v = p.num("boot_probe_cycles", 0);
        if (v < 0 || v != std::floor(v))
            throw std::runtime_error("core param 'boot_probe_cycles' must be a non-negative integer");
        c.bootProbeCycles = static_cast<int>(v);
    }
    if (p.has("boot_probe_addr")) c.bootProbeAddr = parseUint(p.str("boot_probe_addr", "0"), "boot_probe_addr");
    c.interleave = static_cast<std::uint64_t>(positiveInt(p, "interleave", static_cast<int>(c.interleave)));
    c.cbusyEn = flag(p, "cbusy_en", c.cbusyEn);
    c.cbusyWindow = positiveInt(p, "cbusy_update_win_num", c.cbusyWindow);
    c.cbusyWaterline = fourInts(p, "cbusy_rd_ostd_waterline", c.cbusyWaterline);
    c.cbusyMostEn = flag(p, "cbusy_rd_ostd_most_en", c.cbusyMostEn);
    c.cbusyMostStep = fourInts(p, "cbusy_ostd_most_step", c.cbusyMostStep);
    if (p.has("issue_interval_cycles")) {
        const double v = p.num("issue_interval_cycles", 0);
        if (v < 0 || v != std::floor(v))
            throw std::runtime_error("core param 'issue_interval_cycles' must be a non-negative integer");
        c.issueIntervalCycles = static_cast<int>(v);
    }
    if (p.has("overhead_cycles")) {
        const double v = p.num("overhead_cycles", 0);
        if (v < 0 || v != std::floor(v))
            throw std::runtime_error("core param 'overhead_cycles' must be a non-negative integer");
        c.overheadCycles = static_cast<int>(v);
    }
    if (p.has("port_select")) {
        const std::string ps = p.str("port_select", "addr");
        if (ps == "addr") c.portSelect = CoreConfig::PortSelect::Addr;
        else if (ps == "rr") c.portSelect = CoreConfig::PortSelect::RR;
        else throw std::runtime_error("core param 'port_select' must be 'addr' or 'rr'");
    }
    if (static_cast<std::uint64_t>(c.readOstd64B) * 64 < c.rdBursts.front())
        throw std::runtime_error("core param 'read_ostd_64b' is smaller than one read burst");
    return c;
}

} // namespace coresim
