#ifndef MEMSIM_API_HA_NODE_IF_H
#define MEMSIM_API_HA_NODE_IF_H

// Contract between a Home Agent (HHA) model and the NoC simulator.
//
// An HA is any fabric::Endpoint that also implements IHaNode. It is bound to
// one HA ring port of AI_BOTTOM_DIE (role memory) and serves the CHI-lite
// transactions of endpoints/Protocol.h (ReadNoSnp, WriteNoSnp, AtomicStore,
// AtomicLoad + NCBWrData); requests must carry an endpoints::ReqInfo with
// `addr`. The HHA's L2Buffer is not a ring node: the HA owns it through its
// direct link (IL2Buffer, memsim/api/L2BufferIf.h), so it binds no NoC port.
//
// The NoC side only uses the headers in memsim/api/, so another HA model can
// replace this one through the same factory.
#include "fabric/Endpoint.h"
#include "fabric/Stats.h"
#include "memsim/api/HbmIf.h"
#include "memsim/api/Interleave.h"
#include "memsim/api/L2BufferIf.h"
#include "memsim/api/MemParams.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace memsim {

constexpr int kHaIfVersion = 1;

// Counters every HA model reports (summed over HAs by the driver). Groups
// follow log/HALog/HA_*_state.txt of the reference model.
struct HaCounters {
    // Requests and their payload bytes.
    std::int64_t readsIn = 0, writesIn = 0, atomicsIn = 0;
    std::int64_t readBytes = 0, writeBytes = 0;
    // CHI transactions per channel (REQ, RSP, SNP, DAT).
    std::array<std::int64_t, 4> chiRx{}, chiTx{};
    // L2 tag (a request hits when all its sectors are valid).
    std::int64_t tagHit = 0, tagMiss = 0, evictions = 0, dirtyWritebacks = 0;
    // Bytes the HHA moved to / from its L2Buffer (hits, fills, writes,
    // eviction reads) and DMC traffic; DMC busy time in DMC cycles.
    std::int64_t l2RdBytes = 0, l2WrBytes = 0;
    std::int64_t dmcRdBytes = 0, dmcWrBytes = 0, dmcBusyCycles = 0;
    // Resource pressure. *Full count the times a resource stopped progress;
    // rxFull counts refused REQ deliveries (NoC back-pressure).
    std::int64_t rxFull = 0, pqFull = 0, lockFull = 0, mergeFull = 0, lockConflicts = 0;
    std::int64_t pqPeak = 0, lockPeak = 0, mergePeak = 0;
    std::int64_t txDatLimitStallCycles = 0, retryManyTimeout = 0;
    // TX DAT buffer (p_tx_dat_buffer_depth) full: a read response waited for a DAT slot.
    std::int64_t txDatFull = 0;
    // Data buffer (p_datbuf_size) full: the only place a completed read stalls the pipeline.
    std::int64_t datBufFull = 0;
    // Request arrival to its last response leaving the HA.
    fabric::Accum readLatencyNs, writeLatencyNs;
    // The HHA's L2Buffer (l2_model=l2buffer) and HBM channels (dmc_model=hbm).
    L2BufferCounters l2b;
    HbmCounters hbm;

    void merge(const HaCounters &o) {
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
        readsIn += o.readsIn;
        writesIn += o.writesIn;
        atomicsIn += o.atomicsIn;
        readBytes += o.readBytes;
        writeBytes += o.writeBytes;
        for (int c = 0; c < 4; c++) {
            chiRx[c] += o.chiRx[c];
            chiTx[c] += o.chiTx[c];
        }
        tagHit += o.tagHit;
        tagMiss += o.tagMiss;
        evictions += o.evictions;
        dirtyWritebacks += o.dirtyWritebacks;
        l2RdBytes += o.l2RdBytes;
        l2WrBytes += o.l2WrBytes;
        dmcRdBytes += o.dmcRdBytes;
        dmcWrBytes += o.dmcWrBytes;
        dmcBusyCycles += o.dmcBusyCycles;
        rxFull += o.rxFull;
        pqFull += o.pqFull;
        lockFull += o.lockFull;
        mergeFull += o.mergeFull;
        lockConflicts += o.lockConflicts;
        peak(pqPeak, o.pqPeak);
        peak(lockPeak, o.lockPeak);
        peak(mergePeak, o.mergePeak);
        txDatLimitStallCycles += o.txDatLimitStallCycles;
        txDatFull += o.txDatFull;
        datBufFull += o.datBufFull;
        retryManyTimeout += o.retryManyTimeout;
        acc(readLatencyNs, o.readLatencyNs);
        acc(writeLatencyNs, o.writeLatencyNs);
        l2b.merge(o.l2b);
        hbm.merge(o.hbm);
    }

    void write(fabric::Stats &s, const std::string &p) const {
        auto d = [](std::int64_t v) { return static_cast<double>(v); };
        static const char *ch[] = {"Req", "Rsp", "Snp", "Dat"};
        s.set(p + "ReadsIn", d(readsIn));
        s.set(p + "WritesIn", d(writesIn));
        s.set(p + "AtomicsIn", d(atomicsIn));
        s.set(p + "ReadBytes", d(readBytes));
        s.set(p + "WriteBytes", d(writeBytes));
        for (int c = 0; c < 4; c++) {
            s.set(p + "ChiRx" + ch[c], d(chiRx[c]));
            s.set(p + "ChiTx" + ch[c], d(chiTx[c]));
        }
        s.set(p + "TagHit", d(tagHit));
        s.set(p + "TagMiss", d(tagMiss));
        s.set(p + "Evictions", d(evictions));
        s.set(p + "DirtyWritebacks", d(dirtyWritebacks));
        s.set(p + "L2RdBytes", d(l2RdBytes));
        s.set(p + "L2WrBytes", d(l2WrBytes));
        s.set(p + "DmcRdBytes", d(dmcRdBytes));
        s.set(p + "DmcWrBytes", d(dmcWrBytes));
        s.set(p + "DmcBusyCycles", d(dmcBusyCycles));
        s.set(p + "RxFull", d(rxFull));
        s.set(p + "PqFull", d(pqFull));
        s.set(p + "LockFull", d(lockFull));
        s.set(p + "MergeFull", d(mergeFull));
        s.set(p + "LockConflicts", d(lockConflicts));
        s.set(p + "PqPeak", d(pqPeak));
        s.set(p + "LockPeak", d(lockPeak));
        s.set(p + "MergePeak", d(mergePeak));
        s.set(p + "TxDatLimitStallCycles", d(txDatLimitStallCycles));
        s.set(p + "TxDatFull", d(txDatFull));
        s.set(p + "DatBufFull", d(datBufFull));
        s.set(p + "RetryManyTimeout", d(retryManyTimeout));
        s.set(p + "ReadLatencyCount", d(readLatencyNs.n));
        s.set(p + "AvgReadLatencyNs", readLatencyNs.avg());
        s.set(p + "MaxReadLatencyNs", readLatencyNs.n ? readLatencyNs.max : 0.0);
        s.set(p + "WriteLatencyCount", d(writeLatencyNs.n));
        s.set(p + "AvgWriteLatencyNs", writeLatencyNs.avg());
        s.set(p + "MaxWriteLatencyNs", writeLatencyNs.n ? writeLatencyNs.max : 0.0);
        l2b.write(s, p + "L2b");
        hbm.write(s, p + "Hbm");
    }
};

class IHaNode {
  public:
    virtual ~IHaNode() = default;
    virtual std::uint32_t haId() const = 0;
    virtual const HaCounters &counters() const = 0;
    virtual void resetCounters() {}
    virtual void collectStats(fabric::Stats &s, const std::string &prefix) const { counters().write(s, prefix); }
};

// Creates HA `haId`. Binding: exactly one HA ring port. `*out` receives the
// IHaNode view of the same object. With `intlv` (the simulation's shared
// Interleaver) the HA's pipe / DMC channel, L2 tag index, L2Buffer bank and
// DRAM bank all follow docs/external_impl/08_interleaving.md; without it each
// uses its own stand-alone hash. Throws std::runtime_error on invalid
// parameters.
std::unique_ptr<fabric::Endpoint> createHaNode(const MemParams &params, std::uint32_t haId, IHaNode **out,
                                               std::shared_ptr<const Interleaver> intlv = nullptr);

} // namespace memsim

#endif
