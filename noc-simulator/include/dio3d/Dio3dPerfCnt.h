#ifndef DIO3D_PERF_CNT_H
#define DIO3D_PERF_CNT_H

#include "dio3d/Dio3dConfig.h"
#include "fabric/Stats.h"
#include "fabric/Time.h"
#include <array>
#include <ostream>
#include <string>
#include <vector>

namespace dio3d {

enum Buf { RxBuf = 0, PipeBuf = 1, TxBuf = 2 };

// Performance counters of one 3DIO instance (reference T3DioPerfCnt): per
// port and channel the rx / pipe / tx buffer occupancy and the flit counts,
// cumulative and per p_perf_interval sample (log/3DioLog/*_stats.txt).
class Dio3dPerfCnt {
  public:
    explicit Dio3dPerfCnt(int ports);

    void onRecv(int port, Channel ch);
    void onSend(int port, Channel ch, std::uint32_t bytes, fabric::Cycle transit);
    void onCbusy(int level) { cbusy_[level]++; }
    void onTxBlocked() { txBlocked_++; }
    void onPool(Channel ch, int used);
    void peak(int port, Channel ch, Buf b, int occupancy);

    // Occupancy of (port, ch) summed over sub-channels, one value per Buf.
    using Occupancy = std::array<int, 3>;
    void sample(fabric::Cycle cycle, int port, Channel ch, const Occupancy &occ);
    void closeInterval();

    void collect(fabric::Stats &s, const std::vector<Side> &sides) const;
    static std::string header();
    // Every sample, then one row for `endCycle` with the occupancy in `now`.
    void write(std::ostream &out, const std::string &link, const std::vector<Side> &sides, fabric::Cycle endCycle,
               const std::vector<std::array<Occupancy, kChannelCount>> &now) const;

  private:
    struct Chan {
        std::uint64_t flitsIn = 0, flitsOut = 0, datBytes = 0;
        std::uint64_t intervalStart = 0; // flitsOut at the last sample
        std::uint64_t transitSum = 0;
        fabric::Cycle transitMax = 0;
        std::array<int, 3> peak{{0, 0, 0}};
    };
    struct Row {
        fabric::Cycle cycle;
        int port;
        int ch;
        Occupancy occ;
        std::uint64_t interval, total;
    };
    std::vector<std::array<Chan, kChannelCount>> chan_;
    std::array<int, kChannelCount> poolPeak_{};
    std::array<std::uint64_t, 4> cbusy_{};
    std::uint64_t txBlocked_ = 0;
    std::vector<Row> rows_;
};

} // namespace dio3d

#endif
