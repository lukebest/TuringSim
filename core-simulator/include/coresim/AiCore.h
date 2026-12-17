#ifndef CORESIM_AI_CORE_H
#define CORESIM_AI_CORE_H

#include "coresim/Biu.h"
#include "coresim/CoreConfig.h"
#include "coresim/Pipeline.h"
#include "coresim/api/CoreNodeIf.h"
#include "fabric/Endpoint.h"
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace coresim {

// Transaction-level DV200 AI Core (cube core + its MTEs), not cycle
// accurate. No clock domain: every unit is a busy flag plus a completion
// event; compute takes analytic time (multiples of the core period, starting
// on a core clock edge), memory takes whatever the NoC returns. The data
// dependencies are real:
//   MTE2 loads A/B of a k-step into an L1 slot (needs a free slot)
//   MTE1 L1 -> L0A/L0B once every load of the k-step returned (frees the L1 slot)
//   Cube m_frac*k_frac*n_frac*cycle_ratio cycles (needs an L0C slot on the first k)
//   Vector epilogue (optional), MTE3 L0C -> store buffer, then CHI writes;
//   the L0C slot is free once every store of the tile is in the store buffer.
// The block ends when the last write of its last tile completed.
class AiCore : public fabric::TlmEndpoint, public ICoreNode {
  public:
    AiCore(std::string name, std::uint32_t coreId, CoreConfig cfg, const AddressMap &amap);

    // fabric::Endpoint
    void start() override;
    bool busy() const override;
    void onReceive(fabric::TxnPtr txn, fabric::Tick now) override;

    // ICoreNode
    std::uint32_t coreId() const override { return id_; }
    bool canKickstart() const override;
    void kickstart(const BlockDispatch &b) override;
    void setBlockEndHandler(std::function<void(const BlockEnd &)> h) override { onEnd_ = std::move(h); }
    const CoreCounters &counters() const override { return ctr_; }
    void resetCounters() override {
        ctr_ = CoreCounters{};
        trace_.clear();
        biu_.resetDfwCounters();
    }
    void configureDfw(const srcfc_dfw::Params &p, LinkGroupFn fn, std::uint32_t coreId = 0,
                      LinkGroupFn laneFn = {}) override {
        biu_.configureDfw(p, std::move(fn), coreId, std::move(laneFn));
        staggerTicks_ = (p.stagger_mod && p.stagger_cycles && coreId % p.stagger_mod)
                            ? static_cast<fabric::Tick>(coreId % p.stagger_mod) *
                                  static_cast<fabric::Tick>(p.stagger_cycles) * period_
                            : 0;
    }
    DfwCoreStats dfwStats() const override { return biu_.dfwStats(); }

    const CoreConfig &config() const { return cfg_; }
    fabric::Tick period() const { return period_; }

    // Per block timing record, for tests and debugging.
    struct KStepTrace {
        fabric::Tick loadsDone = -1, cubeStart = -1, cubeEnd = -1;
    };
    struct TileTrace {
        fabric::Tick lastCubeEnd = -1, firstStore = -1, lastWriteDone = -1;
    };
    struct BlockTrace {
        BlockDispatch dispatch;
        fabric::Tick start = -1, end = -1;
        std::vector<KStepTrace> ksteps;
        std::vector<TileTrace> tiles;
    };
    const std::vector<BlockTrace> &trace() const { return trace_; }

  private:
    struct Running {
        BlockDispatch dispatch;
        BlockPlan plan;
        std::size_t nextLoad = 0, nextMte1 = 0, nextCube = 0, nextDirectTile = 0;
        std::vector<int> loadsLeft;    // per k-step, -1 = not issued
        std::vector<bool> mte1Done;    // per k-step
        std::vector<int> storesLeft;   // per tile (writes not yet completed)
        std::vector<int> unadmitted;   // per tile (stores not yet in the store buffer)
        std::deque<std::size_t> vecQ, mte3Q;
        std::deque<MemOp> storeQ;      // MTE3 output waiting for store-buffer room
        std::size_t tilesDone = 0;
        std::size_t tilesAdmitted = 0;
        bool ended = false;
        bool overheadStarted = false;
        bool overheadDone = false;
    };

    fabric::Tick alignUp(fabric::Tick t) const { return (t + period_ - 1) / period_ * period_; }
    // Run `done` after `cycles` core cycles, starting on the next core edge.
    void runFor(std::int64_t cycles, std::function<void()> done);
    void beginBlock();
    void pump();
    bool step(Running &r);
    void onMemDone(const MemOp &op, fabric::Tick now);
    void finishBlock();

    std::uint32_t id_;
    CoreConfig cfg_;
    fabric::Tick period_;

    AddressMap amap_;
    CoreCounters ctr_;
    Biu biu_;
    std::function<void(const BlockEnd &)> onEnd_;

    std::deque<BlockDispatch> mailbox_;
    int queuedOrRunning_ = 0;
    int readyBlocks_ = 0; // mailbox entries whose kick latency elapsed
    std::optional<Running> run_;
    int l1Free_, l0abFree_, l0cFree_;
    bool mte1Busy_ = false, cubeBusy_ = false, vecBusy_ = false, mte3Busy_ = false;
    bool issueWakeScheduled_ = false;
    int eventsPending_ = 0;
    bool pumping_ = false;
    bool dfwWakeScheduled_ = false;
    fabric::Tick staggerTicks_ = 0;
    std::vector<BlockTrace> trace_;
};

} // namespace coresim

#endif
