#ifndef DIO3D_DIO3D_H
#define DIO3D_DIO3D_H

#include "coresim/srcfc/SrcfcDfw.h"
#include "dio3d/Dio3dConfig.h"
#include "dio3d/Dio3dPerfCnt.h"
#include "fabric/DieLink.h"
#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace dio3d {

// 3DIO (reference T3Dio, non-xbar mode): CHI bridge between a TOP die and a
// BOTTOM die. Every port has, per (channel, sub-channel), an rx buffer that
// receives from its NoC peer under credits, a pipe and a tx buffer that sends
// to its NoC peer under the peer's credits. Flits go from the rx buffer of
// one side into the pipe of the selected port on the other side.
//
// Per link clock, in this fixed order (reference work_phase):
//   recvChiFlit, tick, sendChiFlit, sendChiCredit, getCbusyStatus,
//   rx2pipe, pipe2tx, periodicPerfPrint
// so a flit spends rx latency + trans latency + 1 cycles inside.
class Dio3d : public fabric::DieLink, public fabric::Clocked {
  public:
    static constexpr int kMaxSub = 4;

    // srcPorts on the TOP side, tgtPorts on the BOTTOM side.
    Dio3d(std::string name, const Dio3dConfig &cfg, int srcPorts, int tgtPorts);
    ~Dio3d() override;

    // DieLink
    const std::string &name() const override { return name_; }
    int portCount() const override { return static_cast<int>(ports_.size()); }
    int srcPorts() const override { return srcPorts_; }
    fabric::LinkPort &port(int i) override;
    void elaborate(fabric::SimKernel &k) override;
    bool idle() const override { return held_ == 0 && pendingCredits_ == 0; }
    int transitCycles(Channel ch) const override { return cfg_.transitCycles(ch); }
    double ghz() const override { return cfg_.ghz; }
    void collectStats(fabric::Stats &s) const override;
    void resetStats() override {
        perf_ = Dio3dPerfCnt(static_cast<int>(ports_.size()));
        dfwLvHist_.fill(0);
        dfwOwedMax_ = 0;
    }
    void setDfwParams(const srcfc_dfw::Params &p) {
        dfwParams_ = p;
        dfwMon_.reset();
        dfwLvHist_.fill(0);
        dfwOwedMax_ = 0;
    }
    using BottomPortSelect = std::function<int(const fabric::Transaction &txn, int numTargets)>;
    void setBottomPortSelect(BottomPortSelect fn) { bottomPortSelect_ = std::move(fn); }
    std::string detailHeader() const override { return Dio3dPerfCnt::header(); }
    void writeDetail(std::ostream &out) const override;

    // Clocked
    void evaluate(fabric::Cycle cycle) override;

    const Dio3dConfig &config() const { return cfg_; }
    Side side(int port) const { return port < srcPorts_ ? Top : Bottom; }
    // Ports a flit received on `port` may leave through.
    const std::vector<int> &targets(int port) const { return targets_[port]; }
    int occupancy(int port, Channel ch, int sub, Buf b) const;

  private:
    class Port;
    struct Entry {
        fabric::LinkFlit f;
        fabric::Cycle ready = 0; // first cycle the next stage may take it
        fabric::Cycle recv = 0;
        int out = -1;
    };
    using Fifo = std::deque<Entry>;

    std::string name_;
    Dio3dConfig cfg_;
    int srcPorts_;
    std::vector<std::unique_ptr<Port>> ports_;
    std::vector<std::vector<int>> targets_;
    std::vector<std::vector<int>> inputs_; // ports whose flits may leave through this one
    std::vector<Side> sides_;
    fabric::SimKernel *kernel_ = nullptr;
    fabric::ClockDomain domain_;
    fabric::Cycle cycle_ = 0;
    std::int64_t held_ = 0;           // flits between send() and sendChiFlit
    std::int64_t pendingCredits_ = 0; // freed rx slots not yet returned
    std::array<int, kChannelCount> poolUsed_{};
    // getCbusyStatus results per port
    struct Levels {
        int rxRsp = 0, rxDat = 0, txReq = 0, txDat = 0;
    };
    std::vector<Levels> levels_;
    Dio3dPerfCnt perf_;
    srcfc_dfw::Params dfwParams_{};
    srcfc_dfw::DioMonitor dfwMon_{};
    std::array<std::uint64_t, 4> dfwLvHist_{};
    std::uint32_t dfwOwedMax_ = 0;
    BottomPortSelect bottomPortSelect_;

    void recvChiFlit();
    void sendChiFlit();
    void sendChiCredit();
    void getCbusyStatus();
    void rx2pipe();
    void pipe2tx();
    void periodicPerfPrint();
    int portSelect(int in, const fabric::LinkFlit &f);
    int cbusyFor(int in, Channel ch) const;
    friend class Port;
};

} // namespace dio3d

#endif
