#include "dio3d/Dio3dConfig.h"
#include "Utils.h"
#include <algorithm>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <stdexcept>

namespace dio3d {

namespace {

const char *const kChanKey[kChannelCount] = {"req", "rsp", "snp", "dat"};

int toInt(const std::string &v, const std::string &ctx) {
    try {
        std::size_t n = 0;
        int r = std::stoi(v, &n, 0);
        if (n != v.size()) throw std::invalid_argument(v);
        return r;
    } catch (const std::exception &) {
        throw std::runtime_error(ctx + ": expected an integer, got '" + v + "'");
    }
}

double toDouble(const std::string &v, const std::string &ctx) {
    try {
        std::size_t n = 0;
        double r = std::stod(v, &n);
        if (n != v.size()) throw std::invalid_argument(v);
        return r;
    } catch (const std::exception &) {
        throw std::runtime_error(ctx + ": expected a number, got '" + v + "'");
    }
}

bool toBool(const std::string &v, const std::string &ctx) {
    if (v == "true" || v == "1") return true;
    if (v == "false" || v == "0") return false;
    throw std::runtime_error(ctx + ": expected true or false, got '" + v + "'");
}

using Setter = std::function<void(Dio3dConfig &, const std::string &, const std::string &)>;

std::map<std::string, Setter> setters() {
    std::map<std::string, Setter> m;
    auto i = [](int Dio3dConfig::*f) {
        return [f](Dio3dConfig &c, const std::string &v, const std::string &x) { c.*f = toInt(v, x); };
    };
    auto b = [](bool Dio3dConfig::*f) {
        return [f](Dio3dConfig &c, const std::string &v, const std::string &x) { c.*f = toBool(v, x); };
    };
    m["p_3D_io_cnt"] = i(&Dio3dConfig::instanceCount);
    m["p_frequency"] = [](Dio3dConfig &c, const std::string &v, const std::string &x) { c.ghz = toDouble(v, x); };
    m["p_perf_log_enable"] = b(&Dio3dConfig::perfLogEnable);
    m["p_perf_interval"] = i(&Dio3dConfig::perfInterval);
    m["p_limit_enable"] = b(&Dio3dConfig::limitEnable);
    m["p_dat_flit_merge_enable"] = b(&Dio3dConfig::datFlitMergeEnable);
    m["p_resource_pool_size"] = i(&Dio3dConfig::resourcePoolSize);
    m["p_3dio_has_xbar"] = b(&Dio3dConfig::hasXbar);
    m["p_bot_rxbuf_rr"] = b(&Dio3dConfig::botRxBufRR);
    m["p_max_credit2NOC"] = i(&Dio3dConfig::maxCredit2Noc);
    m["p_cbusy_en"] = b(&Dio3dConfig::cbusyEn);
    m["p_cbusy_dat_rxbuf_to_dat"] = b(&Dio3dConfig::cbusyDatRxBufToDat);
    m["p_tgt_port_select_strategy"] = [](Dio3dConfig &c, const std::string &v, const std::string &x) {
        if (v == "INTERLEAVE") c.tgtPortSelect = PortSelect::Interleave;
        else if (v == "MAXCREDIT") c.tgtPortSelect = PortSelect::MaxCredit;
        else throw std::runtime_error(x + ": port select strategy must be INTERLEAVE or MAXCREDIT");
    };
    m["p_sub_channel_cnt"] = [](Dio3dConfig &c, const std::string &v, const std::string &x) {
        std::stringstream ss(v);
        std::string item;
        int n = 0;
        while (std::getline(ss, item, ',')) {
            if (n == kChannelCount) throw std::runtime_error(x + ": p_sub_channel_cnt needs 4 values");
            c.subChannels[n++] = toInt(utils::trim(item), x);
        }
        if (n != kChannelCount) throw std::runtime_error(x + ": p_sub_channel_cnt needs 4 values");
    };
    const char *const thdName[3] = {"light", "middle", "heavy"};
    for (int k = 0; k < 3; k++) {
        m[std::string("p_cbusy_thd_") + thdName[k]] = [k](Dio3dConfig &c, const std::string &v,
                                                          const std::string &x) { c.cbusyRxThd[k] = toInt(v, x); };
        m[std::string("p_cbusy_tx_thd_") + thdName[k]] = [k](Dio3dConfig &c, const std::string &v,
                                                             const std::string &x) { c.cbusyTxThd[k] = toInt(v, x); };
    }
    for (int ch = 0; ch < kChannelCount; ch++) {
        const std::string n = kChanKey[ch];
        auto per = [ch](PerChannel Dio3dConfig::*f) {
            return [f, ch](Dio3dConfig &c, const std::string &v, const std::string &x) { (c.*f)[ch] = toInt(v, x); };
        };
        auto side = [ch](std::array<PerChannel, 2> Dio3dConfig::*f, int s) {
            return [f, ch, s](Dio3dConfig &c, const std::string &v, const std::string &x) {
                (c.*f)[s][ch] = toInt(v, x);
            };
        };
        m["p_top_rx_" + n + "_buffer_size"] = side(&Dio3dConfig::rxBuf, Top);
        m["p_top_tx_" + n + "_buffer_size"] = side(&Dio3dConfig::txBuf, Top);
        m["p_bot_rx_" + n + "_buffer_size"] = side(&Dio3dConfig::rxBuf, Bottom);
        m["p_bot_tx_" + n + "_buffer_size"] = side(&Dio3dConfig::txBuf, Bottom);
        m["p_" + n + "_pipe_size"] = per(&Dio3dConfig::pipeSize);
        m["p_" + n + "_trans_latency"] = per(&Dio3dConfig::transLatency);
        m["p_rx_" + n + "_trans_latency"] = per(&Dio3dConfig::rxTransLatency);
    }
    return m;
}

} // namespace

Dio3dConfig Dio3dConfig::load(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open 3DIO config " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    return parse(ss.str(), path);
}

Dio3dConfig Dio3dConfig::parse(const std::string &text, const std::string &origin) {
    static const auto table = setters();
    Dio3dConfig c;
    std::istringstream in(text);
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        lineNo++;
        auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        std::istringstream ls(line);
        std::string key, value, extra;
        if (!(ls >> key)) continue;
        const std::string ctx = origin + ":" + std::to_string(lineNo);
        if (!(ls >> value) || (ls >> extra)) throw std::runtime_error(ctx + ": expected '<key> <value>'");
        auto it = table.find(key);
        if (it == table.end()) throw std::runtime_error(ctx + ": unknown 3DIO key '" + key + "'");
        it->second(c, value, ctx);
    }
    c.validate(origin);
    return c;
}

void Dio3dConfig::validate(const std::string &origin) const {
    auto fail = [&](const std::string &m) { throw std::runtime_error(origin + ": " + m); };
    if (instanceCount < 1) fail("p_3D_io_cnt must be >= 1");
    if (!(ghz > 0)) fail("p_frequency must be positive");
    if (perfInterval < 1) fail("p_perf_interval must be >= 1");
    if (hasXbar) fail("p_3dio_has_xbar true (crossbar mode) is not modelled");
    if (datFlitMergeEnable) fail("p_dat_flit_merge_enable true is not modelled");
    if (resourcePoolSize < 1) fail("p_resource_pool_size must be >= 1");
    if (maxCredit2Noc < 1) fail("p_max_credit2NOC must be >= 1");
    for (int ch = 0; ch < kChannelCount; ch++) {
        const std::string n = kChanKey[ch];
        for (int s = 0; s < 2; s++) {
            if (rxBuf[s][ch] < 1) fail(std::string("p_") + (s ? "bot" : "top") + "_rx_" + n + "_buffer_size must be >= 1");
            if (txBuf[s][ch] < 1) fail(std::string("p_") + (s ? "bot" : "top") + "_tx_" + n + "_buffer_size must be >= 1");
        }
        if (pipeSize[ch] < 1) fail("p_" + n + "_pipe_size must be >= 1");
        if (transLatency[ch] < 0) fail("p_" + n + "_trans_latency must be >= 0");
        if (rxTransLatency[ch] < 0) fail("p_rx_" + n + "_trans_latency must be >= 0");
        if (subChannels[ch] < 1 || subChannels[ch] > 4) fail("p_sub_channel_cnt values must be 1..4");
    }
    for (const auto *t : {&cbusyRxThd, &cbusyTxThd})
        if (!((*t)[0] <= (*t)[1] && (*t)[1] <= (*t)[2])) fail("cbusy thresholds must be light <= middle <= heavy");
}

int Dio3dConfig::creditWindow(Side s, Channel ch) const {
    const int rx = rxBuf[s][fabric::idx(ch)];
    return s == Bottom && limitEnable ? std::min(rx, maxCredit2Noc) : rx;
}

int Dio3dConfig::transitCycles(Channel ch) const {
    return rxTransLatency[fabric::idx(ch)] + transLatency[fabric::idx(ch)] + 1;
}

int Dio3dConfig::level(const std::array<int, 3> &thd, int occ) {
    if (occ >= thd[2]) return 3;
    if (occ >= thd[1]) return 2;
    if (occ >= thd[0]) return 1;
    return 0;
}

} // namespace dio3d
