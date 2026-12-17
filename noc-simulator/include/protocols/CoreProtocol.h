#ifndef CORE_PROTOCOL_H
#define CORE_PROTOCOL_H

#include "coresim/api/CoreParams.h"
#include "coresim/api/TaskTable.h"
#include "coresim/srcfc/SrcfcDfw.h"
#include "fabric/Fabric.h"
#include "fabric/Stats.h"
#include "memsim/api/MemParams.h"
#include <map>
#include <string>

// Closed-loop core traffic: AI core models (coresim/api) on the requester
// ports run a task table; reads gate compute and compute gates writes, so NoC
// latency slows the workload down. MultiRing only (a core needs its two CA
// ports). Config line:
//   CoreProtocol key=value ...
// keys (defaults in brackets):
//   workload           task table file (coresim TaskTable format), required
//   corecfg []         core parameter file (key=value), optional
//   core.<key>=<v>     override one core parameter (e.g. core.l1_buffers=1)
//   cores [0]          use the first N cores (0 = all); other AIC ports get sinks
//   mem [tlm]          memory model: tlm | cycle | ha
//                      tlm / cycle: fixed latency, no bandwidth limit
//                      ha: Home Agent model (memsim/api/HaNodeIf.h) on every
//                      HA port, queues / lock table / L2 tag / DMC bandwidth (ha* stats)
//   memNs [50]         latency of the tlm / cycle memories (unused with mem=ha)
//   hacfg []           HA parameter file (key=value), optional (mem=ha)
//   ha.<key>=<v>       override one HA parameter (e.g. ha.p_lock_table_capacity=96)
//   perha [0]          1 = also write per-HA counters (ha<id>_...)
//   l2cfg []           L2Buffer parameter file (L2Buf.csv keys), optional (mem=ha)
//   l2b.<key>=<v>      override one L2Buffer parameter (e.g. l2b.bank_cnt=4)
//   intlv [daw]        address interleaving: daw = the shared DAW interleaver
//                      (memsim/api/Interleave.h: core -> HA, COC lanes, HA pipe /
//                      DMC, L2Buffer and DRAM banks; intlv* stats) | modulo
//                      (addr / interleave % HAs, nodes keep their own hashes)
//   dawcfg []          DAW parameter file (daw.cfg keys), optional (intlv=daw)
//   daw.<key>=<v>      override one DAW parameter (e.g. daw.hha_intlv_mode=3)
//   hbmcfg []          HBM parameter file (public.ini / hbm3_9600M.ini keys), optional (mem=ha)
//   hbm.<key>=<v>      override one HBM parameter (e.g. hbm.TDM_BYP=1)
//   maxNs [1e7]        simulated-time limit
//   mechanisms []      mechanism override
//   gateway [interleave] interleave | nearest
//   detail [0]         1 = write per-link load CSVs
//   percore [0]        1 = also write per-core counters (core<id>_...)
//   coc [off]          on = a COC model (memsim/api) on every link with an IO
//                      port: it takes the cores' traffic at the TOP gateway
//                      and re-issues it through the IO port (coc* stats)
//   coccfg []          COC parameter file (key=value), optional
//   coc.<key>=<v>      override one COC parameter (e.g. coc.p_lock_table_capacity=48)
//   percoc [0]         1 = also write per-COC counters (coc<id>_...)
struct CoreWorkloadSpec {
    std::map<std::string, std::string> kv;
    static CoreWorkloadSpec parse(const std::string &text);
    double num(const std::string &k, double def) const;
    std::string str(const std::string &k, const std::string &def) const;
    // Core parameters: corecfg file (if any) plus core.<key> overrides.
    coresim::CoreParams coreParams() const;
    bool cocEnabled() const;
    // COC parameters: coccfg file (if any) plus coc.<key> overrides.
    memsim::MemParams cocParams() const;
    bool haEnabled() const;
    // HA parameters: hacfg file (if any) plus ha.<key> overrides, with the
    // L2Buffer ones (l2cfg file, l2b.<key>) as l2b.<key> and the HBM ones
    // (hbmcfg file, hbm.<key>) as hbm.<key>.
    memsim::MemParams haParams() const;
    bool dawEnabled() const;
    // DAW parameters: dawcfg file (if any) plus daw.<key> overrides.
    memsim::MemParams dawParams() const;
    bool dfwEnabled() const;
    // srcfc_dfw parameters (v3 defaults when dfw=on) plus dfw.<key> overrides.
    srcfc_dfw::Params dfwParams(double coreGHz) const;
    // dfw.locksensor=1: the COC stamps its lock-table occupancy level on upstream
    // responses. dfw.lk1/lk2/lk3 are the three watermarks, in percents of capacity.
    bool lockSensor() const;
    int lockWatermark(int i) const;
    std::string tag() const;
};

struct CoreRunResult {
    fabric::Stats stats;
    bool drained = false;
};

// Runs `table` on an already constructed fabric. Requester ports are grouped
// into cores by (die, port >> 1); every group must have exactly two ports.
CoreRunResult runCoreWorkload(fabric::Fabric &fab, const CoreWorkloadSpec &spec, const coresim::TaskTable &table,
                              const coresim::CoreParams &params, const std::string &resultsDir,
                              const std::string &name);
// Same, loading the workload and core parameters named in the spec.
CoreRunResult runCoreWorkload(fabric::Fabric &fab, const CoreWorkloadSpec &spec, const std::string &resultsDir,
                              const std::string &name);

// Runs CoreProtocol on a multi-ring system file (main.cpp, MultiRing token).
void runMultiRingCoreExperiment(const std::string &systemPath, const CoreWorkloadSpec &spec, int repeat,
                                const std::string &resultsDir);

#endif
