#ifndef RING_MULTI_DIE_TOPOLOGY_H
#define RING_MULTI_DIE_TOPOLOGY_H

#include "dio3d/Dio3dConfig.h"
#include "fabric/NocPort.h"
#include "graphs/ring/MultiRing.h"
#include "sllc/SllcConfig.h"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ring {

struct DieDef {
    int id = -1;
    std::string name;     // e.g. "bottom", "top"
    std::string manyring; // resolved path
    double nocGHz = 1.0;
    int flitBytes = 64;   // DAT bytes per flit on this die
    bool topDie = false;  // cbusy level / leaf-tag owner selection
    std::shared_ptr<const MultiRing> mr; // shared between identical dies
};

enum class LinkKind { Dio3d, Sllc };

struct LinkDef {
    std::string name;
    LinkKind kind = LinkKind::Dio3d;
    std::array<int, 2> die{{-1, -1}};
    std::array<std::vector<std::uint32_t>, 2> ports; // gateway ports per side
    int topSide = -1; // index into die/ports of the TOP die (Dio3d only; -1 for Sllc)
    // Port id of the TOP gateway's IO port (COC IO_PORT); a node may bind
    // to it. Not a ring device of the TOP die (Dio3d only).
    std::optional<std::uint32_t> ioPort;
};

// Optional V-ring PG SLLC detour configuration (loaded via `detour <file>` in
// system.cfg; mirrors ESL bottom_daw.cfg detour keys).
struct DetourConfig {
    std::array<bool, kChannelCount> enabled{{false, false, false, false}};
    std::array<int, kChannelCount> ha2haPct{{0, 0, 0, 0}};
    std::array<int, kChannelCount> ha2topPct{{0, 0, 0, 0}};
    std::array<int, kChannelCount> io3dPct{{0, 0, 0, 0}};
    std::map<std::uint32_t, std::uint32_t> vringDetour3dioMap;
    // Model knob for the V-ring selection weight: every distinct V-ring in the candidate set
    // gets one extra WRR slot, which turns the live-SLLC 1:2 of a PG pair into 2:3
    // (40%/60%). Default on: the 150k ll17-rate reproducer runs 5.8% faster with it
    // (1718 vs 1823 ns) and Round 12's best ll17 used the same 2:3 ratio; set
    // `d2d_sllc_pg_vring_boost 0` in detour.cfg to fall back to the exact live-SLLC ratio.
    bool pgVringBoost = true;

    static DetourConfig load(const std::string &path);
};

// Device-side CHI port that runs slower than its die's NoC clock. Per port
// cycle every non-DAT (channel, sub) moves at most one flit. DAT is split by
// direction: txDatFlitsPerCycle write-data flits leave the device, and
// rxDatFlitsPerCycle read-return flits enter it. A CompData flit costs
// compDataFlitCost of the read-return budget.
struct DevicePortDef {
    double ghz = 0;
    int txDatFlitsPerCycle = 1; // write subchannel: NCBWrData flits per cycle
    int rxDatFlitsPerCycle = 1; // read subchannels: CompData flits per cycle
    int compDataFlitCost = 1;
};

// System description file (data/<system>/system.cfg):
//   die   <id> <name> <manyring.csv> <noc GHz> <flit bytes> <dv200|any> [top]
//   devport <DeviceKind name> <port GHz> <write DAT flits/cycle> <read DAT flits/cycle> [CompData flit cost]
//   link  <name> <dieA> <portA[,portA2..]> <dieB> <portB[,portB2..]> [io=<port>] [type=3dio|sllc]
//   3dio  <3Dio.cfg>           (optional, defaults = dio3d::Dio3dConfig)
//   sllc  <sllc_d2d.cfg>       (optional, defaults = sllc::SllcConfig)
//   role  <DeviceKind name> <requester|memory|forwarder|other>
//   mechanisms <spec>          (optional, see Mechanisms::apply)
// Paths are relative to the file. A 3DIO link joins a die flagged `top` and
// one that is not; an SLLC link joins two non-top dies via one D2D_SLLC port
// on each side.
class MultiDieTopology {
  public:
    static std::shared_ptr<MultiDieTopology> load(const std::string &path);

    std::string name;   // directory name, used in output names
    std::string origin;
    std::vector<DieDef> dies;
    std::vector<LinkDef> links;
    dio3d::Dio3dConfig dio3d;
    std::string dio3dPath; // empty = built-in defaults
    sllc::SllcConfig sllc;
    std::string sllcPath; // empty = built-in defaults
    DetourConfig detour;
    std::string detourPath; // empty = disabled
    std::map<std::string, fabric::Role> roles;
    std::map<std::string, DevicePortDef> devicePorts; // by DeviceKind name
    std::string mechanisms = "all";
    // Minimum DAT flit width (bytes) for NCBWrData on bottom dies (0 = use die flitBytes).
    // Default 128 preserves ESL trace alignment; 12top spec sets 0 (512-bit = 64 B).
    int bottomNcbwrFlitBytes = 128;

    const DieDef &die(int id) const;
    int dieIndex(int id) const;
    // Next die on the shortest die-to-die path (BFS over links).
    int nextHop(int from, int to) const;
    std::vector<int> linksBetween(int a, int b) const;

  private:
    std::vector<std::vector<int>> next_;
};

} // namespace ring

#endif
