#ifndef CORESIM_BIU_H
#define CORESIM_BIU_H

#include "coresim/CoreConfig.h"
#include "coresim/Pipeline.h"
#include "coresim/api/CoreNodeIf.h"
#include "coresim/srcfc/SrcfcDfw.h"
#include "fabric/NocPort.h"
#include <array>
#include <deque>
#include <list>
#include <unordered_map>
#include <vector>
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

    void pushRead(const MemOp &op, fabric::Tick now = 0);
    bool canAcceptWrite() const { return stbUsed_ < cfg_.stbDepth; }
    // Writes enter the store buffer; when dfw is off they are requested right away,
    // when dfw is on they queue for lookahead issue on the core clock.
    void pushWrite(const MemOp &op, fabric::Tick now);
    // Issue queued reads while the outstanding limits allow (non-dfw path).
    void issueReads(fabric::Tick now);
    bool canIssueReq(fabric::Tick now) const { return cfg_.issueIntervalCycles <= 0 || now >= nextIssueTick_; }
    fabric::Tick nextIssueTick() const { return nextIssueTick_; }
    bool hasReadyRead(fabric::Tick now) const;
    void onResponse(const fabric::TxnPtr &t, fabric::Tick now);
    bool busy() const { return !readQ_.empty() || !writeQ_.empty() || !inflight_.empty(); }

    // srcfc_dfw hooks (inactive unless configureDfw enables params.enabled).
    void configureDfw(const srcfc_dfw::Params &p, ICoreNode::LinkGroupFn linkGroupFn, std::uint32_t coreId = 0,
                      ICoreNode::LinkGroupFn laneGroupFn = {});
    bool dfwEnabled() const { return dfwParams_.enabled; }
    void dfwService(fabric::Tick now);
    // With source read combining on, defer issue to the end of one core pump so all
    // K-steps loaded at the same instant are in the queue before reads are paired.
    bool mergeDeferEnabled() const { return dfwParams_.enabled && dfwParams_.merge_max != 0; }
    void beginPumpDefer() { pumpDefer_ = true; }
    void endPumpDefer(fabric::Tick now);
    // Admit queued reads and writes now, without the per-cycle state machine. A tile's stores are
    // queued after the reads of the same step were already served, so the writes must be admitted
    // in that same step or the reads leave ahead of them.
    void dfwIssue(fabric::Tick now);
    void onWriteBeatAcceptedByPort() { pendingWriteBeatsSent_++; }
    // All stores of the current block have entered writeQ_: release a held home-group window.
    void flushQueuedWrites(fabric::Tick now);
    bool dfwWriteWake() const;
    void resetDfwCounters();
    DfwCoreStats dfwStats() const;

  private:
    struct QueuedOp {
        MemOp op;
        std::uint32_t link = 0;
        fabric::Tick queuedAt = 0; // write only: when the op entered writeQ_
        std::uint64_t home = 0;    // write only: target HA port key (die, port)
        std::vector<MemOp> subs;   // non-empty: combined write waiting to be emitted
        std::uint32_t lane = 0;    // COC local pipe lane from DAW
    };
    struct Inflight {
        MemOp op;
        std::vector<MemOp> subs; // non-empty: source-merged read, complete each sub-op
        std::size_t chan;
        fabric::GlobalPortId target;
        fabric::Tick created;
        int units;
        std::shared_ptr<void> info;
    };
    std::size_t selectChannel(std::uint64_t addr);
    fabric::TxnPtr request(std::uint64_t tag, const Inflight &f, std::uint16_t opcode) const;
    using ReadQ = std::list<QueuedOp>;
    using ReadIt = ReadQ::iterator;
    std::uint64_t emitRead(const MemOp &op, int units, fabric::Tick now, std::vector<MemOp> subs = {});
    void trackReadIt(ReadIt it);
    void untrackReadIt(ReadIt it);
    bool tryMergeRead(ReadIt head, ReadIt &partner, MemOp &merged) const;
    void noteIssue(fabric::Tick now, bool isRead);
    std::uint64_t emitWrite(const MemOp &op, fabric::Tick now, bool countStb, std::vector<MemOp> subs = {});
    void issueDfwReads(fabric::Tick now);
    void issueDfwWrites(fabric::Tick now);

    const CoreConfig &cfg_;
    const AddressMap &amap_;
    fabric::Tick corePeriod_;
    CoreCounters &ctr_;
    CbusyThrottle throttle_;
    std::array<std::pair<std::size_t, const fabric::PortInfo *>, 2> chan_{};
    Submit submit_;
    Done done_;
    ReadQ readQ_;
    std::unordered_multimap<std::uint64_t, ReadIt> readByAddr_;
    using WriteQ = std::list<QueuedOp>;
    using WriteIt = WriteQ::iterator;
    WriteQ writeQ_;
    std::unordered_multimap<std::uint64_t, WriteIt> writeByAddr_;
    void untrackWriteIt(WriteIt it);
    bool tryMergeWrite(WriteIt head, WriteIt &partner, MemOp &merged) const;
    void emitDfwWrite(const QueuedOp &q, fabric::Tick now);
    std::unordered_map<std::uint64_t, Inflight> inflight_;
    std::unordered_map<std::uint32_t, int> rdOwnerInflight_;
    std::uint64_t rdRateStart_ = 0, rdRateCount_ = 0;
    std::uint64_t nextTag_ = 1; // core-local, so tag % subs spreads over sub-channels
    bool noAllocOn_ = false;    // streaming reads carry the L2 no-allocate hint
    bool warmSchedOn_ = true;   // false after the warmup reset when warm_only is set
    int readOstd64B_ = 0, readsInFlight_ = 0, stbUsed_ = 0;
    fabric::Tick nextIssueTick_ = 0;
    std::size_t rrChan_ = 0;

    // srcfc_dfw state (unused when dfwParams_.enabled == false)
    srcfc_dfw::Params dfwParams_{};
    ICoreNode::LinkGroupFn linkGroupFn_;
    ICoreNode::LinkGroupFn laneGroupFn_;
    srcfc_dfw::DfwCore<8> dfwCore_;
    srcfc_dfw::TxnTable dfwTxn_;
    DfwCoreStats dfwStats_;
    std::uint64_t pendingWriteBeatsSent_ = 0;
    fabric::Tick dfwEdgeTick_ = 0;
    fabric::Cycle dfwCycle_ = 0;
    fabric::Tick lastIssueTick_ = 0; // diagnostic: gap between issues, see DfwCoreStats::issueGapHist
    std::uint8_t lastIssueWasRead_ = 2; // 2 = none yet
    bool pumpDefer_ = false;
    bool flushWrites_ = false;
    fabric::Tick staggerUntil_ = 0;
    std::uint32_t coreId_ = 0;
    std::uint32_t rdRotSeq_ = 0;
    std::uint32_t wrRotSeq_ = 0;
    std::uint64_t rdFairIssued_ = 0;
    std::uint32_t cellKey(std::uint32_t link, std::uint32_t lane) const;
    bool cellRoom(std::uint32_t key) const;
    void cellTake(std::uint32_t key);
    void cellDrop(std::uint32_t key);
    std::uint64_t portKey(std::uint64_t addr) const;
};

} // namespace coresim

#endif
