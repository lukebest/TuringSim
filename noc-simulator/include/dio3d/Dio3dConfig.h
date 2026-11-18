#ifndef DIO3D_CONFIG_H
#define DIO3D_CONFIG_H

#include "fabric/Transaction.h"
#include <array>
#include <string>

namespace dio3d {

using fabric::Channel;
using fabric::kChannelCount;

enum class PortSelect { Interleave, MaxCredit };
enum Side { Top = 0, Bottom = 1 };
using PerChannel = std::array<int, kChannelCount>; // REQ, RSP, SNP, DAT

// parameter_base/3Dio.cfg (reference T3DioConfig). Defaults are the values
// of the DV200 export (docs/external_impl/04_3dio.md 3.2).
// File format: one `key value` per line, `#` comments, booleans true/false.
struct Dio3dConfig {
    int instanceCount = 1; // p_3D_io_cnt; instances come from the system links
    double ghz = 2.5;
    bool perfLogEnable = true;
    int perfInterval = 2000;
    bool limitEnable = true;
    bool datFlitMergeEnable = false;
    // [side][ch]
    std::array<PerChannel, 2> rxBuf{{{{7, 7, 7, 7}}, {{12, 12, 12, 12}}}};
    std::array<PerChannel, 2> txBuf{{{{2, 2, 2, 2}}, {{2, 2, 2, 2}}}};
    PerChannel pipeSize{{6, 6, 6, 6}};
    PerChannel transLatency{{4, 5, 4, 5}};
    PerChannel rxTransLatency{{4, 4, 4, 4}};
    int resourcePoolSize = 2048;
    PortSelect tgtPortSelect = PortSelect::Interleave;
    PerChannel subChannels{{1, 2, 1, 2}};
    bool hasXbar = false;
    bool botRxBufRR = true;
    int maxCredit2Noc = 7;
    std::array<int, 3> cbusyRxThd{{4, 8, 12}}; // light, middle, heavy
    std::array<int, 3> cbusyTxThd{{3, 5, 7}};
    bool cbusyEn = true;
    bool cbusyDatRxBufToDat = true;

    static Dio3dConfig load(const std::string &path);
    static Dio3dConfig parse(const std::string &text, const std::string &origin);
    // Throws on values the model cannot run (and on the unsupported
    // xbar / DAT-merge modes).
    void validate(const std::string &origin) const;

    // Credits the port grants to its NoC peer per (ch, sub).
    int creditWindow(Side s, Channel ch) const;
    // Zero-load cycles from recvChiFlit to sendChiFlit.
    int transitCycles(Channel ch) const;
    // 0..3 from buffer occupancy.
    static int level(const std::array<int, 3> &thd, int occupancy);
};

} // namespace dio3d

#endif
