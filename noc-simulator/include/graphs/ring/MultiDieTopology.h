#ifndef RING_MULTI_DIE_TOPOLOGY_H
#define RING_MULTI_DIE_TOPOLOGY_H

#include "dio3d/Dio3dConfig.h"
#include "fabric/NocPort.h"
#include "graphs/ring/MultiRing.h"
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

struct LinkDef {
    std::string name;
    std::array<int, 2> die{{-1, -1}};
    std::array<std::vector<std::uint32_t>, 2> ports; // gateway ports per side
    int topSide = -1; // index into die/ports of the TOP die
    // Port id of the TOP gateway's IO port (COC IO_PORT); a node may bind
    // to it. Not a ring device of the TOP die.
    std::optional<std::uint32_t> ioPort;
};

// System description file (data/<system>/system.cfg):
//   die   <id> <name> <manyring.csv> <noc GHz> <flit bytes> <dv200|any> [top]
//   link  <name> <dieA> <portA[,portA2..]> <dieB> <portB[,portB2..]> [io=<port>]
//   3dio  <3Dio.cfg>           (optional, defaults = dio3d::Dio3dConfig)
//   role  <DeviceKind name> <requester|memory|forwarder|other>
//   mechanisms <spec>          (optional, see Mechanisms::apply)
// Paths are relative to the file. Every link is one 3DIO between a die
// flagged `top` and one that is not.
class MultiDieTopology {
  public:
    static std::shared_ptr<MultiDieTopology> load(const std::string &path);

    std::string name;   // directory name, used in output names
    std::string origin;
    std::vector<DieDef> dies;
    std::vector<LinkDef> links;
    dio3d::Dio3dConfig dio3d;
    std::string dio3dPath; // empty = built-in defaults
    std::map<std::string, fabric::Role> roles;
    std::string mechanisms = "all";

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
