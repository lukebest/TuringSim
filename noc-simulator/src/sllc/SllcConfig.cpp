#include "sllc/SllcConfig.h"
#include "Utils.h"
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <stdexcept>

namespace sllc {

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

using Setter = std::function<void(SllcConfig &, const std::string &, const std::string &)>;

std::map<std::string, Setter> setters() {
    std::map<std::string, Setter> m;
    auto i = [](int SllcConfig::*f) {
        return [f](SllcConfig &c, const std::string &v, const std::string &x) { c.*f = toInt(v, x); };
    };
    auto b = [](bool SllcConfig::*f) {
        return [f](SllcConfig &c, const std::string &v, const std::string &x) { c.*f = toBool(v, x); };
    };
    m["sllc_phy_clk_GHz"] = [](SllcConfig &c, const std::string &v, const std::string &x) {
        c.phyGhz = toDouble(v, x);
    };
    m["dat_flit_bytes"] = i(&SllcConfig::datFlitBytes);
    m["sllc_to_sioe_delay"] = i(&SllcConfig::sllcToSioeDelay);
    m["sllc_cross_sio_delay"] = i(&SllcConfig::sllcCrossSioDelay);
    m["sioe_to_sllc_delay"] = i(&SllcConfig::sioeToSllcDelay);
    m["sync_lat"] = i(&SllcConfig::syncLat);
    m["ring2sllc_delay"] = i(&SllcConfig::ring2sllcDelay);
    m["sllc2ring_delay"] = i(&SllcConfig::sllc2ringDelay);
    m["sioe_sync_lat"] = i(&SllcConfig::sioeSyncLat);
    m["decoder_delay"] = i(&SllcConfig::decoderDelay);
    m["tx_buf_delay"] = i(&SllcConfig::txBufDelay);
    m["tx_pld_bits"] = i(&SllcConfig::txPldBits);
    m["lane_cnt"] = i(&SllcConfig::laneCnt);
    m["tx_pld_dat_mix_enable"] = b(&SllcConfig::txPldDatMixEnable);
    m["tx_pld_pack_mode"] = i(&SllcConfig::txPldPackMode);
    m["sub_channel_cnt"] = [](SllcConfig &c, const std::string &v, const std::string &x) {
        std::stringstream ss(v);
        std::string item;
        int n = 0;
        while (std::getline(ss, item, ',')) {
            if (n == kChannelCount) throw std::runtime_error(x + ": sub_channel_cnt needs 4 values");
            c.subChannels[n++] = toInt(utils::trim(item), x);
        }
        if (n != kChannelCount) throw std::runtime_error(x + ": sub_channel_cnt needs 4 values");
    };
    for (int ch = 0; ch < kChannelCount; ch++) {
        const std::string n = kChanKey[ch];
        auto per = [ch](PerChannel SllcConfig::*f) {
            return [f, ch](SllcConfig &c, const std::string &v, const std::string &x) { (c.*f)[ch] = toInt(v, x); };
        };
        m["rx_" + n + "_buffer_size"] = per(&SllcConfig::rxBuf);
        m["tx_" + n + "_buffer_size"] = per(&SllcConfig::txBuf);
        m["remote_credit_" + n] = per(&SllcConfig::remoteCredit);
        m["flit_bits_" + n] = per(&SllcConfig::flitBits);
        m["max_flits_per_cycle_" + n] = per(&SllcConfig::maxFlitsPerCycle);
    }
    return m;
}

} // namespace

SllcConfig SllcConfig::load(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open SLLC config " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    return parse(ss.str(), path);
}

SllcConfig SllcConfig::parse(const std::string &text, const std::string &origin) {
    static const auto table = setters();
    SllcConfig c;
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
        if (it == table.end()) throw std::runtime_error(ctx + ": unknown SLLC key '" + key + "'");
        it->second(c, value, ctx);
    }
    c.validate(origin);
    return c;
}

void SllcConfig::validate(const std::string &origin) const {
    auto fail = [&](const std::string &m) { throw std::runtime_error(origin + ": " + m); };
    if (!(phyGhz > 0)) fail("sllc_phy_clk_GHz must be positive");
    if (datFlitBytes < 1) fail("dat_flit_bytes must be >= 1");
    if (sllcToSioeDelay < 0) fail("sllc_to_sioe_delay must be >= 0");
    if (sllcCrossSioDelay < 0) fail("sllc_cross_sio_delay must be >= 0");
    if (sioeToSllcDelay < 0) fail("sioe_to_sllc_delay must be >= 0");
    if (syncLat < 0) fail("sync_lat must be >= 0");
    if (ring2sllcDelay < 0) fail("ring2sllc_delay must be >= 0");
    if (sllc2ringDelay < 0) fail("sllc2ring_delay must be >= 0");
    if (sioeSyncLat < 0) fail("sioe_sync_lat must be >= 0");
    if (decoderDelay < 0) fail("decoder_delay must be >= 0");
    if (txBufDelay < 0) fail("tx_buf_delay must be >= 0");
    if (txPldBits < 1) fail("tx_pld_bits must be >= 1");
    if (laneCnt < 1) fail("lane_cnt must be >= 1");
    if (txPldPackMode < 0 || txPldPackMode > 3) fail("tx_pld_pack_mode must be 0, 1, 2 or 3");
    for (int ch = 0; ch < kChannelCount; ch++) {
        const std::string n = kChanKey[ch];
        if (subChannels[ch] < 1 || subChannels[ch] > 4) fail("sub_channel_cnt values must be 1..4");
        if (rxBuf[ch] < 1) fail("rx_" + n + "_buffer_size must be >= 1");
        if (txBuf[ch] < 1) fail("tx_" + n + "_buffer_size must be >= 1");
        if (remoteCredit[ch] < 1) fail("remote_credit_" + n + " must be >= 1");
        if (flitBits[ch] < 1 || flitBits[ch] > txPldBits)
            fail("flit_bits_" + n + " must be in 1..tx_pld_bits");
        if (maxFlitsPerCycle[ch] < 0) fail("max_flits_per_cycle_" + n + " must be >= 0");
    }
}

} // namespace sllc
