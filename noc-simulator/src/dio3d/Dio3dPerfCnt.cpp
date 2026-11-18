#include "dio3d/Dio3dPerfCnt.h"
#include <algorithm>

namespace dio3d {

namespace {

const char *sideName(Side s) { return s == Top ? "top" : "bot"; }

// Stats keys are shared by every 3DIO of a fabric: counters add up, peaks
// keep the maximum.
void maxInto(fabric::Stats &s, const std::string &key, double v) {
    if (!s.has(key) || s.get(key) < v) s.set(key, v);
}

} // namespace

Dio3dPerfCnt::Dio3dPerfCnt(int ports) : chan_(ports) {}

void Dio3dPerfCnt::onRecv(int port, Channel ch) { chan_[port][fabric::idx(ch)].flitsIn++; }

void Dio3dPerfCnt::onSend(int port, Channel ch, std::uint32_t bytes, fabric::Cycle transit) {
    Chan &c = chan_[port][fabric::idx(ch)];
    c.flitsOut++;
    c.datBytes += bytes;
    c.transitSum += static_cast<std::uint64_t>(transit);
    c.transitMax = std::max(c.transitMax, transit);
}

void Dio3dPerfCnt::onPool(Channel ch, int used) {
    poolPeak_[fabric::idx(ch)] = std::max(poolPeak_[fabric::idx(ch)], used);
}

void Dio3dPerfCnt::peak(int port, Channel ch, Buf b, int occ) {
    int &p = chan_[port][fabric::idx(ch)].peak[b];
    p = std::max(p, occ);
}

void Dio3dPerfCnt::sample(fabric::Cycle cycle, int port, Channel ch, const Occupancy &occ) {
    const Chan &c = chan_[port][fabric::idx(ch)];
    rows_.push_back({cycle, port, fabric::idx(ch), occ, c.flitsOut - c.intervalStart, c.flitsOut});
}

void Dio3dPerfCnt::closeInterval() {
    for (auto &port : chan_)
        for (auto &c : port) c.intervalStart = c.flitsOut;
}

void Dio3dPerfCnt::collect(fabric::Stats &s, const std::vector<Side> &sides) const {
    s.add("dio3dInstances", 1);
    std::uint64_t bytes = 0;
    for (int ch = 0; ch < kChannelCount; ch++) {
        const std::string n = fabric::channelName(static_cast<Channel>(ch));
        std::uint64_t in = 0, out = 0, sum = 0;
        fabric::Cycle mx = 0;
        for (const auto &port : chan_) {
            in += port[ch].flitsIn;
            out += port[ch].flitsOut;
            sum += port[ch].transitSum;
            mx = std::max(mx, port[ch].transitMax);
            bytes += port[ch].datBytes;
        }
        s.add("dio3dFlitsIn_" + n, static_cast<double>(in));
        s.add("dio3dFlitsOut_" + n, static_cast<double>(out));
        s.add("dio3dTransitCyclesSum_" + n, static_cast<double>(sum));
        const double total = s.get("dio3dFlitsOut_" + n);
        s.set("averageDio3dTransitCycles_" + n, total > 0 ? s.get("dio3dTransitCyclesSum_" + n) / total : 0.0);
        maxInto(s, "maxDio3dTransitCycles_" + n, static_cast<double>(mx));
        maxInto(s, "dio3dPoolPeak_" + n, poolPeak_[ch]);
    }
    s.add("dio3dDatBytes", static_cast<double>(bytes));
    static const char *const bufName[3] = {"Rx", "Pipe", "Tx"};
    for (std::size_t p = 0; p < chan_.size(); p++)
        for (int b = 0; b < 3; b++) {
            int mx = 0;
            for (const Chan &c : chan_[p]) mx = std::max(mx, c.peak[b]);
            maxInto(s, std::string("dio3d") + (sides[p] == Top ? "Top" : "Bot") + bufName[b] + "Peak", mx);
        }
    s.add("dio3dCbusyMarks", static_cast<double>(cbusy_[1] + cbusy_[2] + cbusy_[3]));
    for (int l = 1; l <= 3; l++) s.add("dio3dCbusyLevel" + std::to_string(l), static_cast<double>(cbusy_[l]));
    s.add("dio3dTxBlockedCycles", static_cast<double>(txBlocked_));
}

std::string Dio3dPerfCnt::header() {
    return "link,port,side,channel,cycle,rxBuf,pipeBuf,txBuf,flitsInterval,flitsTotal,rxPeak,pipePeak,txPeak";
}

void Dio3dPerfCnt::write(std::ostream &out, const std::string &link, const std::vector<Side> &sides,
                         fabric::Cycle endCycle, const std::vector<std::array<Occupancy, kChannelCount>> &now) const {
    auto row = [&](fabric::Cycle cyc, int p, int ch, const Occupancy &o, std::uint64_t iv, std::uint64_t tot) {
        const Chan &c = chan_[p][ch];
        out << link << ',' << p << ',' << sideName(sides[p]) << ',' << fabric::channelName(static_cast<Channel>(ch))
            << ',' << cyc << ',' << o[RxBuf] << ',' << o[PipeBuf] << ',' << o[TxBuf] << ',' << iv << ',' << tot << ','
            << c.peak[RxBuf] << ',' << c.peak[PipeBuf] << ',' << c.peak[TxBuf] << '\n';
    };
    for (const Row &r : rows_) row(r.cycle, r.port, r.ch, r.occ, r.interval, r.total);
    for (std::size_t p = 0; p < chan_.size(); p++)
        for (int ch = 0; ch < kChannelCount; ch++) {
            const Chan &c = chan_[p][ch];
            row(endCycle, static_cast<int>(p), ch, now[p][ch], c.flitsOut - c.intervalStart, c.flitsOut);
        }
}

} // namespace dio3d
