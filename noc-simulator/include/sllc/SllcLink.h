#ifndef SLLC_LINK_H
#define SLLC_LINK_H

#include "fabric/DieLink.h"
#include "sllc/SllcConfig.h"
#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace sllc {

// Symmetric point-to-point D2D SLLC link (port 0 on side A, port 1 on side B).
// Each direction has:
//   - per-(channel, sub) rx buffer (depth rxBuf, granting credits to NoC peer)
//   - txPLD bit-budget packing per PHY cycle over laneCnt lanes (round-robin
//     across streams, optional DAT mixing, per-channel flit cap, capped by
//     remoteCredit per (channel, sub))
//   - fixed pipeline latency (sllcToSioe + crossSio + sioeToSllc + sync)
//   - per-(channel, sub) tx buffer delivering under remote LinkPeer credits
//
// Not modelled yet: D2D NIXbar, T3_SLLC encoding/compression, cbusy, srcfc_dfw.
class SllcLink : public fabric::DieLink, public fabric::Clocked {
  public:
    static constexpr int kMaxSub = 4;

    SllcLink(std::string name, const SllcConfig &cfg);
    ~SllcLink() override;

    // DieLink
    const std::string &name() const override { return name_; }
    int portCount() const override { return 2; }
    int srcPorts() const override { return 1; }
    fabric::LinkPort &port(int i) override;
    void elaborate(fabric::SimKernel &k) override;
    bool idle() const override { return held_ == 0 && pendingCredits_ == 0; }
    int transitCycles(Channel ch) const override { return cfg_.transitCycles(ch); }
    double ghz() const override { return cfg_.phyGhz; }
    void collectStats(fabric::Stats &s) const override;
    void resetStats() override;
    std::string detailHeader() const override;
    void writeDetail(std::ostream &out) const override;

    // Clocked
    void evaluate(fabric::Cycle cycle) override;

    const SllcConfig &config() const { return cfg_; }

  private:
    class Port;
    struct Entry {
        fabric::LinkFlit f;
        fabric::Cycle ready = 0;
        fabric::Cycle recv = 0;
    };
    using Fifo = std::deque<Entry>;

    struct Stream {
        int ch = 0;
        int sub = 0;
    };

    struct ChanStats {
        std::uint64_t flitsIn = 0, flitsOut = 0, datBytes = 0;
        std::uint64_t pldBitsUsed = 0;
        std::uint64_t transitSum = 0;
        fabric::Cycle transitMax = 0;
        int rxPeak = 0, pipePeak = 0, txPeak = 0;
    };

    std::string name_;
    SllcConfig cfg_;
    std::array<std::unique_ptr<Port>, 2> ports_;
    std::vector<Stream> streams_;
    std::vector<Stream> ctrlStreams_;
    std::vector<Stream> datStreams_;
    std::vector<Stream> reqSnpStreams_;
    std::vector<Stream> rspStreams_;
    fabric::SimKernel *kernel_ = nullptr;
    fabric::ClockDomain domain_;
    fabric::Cycle cycle_ = 0;
    fabric::Cycle statsStartCycle_ = 0;
    std::int64_t held_ = 0;
    std::int64_t pendingCredits_ = 0;

    std::array<std::array<ChanStats, kChannelCount>, 2> stats_{};
    std::uint64_t txBlocked_ = 0;

    void recvChiFlit();
    void pipe2tx();
    void sendChiFlit();
    void sendChiCredit();
    void rx2pipe();
    friend class Port;
};

} // namespace sllc

#endif
