#ifndef MEMSIM_API_HBM_IF_H
#define MEMSIM_API_HBM_IF_H

// Contract between a Home Agent and the DRAM behind it
// (docs/external_impl/05_memory_subsystem.md): one IDmc per DMC channel of the
// HHA (m_pDdrInf; HHA -> TDdrInt AXI -> LPSystemTop -> LPINTF -> DRAMSim).
// Asynchronous: `done` (may be empty) is called when a read's last data beat
// is back on the AXI R channel / a write is acknowledged on B.
#include "fabric/Kernel.h"
#include "fabric/Stats.h"
#include <cstdint>
#include <functional>
#include <string>

namespace memsim {

class IDmc {
  public:
    enum class Op { Read, Write };
    using Done = std::function<void(fabric::Tick)>;
    virtual ~IDmc() = default;
    virtual void issue(Op op, std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) = 0;
    virtual bool busy() const = 0;
};

// Counters of the HBM channels of one HA; groups follow
// log/HBMCLog/HBMC_*_state.txt (bandwidth, efficiency, commands).
struct HbmCounters {
    // AXI requests and DRAM bursts (BL8, 32B).
    std::int64_t rdReqs = 0, wrReqs = 0, rdBytes = 0, wrBytes = 0;
    // DFI cycles with a data burst on the bus / with work in the channel.
    std::int64_t dataCycles = 0, activeCycles = 0;
    // Bursts by row state when their column command issues (hit: row already
    // open for an earlier burst; miss: needed an ACT of a closed bank;
    // conflict: needed a PRE + ACT), and commands.
    std::int64_t rowHit = 0, rowMiss = 0, rowConflict = 0;
    std::int64_t act = 0, pre = 0, rd = 0, wr = 0, ref = 0;
    // Pressure.
    std::int64_t rdQueuePeak = 0, wrQueuePeak = 0, axiStallCycles = 0, wrDrains = 0, wrForward = 0;
    // TDM channel wake-ups (pi_tdm.ini) and the DMC cycles requests waited for them.
    std::int64_t tdmWakeups = 0, tdmWakeStallCycles = 0;
    // issue() to done.
    fabric::Accum readLatencyNs, writeLatencyNs;

    void merge(const HbmCounters &o) {
        auto acc = [](fabric::Accum &a, const fabric::Accum &b) {
            if (!b.n) return;
            a.n += b.n;
            a.sum += b.sum;
            if (b.min < a.min) a.min = b.min;
            if (b.max > a.max) a.max = b.max;
        };
        auto peak = [](std::int64_t &a, std::int64_t b) {
            if (b > a) a = b;
        };
        rdReqs += o.rdReqs;
        wrReqs += o.wrReqs;
        rdBytes += o.rdBytes;
        wrBytes += o.wrBytes;
        dataCycles += o.dataCycles;
        activeCycles += o.activeCycles;
        rowHit += o.rowHit;
        rowMiss += o.rowMiss;
        rowConflict += o.rowConflict;
        act += o.act;
        pre += o.pre;
        rd += o.rd;
        wr += o.wr;
        ref += o.ref;
        peak(rdQueuePeak, o.rdQueuePeak);
        peak(wrQueuePeak, o.wrQueuePeak);
        axiStallCycles += o.axiStallCycles;
        wrDrains += o.wrDrains;
        wrForward += o.wrForward;
        tdmWakeups += o.tdmWakeups;
        tdmWakeStallCycles += o.tdmWakeStallCycles;
        acc(readLatencyNs, o.readLatencyNs);
        acc(writeLatencyNs, o.writeLatencyNs);
    }

    void write(fabric::Stats &s, const std::string &p) const {
        auto d = [](std::int64_t v) { return static_cast<double>(v); };
        s.set(p + "RdReqs", d(rdReqs));
        s.set(p + "WrReqs", d(wrReqs));
        s.set(p + "RdBytes", d(rdBytes));
        s.set(p + "WrBytes", d(wrBytes));
        s.set(p + "DataCycles", d(dataCycles));
        s.set(p + "ActiveCycles", d(activeCycles));
        s.set(p + "Efficiency", activeCycles ? d(dataCycles) / d(activeCycles) : 0.0);
        s.set(p + "RowHit", d(rowHit));
        s.set(p + "RowMiss", d(rowMiss));
        s.set(p + "RowConflict", d(rowConflict));
        s.set(p + "Act", d(act));
        s.set(p + "Pre", d(pre));
        s.set(p + "Rd", d(rd));
        s.set(p + "Wr", d(wr));
        s.set(p + "Ref", d(ref));
        s.set(p + "RdQueuePeak", d(rdQueuePeak));
        s.set(p + "WrQueuePeak", d(wrQueuePeak));
        s.set(p + "AxiStallCycles", d(axiStallCycles));
        s.set(p + "WrDrains", d(wrDrains));
        s.set(p + "WrForward", d(wrForward));
        s.set(p + "TdmWakeups", d(tdmWakeups));
        s.set(p + "TdmWakeStallCycles", d(tdmWakeStallCycles));
        s.set(p + "ReadLatencyCount", d(readLatencyNs.n));
        s.set(p + "AvgReadLatencyNs", readLatencyNs.avg());
        s.set(p + "MaxReadLatencyNs", readLatencyNs.n ? readLatencyNs.max : 0.0);
        s.set(p + "WriteLatencyCount", d(writeLatencyNs.n));
        s.set(p + "AvgWriteLatencyNs", writeLatencyNs.avg());
        s.set(p + "MaxWriteLatencyNs", writeLatencyNs.n ? writeLatencyNs.max : 0.0);
    }
};

} // namespace memsim

#endif
