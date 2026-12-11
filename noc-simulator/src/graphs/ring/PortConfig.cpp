#include "graphs/ring/PortConfig.h"
#include "Utils.h"
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace ring {

namespace {

std::string stripComment(const std::string &line) {
    bool inStr = false;
    for (std::size_t i = 0; i < line.size(); i++) {
        if (line[i] == '"') inStr = !inStr;
        if (line[i] == '#' && !inStr) return line.substr(0, i);
    }
    return line;
}

bool toBool(const std::string &v, const std::string &ctx) {
    if (v == "true") return true;
    if (v == "false") return false;
    throw std::runtime_error(ctx + ": expected bool, got '" + v + "'");
}

long long toInt(const std::string &v, const std::string &ctx) {
    try {
        std::size_t pos = 0;
        long long x = std::stoll(v, &pos, 0);
        if (pos != v.size()) throw std::invalid_argument(v);
        return x;
    } catch (const std::exception &) {
        throw std::runtime_error(ctx + ": expected integer, got '" + v + "'");
    }
}

double toDouble(const std::string &v, const std::string &ctx) {
    try {
        std::size_t pos = 0;
        double x = std::stod(v, &pos);
        if (pos != v.size()) throw std::invalid_argument(v);
        return x;
    } catch (const std::exception &) {
        throw std::runtime_error(ctx + ": expected number, got '" + v + "'");
    }
}

} // namespace

TomlDoc TomlDoc::parseFile(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open())
        throw std::runtime_error("cannot open TOML file " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    return parseString(ss.str(), path);
}

TomlDoc TomlDoc::parseString(const std::string &text, const std::string &origin) {
    TomlDoc doc;
    std::istringstream in(text);
    std::string line, section;
    bool skipping = false; // inside an array-of-tables block
    int lineNo = 0;
    doc.data_[""];
    while (std::getline(in, line)) {
        lineNo++;
        line = utils::trim(stripComment(line));
        if (line.empty()) continue;
        if (line.rfind("[[", 0) == 0) {
            skipping = true;
            continue;
        }
        if (line[0] == '[') {
            auto end = line.find(']');
            if (end == std::string::npos)
                throw std::runtime_error(origin + ":" + std::to_string(lineNo) + ": bad section header");
            section = utils::trim(line.substr(1, end - 1));
            doc.data_[section];
            skipping = false;
            continue;
        }
        if (skipping) continue;
        auto eq = line.find('=');
        if (eq == std::string::npos)
            throw std::runtime_error(origin + ":" + std::to_string(lineNo) + ": expected key = value");
        std::string key = utils::trim(line.substr(0, eq));
        std::string val = utils::trim(line.substr(eq + 1));
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"')
            val = val.substr(1, val.size() - 2);
        doc.data_[section][key] = val;
    }
    return doc;
}

const std::map<std::string, std::string> *TomlDoc::section(const std::string &name) const {
    auto it = data_.find(name);
    return it == data_.end() ? nullptr : &it->second;
}

std::vector<std::string> TomlDoc::sections() const {
    std::vector<std::string> out;
    for (auto &kv : data_) out.push_back(kv.first);
    return out;
}

namespace {

// Keys that exist in the reference model but are not used by this engine.
// They are accepted as long as they keep a value with no behavioural effect.
const std::set<std::string> kInertKeys = {
    "crdReadyTime", "ni2DeviceBufSize", "itagPolicy", "itagMaxTags", "itagAgeBoost",
    "itagWindow", "itagThrMin", "itagUarch", "l1SwapExitByInBuffer", "l1SwapInBufferTh",
    "ejectCbusyThHeavy", "ejectCbusyThMiddle", "ejectCbusyThLight",
    "ejectCbusyReqToRspInject", "ejectCbusyReqToDatInject",
    "ejectCbusyDatToDatEject", "ejectCbusyDatToRspInject", "ejectCbusyRspToRspEject",
};

void applySection(PortParams &p, const std::map<std::string, std::string> &sec,
                  const std::string &ctx) {
    for (const auto &kv : sec) {
        const std::string &k = kv.first;
        const std::string &v = kv.second;
        const std::string c = ctx + " key '" + k + "'";
        auto B = [&](bool &dst) { dst = toBool(v, c); };
        auto I = [&](int &dst) { dst = static_cast<int>(toInt(v, c)); };
        auto D = [&](double &dst) { dst = toDouble(v, c); };
        if (k == "insertAfterRemoval") B(p.insertAfterRemoval);
        else if (k == "directConnect") B(p.directConnect);
        else if (k == "shareBufferEn") B(p.shareBufferEn);
        else if (k == "singleSplitEn") B(p.singleSplitEn);
        else if (k == "doubleSplitEn") B(p.doubleSplitEn);
        else if (k == "inputheadBypass") B(p.inputheadBypass);
        else if (k == "shareBufferDepth") I(p.shareBufferDepth);
        else if (k == "splitBufferDepth") I(p.splitBufferDepth);
        else if (k == "maxSplitNum") I(p.maxSplitNum);
        else if (k == "inLatency") I(p.inLatency);
        else if (k == "crdReadyTime") I(p.crdReadyTime);
        else if (k == "broadcastSplitEn") B(p.broadcastSplitEn);
        else if (k == "outputBufferDepth") I(p.outBufDepth);
        else if (k == "outLatency") I(p.outLatency);
        else if (k == "itagThreshold") I(p.itagThreshold);
        else if (k == "adaptRouteFlag") B(p.adaptRouteFlag);
        else if (k == "adaptThreshold") D(p.adaptThreshold);
        else if (k == "adaptBridgeThreshold") D(p.adaptBridgeThreshold);
        else if (k == "dualRingRouteFlag") B(p.dualRingRouteFlag);
        else if (k == "dualRingLowCrd") I(p.dualRingLowCrd);
        else if (k == "dualRingHighCrd") I(p.dualRingHighCrd);
        else if (k == "dualRingRRFlag") B(p.dualRingRRFlag);
        else if (k == "busyDirectionEn") B(p.busyDirectionEn);
        else if (k == "busyDirection") I(p.busyDirection);
        else if (k == "busyDirectionTh") I(p.busyDirectionTh);
        else if (k == "ha_special_routing") B(p.haSpecialRouting);
        else if (k == "sllc_special_routing") B(p.sllcSpecialRouting);
        else if (k == "inputHighwayRedirectEn") B(p.inputHighwayRedirectEn);
        else if (k == "l1SwapEn") B(p.l1SwapEn);
        else if (k == "l1SwapDirection") I(p.l1SwapDirection);
        else if (k == "l1SwapEnterByIngress") B(p.l1SwapEnterByIngress);
        else if (k == "l1SwapExitByIngress") B(p.l1SwapExitByIngress);
        else if (k == "l1SwapIngressTh") I(p.l1SwapIngressTh);
        else if (k == "l1SwapEnterByOutBuffer") B(p.l1SwapEnterByOutBuffer);
        else if (k == "l1SwapOutBufferThHigh") I(p.l1SwapOutBufferThHigh);
        else if (k == "l1SwapOutBufferThLow") I(p.l1SwapOutBufferThLow);
        else if (k == "l2SwapEn") B(p.l2SwapEn);
        else if (k == "l2SwapEnterByIngress") B(p.l2SwapEnterByIngress);
        else if (k == "l2SwapEnterByEgress") B(p.l2SwapEnterByEgress);
        else if (k == "l2SwapInOutTh") I(p.l2SwapInOutTh);
        else if (k == "l2SwapDuration") I(p.l2SwapDuration);
        else if (k == "ejectCbusyEn") B(p.ejectCbusyEn);
        else if (k == "ejectCbusyWindowSize") I(p.ejectCbusyWindowSize);
        else if (k == "bufCbusyEn") B(p.bufCbusyEn);
        else if (k == "bufCbusyThd1") D(p.bufCbusyThd1);
        else if (k == "bufCbusyThd2") D(p.bufCbusyThd2);
        else if (k == "bufCbusyThd3") D(p.bufCbusyThd3);
        else if (kInertKeys.count(k)) continue;
        else if (k == "ubDynRouting" || k == "splitBufMixEn") {
            if (toBool(v, c))
                throw std::runtime_error(c + ": feature not supported by this ring engine");
        } else if (k == "ubDynRoutingWinSize" || k == "ubDynRoutingFailTh" ||
                   k == "splitBufMixCrdTh" || k == "splitBufMixOccuTh") {
            continue; // only meaningful with the (rejected) enable flags above
        } else {
            throw std::runtime_error(c + ": unknown port configuration key");
        }
    }
}

} // namespace

PortConfig PortConfig::load(const std::string &path) {
    return fromToml(TomlDoc::parseFile(path), path);
}

PortConfig PortConfig::fromToml(const TomlDoc &doc, const std::string &origin) {
    static const char *chName[] = {"req", "rsp", "snp", "dat"};
    PortConfig cfg;
    cfg.origin_ = origin;
    for (const auto &s : doc.sections()) {
        if (s.empty() || s == "common" || s == "req" || s == "rsp" || s == "snp" || s == "dat")
            continue;
        throw std::runtime_error(origin + ": unknown section [" + s + "]");
    }
    for (int c = 0; c < kChannelCount; c++) {
        PortParams p;
        if (auto *sec = doc.section("")) applySection(p, *sec, origin + " []");
        if (auto *sec = doc.section("common")) applySection(p, *sec, origin + " [common]");
        if (auto *sec = doc.section(chName[c])) applySection(p, *sec, origin + " [" + chName[c] + "]");
        cfg.ch_[c] = p;
    }
    cfg.validate();
    return cfg;
}

void PortConfig::validate() const {
    for (int c = 0; c < kChannelCount; c++) {
        const PortParams &p = ch_[c];
        const std::string ctx = origin_ + " channel " + fabric::channelName(static_cast<Channel>(c));
        if (p.singleSplitEn && p.doubleSplitEn)
            throw std::runtime_error(ctx + ": singleSplitEn and doubleSplitEn are exclusive");
        if (p.maxSplitNum < 1 || p.maxSplitNum > 2)
            throw std::runtime_error(ctx + ": maxSplitNum must be 1 or 2");
        // With one entry the merge round robin (reference updateMerge) flips
        // its direction every idle cycle; on an even-latency ring a lone
        // flit then always returns on the refused parity and never ejects.
        if (p.outBufDepth < 2)
            throw std::runtime_error(ctx + ": outputBufferDepth must be >= 2 (depth 1 can livelock the merge round robin)");
        if (p.shareBufferEn && p.shareBufferDepth < 1)
            throw std::runtime_error(ctx + ": shareBufferEn needs shareBufferDepth >= 1");
        if (!p.shareBufferEn && (p.singleSplitEn || p.doubleSplitEn) && p.splitBufferDepth < 1)
            throw std::runtime_error(ctx + ": split buffer needs splitBufferDepth >= 1");
        if (p.l1SwapEn) {
            if (!p.insertAfterRemoval)
                throw std::runtime_error(ctx + ": l1SwapEn requires insertAfterRemoval = true");
            if (p.maxSplitNum == 2 && p.l1SwapDirection != 2)
                throw std::runtime_error(ctx + ": maxSplitNum 2 requires l1SwapDirection 2");
            if (p.maxSplitNum < 2 && p.l1SwapDirection > 1)
                throw std::runtime_error(ctx + ": maxSplitNum 1 requires l1SwapDirection 0 or 1");
        }
    }
}

} // namespace ring
