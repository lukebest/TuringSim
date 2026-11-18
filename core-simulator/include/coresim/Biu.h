#ifndef CORESIM_BIU_H
#define CORESIM_BIU_H

#include "coresim/CoreConfig.h"
#include "coresim/Pipeline.h"
#include "coresim/api/CoreNodeIf.h"
#include "fabric/NocPort.h"
#include <array>
#include <deque>
#include <functional>
#include <unordered_map>

namespace coresim {

// Read-outstanding limit driven by the cbusy the fabric stamps on responses
// (BIF_REV_LIMIT). Every `cbusyWindow` core cycles the largest cbusy seen in
// the window selects one of four waterlines; with cbusyMostEn the limit
// moves towards it by at most cbusyMostStep[level] per window. Windows are
// rolled lazily on use, so an idle core schedules no events.
class CbusyThrottle {
  public:
    CbusyThrottle(const CoreConfig &cfg, fabric::Tick corePeriod, CoreCounters &ctr);
    void observe(int cbusy, fabric::Tick now);
    int limit(fabric::Tick now);

  private:
    void roll(fabric::Tick now);
    const CoreConfig &cfg_;
    CoreCounters &ctr_;
    fabric::Tick winLen_;
    fabric::Tick winEnd_;
    int winMax_ = 0;
    int cur_;
};

// Bus interface unit: turns MemOps into CHI transactions on the core's two
// ports and enforces every core-side limit (the TLM port adapters queue
// without bound). Reads: ReadNoSnp -> CompData. Writes/atomics: REQ ->
// DBIDResp -> NCBWrData -> Comp (AtomicLoad: -> CompData).
class Biu {
  public:
    using Submit = std::function<void(fabric::TxnPtr, std::size_t portIdx)>;
    using Done = std::function<void(const MemOp &, fabric::Tick now)>;

    Biu(const CoreConfig &cfg, const AddressMap &amap, fabric::Tick corePeriod, CoreCounters &ctr);
    // chanPorts[c] = (adapter index, port info) of bus channel c.
    void bind(std::array<std::pair<std::size_t, const fabric::PortInfo *>, 2> chanPorts, Submit submit, Done done);

    void pushRead(const MemOp &op) { readQ_.push_back(op); }
    bool canAcceptWrite() const { return stbUsed_ < cfg_.stbDepth; }
    // Writes enter the store buffer and are requested right away.
    void pushWrite(const MemOp &op, fabric::Tick now);
    // Issue queued reads while the outstanding limits allow.
    void issueReads(fabric::Tick now);
    void onResponse(const fabric::TxnPtr &t, fabric::Tick now);
    bool busy() const { return !readQ_.empty() || !inflight_.empty(); }

  private:
    struct Inflight {
        MemOp op;
        std::size_t chan;
        fabric::GlobalPortId target;
        fabric::Tick created;
        int units;
        std::shared_ptr<void> info;
    };
    std::size_t channelOf(std::uint64_t addr) const { return (addr / cfg_.rdBursts.front()) & 1; }
    fabric::TxnPtr request(std::uint64_t tag, const Inflight &f, std::uint16_t opcode) const;

    const CoreConfig &cfg_;
    const AddressMap &amap_;
    CoreCounters &ctr_;
    CbusyThrottle throttle_;
    std::array<std::pair<std::size_t, const fabric::PortInfo *>, 2> chan_{};
    Submit submit_;
    Done done_;
    std::deque<MemOp> readQ_;
    std::unordered_map<std::uint64_t, Inflight> inflight_;
    std::uint64_t nextTag_ = 1; // core-local, so tag % subs spreads over sub-channels
    int readOstd64B_ = 0, readsInFlight_ = 0, stbUsed_ = 0;
};

} // namespace coresim

#endif
