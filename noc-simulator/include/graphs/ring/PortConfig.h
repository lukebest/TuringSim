#ifndef RING_PORT_CONFIG_H
#define RING_PORT_CONFIG_H

#include "graphs/ring/RingTypes.h"
#include <array>
#include <map>
#include <string>
#include <vector>

namespace ring {

// Minimal TOML reader: [section] headers, `key = value` with bool / int /
// float / "string" / [a, b, c] arrays, comments. Array-of-tables headers
// ([[x.y]]) are recognised and skipped (their keys are ignored).
class TomlDoc {
  public:
    static TomlDoc parseFile(const std::string &path);
    static TomlDoc parseString(const std::string &text, const std::string &origin = "<string>");
    // section "" holds keys before any header
    const std::map<std::string, std::string> *section(const std::string &name) const;
    std::vector<std::string> sections() const;

  private:
    std::map<std::string, std::map<std::string, std::string>> data_;
};

// Per-channel NI parameters (subset of TPortConfig used by the engine; all
// keys of the reference model are listed so unsupported ones can be
// detected and rejected instead of silently ignored).
struct PortParams {
    // inout
    bool insertAfterRemoval = false;
    bool directConnect = false;
    bool shareBufferEn = false;
    bool singleSplitEn = true;
    bool doubleSplitEn = false;
    bool inputheadBypass = false;
    int shareBufferDepth = 0;
    int splitBufferDepth = 5;
    int maxSplitNum = 1;
    int inLatency = 1;
    int crdReadyTime = 2;
    bool broadcastSplitEn = false;
    int outBufDepth = 6;
    int outLatency = 1;
    // i-tag
    int itagThreshold = 100;
    // routing
    bool adaptRouteFlag = false;
    double adaptThreshold = 1;
    double adaptBridgeThreshold = 0.8;
    bool dualRingRouteFlag = false;
    int dualRingLowCrd = 1;
    int dualRingHighCrd = 4;
    bool dualRingRRFlag = false;
    bool busyDirectionEn = false;
    int busyDirection = 0;
    int busyDirectionTh = 0;
    bool haSpecialRouting = false;
    bool sllcSpecialRouting = false;
    bool inputHighwayRedirectEn = false;
    // L1 swap
    bool l1SwapEn = false;
    int l1SwapDirection = 2;
    bool l1SwapEnterByIngress = false;
    bool l1SwapExitByIngress = false;
    int l1SwapIngressTh = 0;
    bool l1SwapEnterByOutBuffer = true;
    int l1SwapOutBufferThHigh = 0;
    int l1SwapOutBufferThLow = 0;
    // L2 swap
    bool l2SwapEn = false;
    bool l2SwapEnterByIngress = true;
    bool l2SwapEnterByEgress = false;
    int l2SwapInOutTh = 0;
    int l2SwapDuration = 42;
    // cbusy
    bool ejectCbusyEn = false;
    int ejectCbusyWindowSize = 64;
    bool bufCbusyEn = false;
    double bufCbusyThd1 = 1, bufCbusyThd2 = 1, bufCbusyThd3 = 1;
};

// A port_*.toml file resolved for all four channels ([common] overridden by
// [req]/[rsp]/[snp]/[dat]).
class PortConfig {
  public:
    static PortConfig load(const std::string &path);
    static PortConfig fromToml(const TomlDoc &doc, const std::string &origin);
    const PortParams &operator[](Channel ch) const { return ch_[fabric::idx(ch)]; }
    PortParams &operator[](Channel ch) { return ch_[fabric::idx(ch)]; }
    const std::string &origin() const { return origin_; }
    // Validates the constraints of the reference TPortConfig.
    void validate() const;

  private:
    std::array<PortParams, kChannelCount> ch_;
    std::string origin_;
};

} // namespace ring

#endif
