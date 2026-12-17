#ifndef MEMSIM_API_COC_NODE_IF_H
#define MEMSIM_API_COC_NODE_IF_H

// Contract between a COC (coalesce buffer) model and the NoC simulator.
//
// A COC is any fabric::Endpoint that also implements ICocNode. It sits on one
// TOP-die 3DIO link: its RING_PORTs are the link's TOP gateway bridges and its
// IO_PORT is the gateway's IO port (system.cfg `link ... io=<port>`). It takes
// the transit traffic of its ring ports (PortSink::takesTransit), terminates
// the requests of the cores and re-issues them towards the home with its IO
// port as source. Transactions are the CHI-lite messages of
// endpoints/Protocol.h; requests must carry an endpoints::ReqInfo with `addr`.
//
// The NoC side only uses the headers in memsim/api/, so another COC model can
// replace this one by providing a CMake target `memsim` with the same api/
// headers (see MEMSIM_DIR in noc-simulator/CMakeLists.txt).
#include "fabric/Endpoint.h"
#include "fabric/Stats.h"
#include "memsim/api/Interleave.h"
#include "memsim/api/MemParams.h"
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace memsim {

constexpr int kCocIfVersion = 1;

// Counters every COC model reports (summed over COCs by the driver). Names
// follow the coalesce_*_perf.txt groups of the reference model.
struct CocCounters {
    // Requests from the cores (ring side) and their sizes in bytes.
    std::int64_t readsIn = 0, writesIn = 0, atomicsIn = 0;
    std::int64_t readBytesIn = 0, writeBytesIn = 0;
    std::map<std::int64_t, std::int64_t> readSizes, writeSizes;
    // Requests towards the home (IO side).
    std::int64_t readsOut = 0, writesOut = 0, atomicsOut = 0;
    std::int64_t readBytesOut = 0, writeBytesOut = 0;
    // Transactions per channel (REQ, RSP, SNP, DAT) on each side.
    std::array<std::int64_t, 4> ringRx{}, ringTx{}, ioRx{}, ioTx{};
    // Pipeline outcome of each request: merged into an entry, hit an entry it
    // could not join (parked until that entry retires), or a new entry.
    std::int64_t coalesceSucc = 0, coalesceFail = 0, nonCoalesce = 0;
    std::int64_t tagHit = 0;
    std::int64_t bypassSchdFull = 0, bypassLockFull = 0;
    std::int64_t reschedules = 0, lockFullCancels = 0;
    // Resource pressure.
    std::int64_t schdBufFull = 0, lockTableFull = 0, txReqBufFull = 0;
    std::int64_t schdBufPeak = 0, lockTablePeak = 0, txReqBufPeak = 0, bypassFifoPeak = 0;
    std::int64_t rateLimitStallCycles = 0, ioStallCycles = 0;
    // Buffer occupancy at the moment of the last state change (diagnostic for
    // a coalesce buffer that stops making progress with work outstanding).
    std::int64_t endSchd = 0, endLock = 0, endTxReq = 0, endBypass = 0;
    std::int64_t endWaitTx = 0, endLockWaiters = 0, lastActiveCycle = 0;
    // At the last state change: how many cycles until the tx head may leave,
    // the limiter accumulator, and whether the IO port refused.
    std::int64_t endTxReadyIn = 0, endSchdReadyIn = 0, endLimiterLevel = 0, endCanIssue = 0;
    // Time from request arrival to the last upstream response, per request.
    fabric::Accum readResidencyNs, writeResidencyNs;

    void merge(const CocCounters &o) {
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
        readBytesIn += o.readBytesIn;
        writeBytesIn += o.writeBytesIn;
        for (const auto &kv : o.readSizes) readSizes[kv.first] += kv.second;
        for (const auto &kv : o.writeSizes) writeSizes[kv.first] += kv.second;
        readsOut += o.readsOut;
        writesOut += o.writesOut;
        atomicsOut += o.atomicsOut;
        readBytesOut += o.readBytesOut;
        writeBytesOut += o.writeBytesOut;
        for (int c = 0; c < 4; c++) {
            ringRx[c] += o.ringRx[c];
            ringTx[c] += o.ringTx[c];
            ioRx[c] += o.ioRx[c];
            ioTx[c] += o.ioTx[c];
        }
        coalesceSucc += o.coalesceSucc;
        coalesceFail += o.coalesceFail;
        nonCoalesce += o.nonCoalesce;
        tagHit += o.tagHit;
        bypassSchdFull += o.bypassSchdFull;
        bypassLockFull += o.bypassLockFull;
        reschedules += o.reschedules;
        lockFullCancels += o.lockFullCancels;
        schdBufFull += o.schdBufFull;
        lockTableFull += o.lockTableFull;
        txReqBufFull += o.txReqBufFull;
        peak(schdBufPeak, o.schdBufPeak);
        peak(lockTablePeak, o.lockTablePeak);
        peak(txReqBufPeak, o.txReqBufPeak);
        peak(bypassFifoPeak, o.bypassFifoPeak);
        rateLimitStallCycles += o.rateLimitStallCycles;
        ioStallCycles += o.ioStallCycles;
        endSchd += o.endSchd;
        endLock += o.endLock;
        endTxReq += o.endTxReq;
        endBypass += o.endBypass;
        endWaitTx += o.endWaitTx;
        endLockWaiters += o.endLockWaiters;
        peak(lastActiveCycle, o.lastActiveCycle);
        peak(endTxReadyIn, o.endTxReadyIn);
        peak(endSchdReadyIn, o.endSchdReadyIn);
        peak(endLimiterLevel, o.endLimiterLevel);
        peak(endCanIssue, o.endCanIssue);
        acc(readResidencyNs, o.readResidencyNs);
        acc(writeResidencyNs, o.writeResidencyNs);
    }

    void write(fabric::Stats &s, const std::string &p) const {
        auto d = [](std::int64_t v) { return static_cast<double>(v); };
        static const char *ch[] = {"Req", "Rsp", "Snp", "Dat"};
        s.set(p + "ReadsIn", d(readsIn));
        s.set(p + "WritesIn", d(writesIn));
        s.set(p + "AtomicsIn", d(atomicsIn));
        s.set(p + "ReadBytesIn", d(readBytesIn));
        s.set(p + "WriteBytesIn", d(writeBytesIn));
        s.histogram(p + "ReadSizeHistogram", readSizes);
        s.histogram(p + "WriteSizeHistogram", writeSizes);
        s.set(p + "ReadsOut", d(readsOut));
        s.set(p + "WritesOut", d(writesOut));
        s.set(p + "AtomicsOut", d(atomicsOut));
        s.set(p + "ReadBytesOut", d(readBytesOut));
        s.set(p + "WriteBytesOut", d(writeBytesOut));
        for (int c = 0; c < 4; c++) {
            s.set(p + "RingRx" + ch[c], d(ringRx[c]));
            s.set(p + "RingTx" + ch[c], d(ringTx[c]));
            s.set(p + "IoRx" + ch[c], d(ioRx[c]));
            s.set(p + "IoTx" + ch[c], d(ioTx[c]));
        }
        s.set(p + "CoalesceSucc", d(coalesceSucc));
        s.set(p + "CoalesceFail", d(coalesceFail));
        s.set(p + "NonCoalesce", d(nonCoalesce));
        s.set(p + "TagHit", d(tagHit));
        s.set(p + "BypassSchdFull", d(bypassSchdFull));
        s.set(p + "BypassLockFull", d(bypassLockFull));
        s.set(p + "Reschedules", d(reschedules));
        s.set(p + "LockFullCancels", d(lockFullCancels));
        s.set(p + "SchdBufFull", d(schdBufFull));
        s.set(p + "LockTableFull", d(lockTableFull));
        s.set(p + "TxReqBufFull", d(txReqBufFull));
        s.set(p + "SchdBufPeak", d(schdBufPeak));
        s.set(p + "LockTablePeak", d(lockTablePeak));
        s.set(p + "TxReqBufPeak", d(txReqBufPeak));
        s.set(p + "BypassFifoPeak", d(bypassFifoPeak));
        s.set(p + "RateLimitStallCycles", d(rateLimitStallCycles));
        s.set(p + "IoStallCycles", d(ioStallCycles));
        s.set(p + "EndSchd", d(endSchd));
        s.set(p + "EndLock", d(endLock));
        s.set(p + "EndTxReq", d(endTxReq));
        s.set(p + "EndBypass", d(endBypass));
        s.set(p + "EndWaitTx", d(endWaitTx));
        s.set(p + "EndLockWaiters", d(endLockWaiters));
        s.set(p + "LastActiveCycle", d(lastActiveCycle));
        s.set(p + "EndTxReadyIn", d(endTxReadyIn));
        s.set(p + "EndSchdReadyIn", d(endSchdReadyIn));
        s.set(p + "EndLimiterLevel", d(endLimiterLevel));
        s.set(p + "EndCanIssue", d(endCanIssue));
        s.set(p + "ReadResidencyCount", d(readResidencyNs.n));
        s.set(p + "AvgReadResidencyNs", readResidencyNs.avg());
        s.set(p + "MaxReadResidencyNs", readResidencyNs.n ? readResidencyNs.max : 0.0);
        s.set(p + "WriteResidencyCount", d(writeResidencyNs.n));
        s.set(p + "AvgWriteResidencyNs", writeResidencyNs.avg());
        s.set(p + "MaxWriteResidencyNs", writeResidencyNs.n ? writeResidencyNs.max : 0.0);
    }
};

class ICocNode {
  public:
    virtual ~ICocNode() = default;
    virtual std::uint32_t cocId() const = 0;
    virtual const CocCounters &counters() const = 0;
    virtual void resetCounters() {}
    virtual void collectStats(fabric::Stats &s, const std::string &prefix) const { counters().write(s, prefix); }
    virtual void setDfwEnabled(bool) {}
    virtual std::uint64_t dfwL15BeatsMarked() const { return 0; }
    // Stamp the lock-table occupancy level (0..3) on every upstream response
    // instead of the downstream dfwLevel. t1 < t2 < t3 are percents of capacity.
    virtual void setDfwLockLevel(bool, int, int, int) {}
    // Upstream responses stamped at each level since the last reset.
    virtual std::uint64_t dfwLockLevelCount(int) const { return 0; }
    using ProxyRouterFn = std::function<fabric::GlobalPortId(const fabric::GlobalPortId &home)>;
    virtual void setProxyRouter(int /*localBottomDie*/, ProxyRouterFn /*fn*/) {}
};

// Creates COC `cocId`. Binding order: first its RING_PORTs (at least one, all
// on the same die), then its IO_PORT last. `*out` receives the ICocNode view
// of the same object. With `intlv` the pipe lane of a request is the DAW's
// cobLocalPipeId (docs/external_impl/08_interleaving.md 3.9, p_pipe_interleave_mode
// 0); without it the address bits above the interleave granule. Throws
// std::runtime_error on invalid parameters.
std::unique_ptr<fabric::Endpoint> createCocNode(const MemParams &params, std::uint32_t cocId, ICocNode **out,
                                                std::shared_ptr<const Interleaver> intlv = nullptr, int topDie = -1);

} // namespace memsim

#endif
