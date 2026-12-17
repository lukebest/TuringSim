#ifndef MEMSIM_COC_COC_H
#define MEMSIM_COC_COC_H

#include "endpoints/Protocol.h"
#include "memsim/api/CocNodeIf.h"
#include "memsim/coc/CoalesceBuffer.h"
#include "memsim/coc/CocConfig.h"
#include <map>
#include <unordered_map>
#include <vector>

namespace memsim {

// TLM COC node on one TOP-die 3DIO link. Ports: RING_PORTs first, IO_PORT
// last (CocNodeIf.h). The shell owns the ports and the CHI choreography; all
// scheduling and coalescing decisions are made by the ICoalesceBuffer.
//
// Upstream (cores, ring ports)          Downstream (home, IO port)
//   REQ ReadNoSnp      ─▶ buffer ─▶      REQ ReadNoSnp (one per entry)
//   CompData per member ◀───────────     CompData
//   REQ Write/Atomic   ─▶ buffer ─▶      REQ Write/Atomic
//   DBIDResp at grant
//   NCBWrData per member ─▶ (all in + DBIDResp) ─▶ NCBWrData
//   Comp per member (AtomicLoad: CompData) ◀─      Comp (AtomicLoad: CompData)
// Upstream responses carry the cbusy of the downstream response they answer
// (DBIDResp: the latest one seen).
class Coc final : public fabric::TlmEndpoint, public ICocNode, private ICoalesceBuffer::Host {
  public:
    Coc(std::string name, const CocConfig &cfg, std::uint32_t id, std::shared_ptr<const Interleaver> intlv = nullptr,
        int topDie = -1);

    // fabric::Endpoint
    void start() override;
    bool busy() const override;
    bool takesTransit() const override { return true; }
    bool canAccept(const fabric::Transaction &t) override;
    void onReceive(fabric::TxnPtr t, fabric::Tick now) override;

    // ICocNode
    std::uint32_t cocId() const override { return id_; }
    const CocCounters &counters() const override { return ctr_; }
    void resetCounters() override {
        ctr_ = CocCounters{};
        dfwL15BeatsMarked_ = 0;
        for (auto &v : dfwLockLv_) v = 0;
    }
    void setDfwEnabled(bool en) override { dfwEnabled_ = en; }
    std::uint64_t dfwL15BeatsMarked() const override { return dfwL15BeatsMarked_; }
    void setDfwLockLevel(bool en, int t1, int t2, int t3) override {
        dfwLockLevel_ = en;
        if (t1 > 0 && t1 < t2 && t2 < t3 && t3 < 100) {
            lockT1_ = t1;
            lockT2_ = t2;
            lockT3_ = t3;
        }
    }
    std::uint64_t dfwLockLevelCount(int lv) const override {
        return lv >= 0 && lv < 4 ? dfwLockLv_[lv] : 0;
    }
    void setProxyRouter(int localBottomDie, ProxyRouterFn fn) override {
        localBottomDie_ = localBottomDie;
        proxyRouter_ = std::move(fn);
    }

    const CocConfig &config() const { return cfg_; }

  private:
    struct DownState {
        DownReqPtr down;
        std::shared_ptr<endpoints::ReqInfo> info; // payload of the downstream REQ / NCBWrData
        bool dbid = false, dataSent = false;
        fabric::GlobalPortId dbidSrc;
        std::size_t dataIn = 0; // members whose NCBWrData arrived
    };

    CocConfig cfg_;
    std::shared_ptr<const Interleaver> intlv_;
    int topDie_ = -1; // source top die for the group-B 3DIO port bit; -1 = the bound die
    std::uint32_t id_;
    fabric::Tick period_;
    CocCounters ctr_;
    std::unique_ptr<ICoalesceBuffer> cb_;
    std::size_t ringPorts_ = 0, io_ = 0; // ports_[0..ringPorts_), ports_[io_]
    int die_ = -1;
    std::uint64_t nextReq_ = 0;
    std::uint8_t lastDownCbusy_ = 0;
    bool dfwEnabled_ = false;
    std::uint64_t dfwL15BeatsMarked_ = 0;
    bool dfwLockLevel_ = false;
    int lockT1_ = 50, lockT2_ = 75, lockT3_ = 90;
    std::uint64_t dfwLockLv_[4] = {};
    std::uint8_t lockLevel() const;
    int localBottomDie_ = -1;
    ProxyRouterFn proxyRouter_;
    // p_dat_flit_throughput is a per-port limit: one slot per ring port
    // upstream (320 GB/s each) and one for the IO port downstream.
    std::vector<fabric::Tick> upDatFree_;
    std::vector<std::uint8_t> upDatSubRr_;
    fabric::Tick downDatFree_ = 0;
    std::map<std::pair<fabric::GlobalPortId, std::uint64_t>, CocReqPtr> upWrites_; // (core port, tag)
    std::unordered_map<std::uint64_t, DownState> down_;

    // ICoalesceBuffer::Host
    void onGrant(const CocReq &req, const DownReqPtr &down, fabric::Tick when) override;
    void onIssue(const DownReqPtr &down, fabric::Tick when) override;
    bool canIssue() const override;
    bool canIssue(bool useSnp) const override;

    void requestIn(const fabric::TxnPtr &t, fabric::Tick now);
    void writeDataIn(const fabric::TxnPtr &t, fabric::Tick now);
    void fromHome(const fabric::TxnPtr &t, fabric::Tick now);
    void maybeSendWriteData(DownState &st, fabric::Tick base);
    // Upstream response to `m`; returns its send time.
    fabric::Tick respond(const CocReq &m, endpoints::Opcode op, fabric::Tick base, std::uint8_t cbusy,
                         std::uint8_t dfwLevel = 0, std::uint8_t dfwSrc = 0);
    std::size_t bestRingPort(const fabric::GlobalPortId &dst) const;
    bool isRingPort(const fabric::GlobalPortId &id) const;
    fabric::Tick edge(fabric::Tick t) const { return (t + period_ - 1) / period_ * period_; }
    fabric::Tick lat(int cycles) const { return cycles * period_; }
    // Start of a DAT transfer of `bytes` no earlier than `base` on the
    // direction whose next free time is `freeAt`.
    fabric::Tick datSlot(fabric::Tick &freeAt, fabric::Tick base, std::uint32_t bytes) const;
};

} // namespace memsim

#endif
