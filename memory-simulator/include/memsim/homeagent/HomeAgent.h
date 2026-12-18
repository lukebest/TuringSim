#ifndef MEMSIM_HOMEAGENT_HOME_AGENT_H
#define MEMSIM_HOMEAGENT_HOME_AGENT_H

// TLM Home Agent / HHA (docs/external_impl/02_ha_node.md).
//
// The memory-side CHI home node on AI_BOTTOM_DIE, bound to one HA ring port.
//
//   ring port ─▶ rx REQ buffer (p_rx_req_buffer_depth, full: NoC back-pressure)
//     ─▶ ProtocolQueue (p_protocol_que_depth, shared, p_ingress_queue_num per cycle)
//     ─▶ pipeline[hash(line) % p_pipelineCnt], one request per HHA cycle:
//          LockTable (p_lock_table_capacity; locked line: park on the owner)
//          TagDir lookup (tag_latency) over p_l2_cnt_per_hha x sets x ways
//     read : hit  ─▶ IL2Buffer read
//            miss ─▶ IDmc read (missing sectors) ─▶ L2 fill write
//                   (dirty victim: IL2Buffer read ─▶ IDmc write)
//            ─▶ p_hha_data_delay ─▶ TX DAT CompData
//     write/atomic: MergeBuffer entry (p_merge_buffer_capacity) ─▶ DBIDResp
//            NCBWrData ─▶ [atomic: fetch missing sectors] ─▶ IL2Buffer write ─▶ Comp
//            (AtomicLoad: CompData after p_hha_data_delay)
//   TX: REQ/RSP/SNP and DAT slots run at the slower of the NoC and HHA clocks
//   (hha_core.cpp:969-980), DAT also through the byte limiter
//   p_txdat_limit_* (accumulator decay per DAT period).
//
// The L2 data store is the L2Buffer model (memsim/l2buffer, direct link) or a
// stub (l2_model=stub); the DMCs are channels of the HBM model (memsim/hbm) or
// stubs (dmc_model=stub).
#include "endpoints/Protocol.h"
#include "memsim/api/HaNodeIf.h"
#include "memsim/coc/coalesce/RateLimiter.h"
#include "memsim/hbm/Hbm.h"
#include "memsim/homeagent/DmcIf.h"
#include "memsim/homeagent/HaConfig.h"
#include "memsim/homeagent/L2BufferIf.h"
#include "memsim/homeagent/ha/LockTable.h"
#include "memsim/homeagent/ha/MergeBuffer.h"
#include "memsim/homeagent/ha/ProtocolQueue.h"
#include "memsim/homeagent/ha/TagDir.h"
#include <deque>
#include <map>
#include <set>
#include <unordered_map>
#include <vector>

namespace memsim {

class HomeAgent final : public fabric::TlmEndpoint, public IHaNode {
  public:
    // With `intlv` (shared Interleaver) the pipe / DMC channel, the L2 tag
    // index, the L2Buffer bank and the DRAM bank follow docs/external_impl/08:
    // pipe = (pa>>9) % p_pipelineCnt, tags on the HHA-local address, L2Buffer
    // de-interleaved over the HHAs, DRAM over HHAs x channels.
    HomeAgent(std::string name, const HaConfig &cfg, std::uint32_t id,
              std::shared_ptr<const Interleaver> intlv = nullptr);

    // fabric::Endpoint
    void start() override;
    bool busy() const override;
    bool canAccept(const fabric::Transaction &t) override;
    void onReceive(fabric::TxnPtr t, fabric::Tick now) override;

    // IHaNode
    std::uint32_t haId() const override { return id_; }
    const HaCounters &counters() const override { return ctr_; }
    void resetCounters() override { ctr_ = HaCounters{}; }

    const HaConfig &config() const { return cfg_; }
    // Period of the TX flit / credit slots (slower of NoC and HHA clocks).
    fabric::Tick txPeriod() const { return txPeriod_; }

  private:
    enum class Kind : std::uint8_t { Read, Write, WriteBack, AtomicStore, AtomicLoad };
    struct Req {
        std::uint64_t id = 0;
        Kind kind = Kind::Read;
        std::uint64_t addr = 0;
        std::uint32_t size = 64;
        fabric::GlobalPortId src;
        std::uint64_t tag = 0;
        fabric::GlobalPortId dataPeer; // COC IO port for DMT/DCT direct data (defaults to src)
        std::uint64_t dataTag = 0;     // COC downstream tag for DMT/DCT (defaults to tag)
        fabric::GlobalPortId remoteHome; // valid iff this HA is acting as local Proxy HA for `r`
        std::shared_ptr<endpoints::ReqInfo> reqInfo;
        bool isD2d = false;            // forwarded from remote proxy HA (ReadShared / MakeUnique / WriteBackFull)
        bool waitD2dRsp = false;       // proxy write waiting on MakeUnique Comp from remoteHome
        bool waitL2Write = false;      // proxy write waiting on local L2 write completion
        int datSlot = -1;
        int pipe = 0;
        std::uint64_t lineB = 0, lineE = 0; // locked lines [lineB, lineE)
        fabric::Tick arrived = 0;
        fabric::Tick rxReady = 0;           // earliest tick rx_ entry may enter pq_
        int pending = 0;                    // outstanding L2 / DMC accesses
        fabric::Tick ready = 0;             // latest completion of those accesses
        bool holdsMissBuf = false;          // counts against p_miss_buf_capacity
        bool released = false;              // pipeline resources already returned (data buffered)
    };
    struct ProxyReq {
        fabric::GlobalPortId remoteHome;
        fabric::GlobalPortId requester;
        std::uint64_t reqTag = 0;
        Kind kind = Kind::Read;
        std::uint64_t reqId = 0;       // owning proxy Req id when p_proxy_l2_cache_en=1
        bool isWriteBack = false;      // dirty victim WriteBackFull from local proxy L2 to remoteHome
    };
    struct Refusal {
        int count = 0;
        fabric::Tick first = 0;
        bool flagged = false;
    };

    std::shared_ptr<const Interleaver> intlv_;
    HaConfig cfg_;
    std::uint32_t id_;
    fabric::Tick period_, txPeriod_ = 0;
    HaCounters ctr_;
    ha::ProtocolQueue pq_;
    ha::ProtocolQueue d2dPq_;                     // Class-1 incoming D2D requests (deadlock-free)
    std::vector<ha::LockTable> lock_;
    std::vector<ha::LockTable> proxyLock_;        // disjoint remote-home lines locked by proxy HA
    std::vector<ha::MergeBuffer> merge_;
    ha::TagDir tags_;
    std::unique_ptr<IL2Buffer> l2_;
    std::unique_ptr<Hbm> hbm_;
    std::vector<std::unique_ptr<IDmc>> dmcStubs_;
    std::vector<IDmc *> dmc_;
    std::vector<RateLimiter> datLimiter_;         // per DAT sub-channel, in TX periods
    std::unordered_map<std::uint64_t, Req> reqs_;
    std::unordered_map<std::uint64_t, ProxyReq> proxyReqs_;
    std::deque<std::uint64_t> rx_;                // rx REQ buffer (local / proxy)
    std::deque<std::uint64_t> d2dRx_;             // rx D2D REQ/SNP buffer (ReadShared / MakeUnique)
    std::vector<std::deque<std::uint64_t>> mergeWait_; // per-pipe writes holding a lock, waiting for a merge entry
    std::map<std::pair<fabric::GlobalPortId, std::uint64_t>, std::uint64_t> waitData_; // (src, tag) -> req
    std::map<std::pair<fabric::GlobalPortId, std::uint64_t>, fabric::Tick> earlyWriteData_; // D2D DCT race buffer
    std::map<fabric::GlobalPortId, Refusal> refused_;
    std::vector<fabric::Cycle> pipeFree_;         // next HHA cycle each pipeline can start a request
    std::vector<fabric::Tick> rspFree_, datFree_; // TX slots per sub-channel
    // Reads waiting for a free TX DAT buffer entry (p_tx_dat_buffer_depth).
    std::deque<std::uint64_t> txDatWait_;
    // Data buffer (p_datbuf_size, shared by the pipelines by default): read data that
    // came back but whose CompData the ring has not accepted yet. Holding it here frees
    // the miss-buffer entry, the line lock and the pipeline slot, exactly like the ESL
    // HHA (06_hha_l2buf.md 3.3).
    std::vector<std::deque<std::uint64_t>> datBuf_;
    bool txDatGated_ = false;   // a pipeline paused read dispatch on a full TX DAT buffer
    std::size_t rspRr_ = 0;
    fabric::Tick reqFree_ = 0, snpFree_ = 0;      // TX slots for D2D proxy REQ/SNP forwarding
    std::uint64_t nextId_ = 0;
    std::set<fabric::Cycle> wakeups_;             // scheduled pump cycles
    fabric::Cycle lastPump_ = -1;
    int writebacks_ = 0;                          // victim writebacks in flight
    std::vector<int> missInFlight_;               // outstanding local-home read misses (per-HHA pool by default)
    std::vector<int> proxyMissInFlight_;          // outstanding proxy D2D read misses (per-HHA pool by default)
    std::vector<int> localInFlight_;              // per-pipe reqs_ count for Class-0 rx_/local/proxy
    std::vector<int> d2dInFlight_;                // per-pipe reqs_ count for Class-1 d2dRx_
    std::vector<int> localActive_;                // per-pipe admitted past rx_ into pq_/pipeline
    std::vector<int> d2dActive_;                  // per-pipe admitted past d2dRx_ into d2dPq_/pipeline

    bool multiDieD2d() const { return intlv_ && intlv_->memDieNum() > 1; }

    // Shared per-HHA pools use slot 0, split mode uses one slot per pipeline.
    std::size_t lockIdx(std::size_t pu) const { return cfg_.lockPoolsShared() ? 0 : pu; }
    std::size_t missIdx(std::size_t pu) const { return cfg_.missPoolsShared() ? 0 : pu; }
    std::size_t mergeIdx(std::size_t pu) const { return cfg_.sharedPools ? 0 : pu; }
    std::size_t datBufUsed() const {
        std::size_t n = 0;
        for (const auto &q : datBuf_) n += q.size();
        return n;
    }

    fabric::Cycle cycleOf(fabric::Tick t) const { return (t + period_ - 1) / period_; }
    fabric::Tick edge(fabric::Tick t) const { return cycleOf(t) * period_; }
    std::uint32_t lineBytes() const { return cfg_.cachelineBytes; }
    std::uint32_t sectorMask(std::uint64_t line, std::uint64_t addr, std::uint32_t size) const;
    int pipeOf(std::uint64_t addr) const;
    IDmc &dmcOf(std::uint64_t line);

    static std::uint64_t calibGlobTx(const Req &r);

    void requestIn(const fabric::TxnPtr &t, fabric::Tick now);
    void proxyForward(const fabric::TxnPtr &t, const std::shared_ptr<endpoints::ReqInfo> &info, Kind kind,
                      fabric::Tick now);
    void emitProxyFwd(const fabric::GlobalPortId &remoteHome, std::uint64_t ptag, Kind kind,
                      std::shared_ptr<endpoints::ReqInfo> fwdInfo, fabric::Tick base);
    void proxyDispatchRead(Req &r, fabric::Cycle c);
    void proxyDispatchWrite(Req &r, fabric::Cycle c);
    void rspIn(const fabric::TxnPtr &t, fabric::Tick now);
    void writeDataIn(const fabric::TxnPtr &t, fabric::Tick now);
    void kick(fabric::Tick now);
    void pump(fabric::Cycle c);
    void dispatch(Req &r, fabric::Cycle c);
    void grantMerge(Req &r, fabric::Tick when);
    // Missing sectors of `r` from the DMC (filling the L2 when `fill`), plus
    // the present bytes from the L2 when `readHits`; then calls `next`.
    using Next = void (HomeAgent::*)(std::uint64_t);
    void fetch(std::uint64_t id, fabric::Tick when, bool fill, bool readHits, Next next);
    void accessDone(std::uint64_t id, fabric::Tick at, Next next);
    void fillLine(std::uint64_t line, std::uint32_t mask, bool dirty, fabric::Tick when,
                  fabric::GlobalPortId remoteHome = {});
    void writeBackDmc(std::uint64_t id, fabric::Tick when);
    void dmcIssue(IDmc::Op op, std::uint64_t addr, std::uint32_t bytes, fabric::Tick when, IDmc::Done done);
    void l2Read(std::uint64_t addr, std::uint32_t bytes, fabric::Tick when, IL2Buffer::Done done);
    void l2Write(std::uint64_t addr, std::uint32_t bytes, fabric::Tick when, IL2Buffer::Done done);
    void readReady(std::uint64_t id);
    void emitReadReady(std::uint64_t id);
    void releasePipelineResources(std::uint64_t id);
    void drainDatBuf(bool &again);
    void writeL2(std::uint64_t id);
    void writeDone(std::uint64_t id);
    void finish(std::uint64_t id);

    // TX: returns the send time.
    fabric::Tick sendRsp(const Req &r, endpoints::Opcode op, fabric::Tick base);
    fabric::Tick sendRspTo(fabric::GlobalPortId dst, std::uint64_t tag, endpoints::Opcode op, fabric::Tick base,
                           std::shared_ptr<void> payload = nullptr);
    fabric::Tick sendData(const Req &r, fabric::Tick base);
    fabric::Tick sendDataTo(fabric::GlobalPortId dst, std::uint64_t tag, int datSlot, endpoints::Opcode op,
                            std::uint32_t size, fabric::Tick base);
};

} // namespace memsim

#endif
