#ifndef MEMSIM_API_L2_BUFFER_IF_H
#define MEMSIM_API_L2_BUFFER_IF_H

// Contract between a Home Agent and its L2 data store (L2Buffer over the HHA
// direct link, docs/external_impl/07_l2buffer.md). The HHA decides hit /
// miss / fill / eviction (its tag directory); the L2Buffer only moves data:
//   read  = HHA SNP_ONCE  -> bank read  -> CompData back to the HHA
//   write = HHA write DAT -> merge      -> bank write -> wr rsp to the HHA
// Asynchronous: `done` (may be empty) is called at the time the last data
// flit / the write response reaches the HHA.
#include "fabric/Kernel.h"
#include "fabric/Stats.h"
#include <cstdint>
#include <functional>
#include <string>

namespace memsim {

class IL2Buffer {
  public:
    using Done = std::function<void(fabric::Tick)>;
    virtual ~IL2Buffer() = default;
    virtual void read(std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) = 0;
    virtual void write(std::uint64_t addr, std::uint32_t bytes, fabric::Tick now, Done done) = 0;
    virtual bool busy() const = 0;
};

// Counters of one L2Buffer; groups follow log/L2Log/L2Buf_*_state.txt.
struct L2BufferCounters {
    // CHI traffic with the HHA.
    std::int64_t rxSnp = 0, rxDatFlits = 0, txDatFlits = 0, txWrRsp = 0;
    std::int64_t rdBytes = 0, wrBytes = 0;
    // Bank scheduling (one command per bank_log_size unit).
    std::int64_t rdBankSucc = 0, wrBankSucc = 0, rdBankDispatchFail = 0, wrBankDispatchFail = 0;
    std::int64_t corrHit = 0, merges = 0;
    // Back pressure: *Full count blocked moves, *NoCredit cycles the HHA
    // had a flit but no credit.
    std::int64_t snpFifoFull = 0, rxDatBufFull = 0, txnFull = 0, mergeFull = 0;
    std::int64_t txDatBufFull = 0, txRspBufFull = 0;
    std::int64_t snpNoCreditCycles = 0, datNoCreditCycles = 0;
    std::int64_t txnPeak = 0, mergePeak = 0, rxDatPeak = 0, pipePeak = 0;
    // HHA call to `done`.
    fabric::Accum readLatencyNs, writeLatencyNs;

    void merge(const L2BufferCounters &o) {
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
        rxSnp += o.rxSnp;
        rxDatFlits += o.rxDatFlits;
        txDatFlits += o.txDatFlits;
        txWrRsp += o.txWrRsp;
        rdBytes += o.rdBytes;
        wrBytes += o.wrBytes;
        rdBankSucc += o.rdBankSucc;
        wrBankSucc += o.wrBankSucc;
        rdBankDispatchFail += o.rdBankDispatchFail;
        wrBankDispatchFail += o.wrBankDispatchFail;
        corrHit += o.corrHit;
        merges += o.merges;
        snpFifoFull += o.snpFifoFull;
        rxDatBufFull += o.rxDatBufFull;
        txnFull += o.txnFull;
        mergeFull += o.mergeFull;
        txDatBufFull += o.txDatBufFull;
        txRspBufFull += o.txRspBufFull;
        snpNoCreditCycles += o.snpNoCreditCycles;
        datNoCreditCycles += o.datNoCreditCycles;
        peak(txnPeak, o.txnPeak);
        peak(mergePeak, o.mergePeak);
        peak(rxDatPeak, o.rxDatPeak);
        peak(pipePeak, o.pipePeak);
        acc(readLatencyNs, o.readLatencyNs);
        acc(writeLatencyNs, o.writeLatencyNs);
    }

    void write(fabric::Stats &s, const std::string &p) const {
        auto d = [](std::int64_t v) { return static_cast<double>(v); };
        s.set(p + "RxSnp", d(rxSnp));
        s.set(p + "RxDatFlits", d(rxDatFlits));
        s.set(p + "TxDatFlits", d(txDatFlits));
        s.set(p + "TxWrRsp", d(txWrRsp));
        s.set(p + "RdBytes", d(rdBytes));
        s.set(p + "WrBytes", d(wrBytes));
        s.set(p + "RdBankSucc", d(rdBankSucc));
        s.set(p + "WrBankSucc", d(wrBankSucc));
        s.set(p + "RdBankDispatchFail", d(rdBankDispatchFail));
        s.set(p + "WrBankDispatchFail", d(wrBankDispatchFail));
        s.set(p + "CorrHit", d(corrHit));
        s.set(p + "Merges", d(merges));
        s.set(p + "SnpFifoFull", d(snpFifoFull));
        s.set(p + "RxDatBufFull", d(rxDatBufFull));
        s.set(p + "TxnFull", d(txnFull));
        s.set(p + "MergeFull", d(mergeFull));
        s.set(p + "TxDatBufFull", d(txDatBufFull));
        s.set(p + "TxRspBufFull", d(txRspBufFull));
        s.set(p + "SnpNoCreditCycles", d(snpNoCreditCycles));
        s.set(p + "DatNoCreditCycles", d(datNoCreditCycles));
        s.set(p + "TxnPeak", d(txnPeak));
        s.set(p + "MergePeak", d(mergePeak));
        s.set(p + "RxDatPeak", d(rxDatPeak));
        s.set(p + "PipePeak", d(pipePeak));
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
