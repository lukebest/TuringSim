#ifndef CORESIM_STIM_CORE_H
#define CORESIM_STIM_CORE_H

#include "coresim/Biu.h"
#include "coresim/CoreConfig.h"
#include "coresim/Pipeline.h"
#include "coresim/api/AddressMap.h"
#include "coresim/api/CoreNodeIf.h"
#include "fabric/Endpoint.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace coresim {

// Replays a recorded BIU-output request stream with no core model in front of it.
//
// Each row is pushed into a real Biu at its recorded cycle, so tag allocation,
// sub-channel choice, read limits (rob_depth / read_ostd_64b) and the
// DBIDResp->NCBWrData write handshake behave exactly as with the core model.
// Responses are forwarded to the Biu and additionally recorded as a timeline,
// because a stimulus run has no core statistics to compare against.
class StimCore : public fabric::TlmEndpoint, public ICoreNode {
  public:
    struct Row {
        fabric::Tick tick = 0;
        MemOp op;
    };
    struct Resp {
        fabric::Tick tick = 0;
        int channel = 0;
        std::uint32_t bytes = 0;
    };

    StimCore(std::string name, std::uint32_t coreId, CoreConfig cfg, const AddressMap &amap,
             std::vector<Row> rows, bool bypassBiu = false);

    // fabric::Endpoint
    void start() override;
    bool busy() const override;
    void onReceive(fabric::TxnPtr txn, fabric::Tick now) override;

    // ICoreNode: a stimulus core is never dispatched a workload block.
    std::uint32_t coreId() const override { return id_; }
    bool canKickstart() const override { return false; }
    void kickstart(const BlockDispatch &) override;
    void setBlockEndHandler(std::function<void(const BlockEnd &)>) override {}
    const CoreCounters &counters() const override { return ctr_; }
    void resetCounters() override {
        ctr_ = CoreCounters{};
        responses_.clear();
    }

    std::size_t injected() const { return pushed_; }
    std::size_t pending() const { return rows_.size() - next_; }
    const std::vector<Resp> &responses() const { return responses_; }

  private:
    struct DirectInflight {
        MemOp op;
        std::size_t portIdx = 0;
        std::size_t busChan = 0;
        fabric::Tick issued = 0;
        std::shared_ptr<void> info;
    };
    void pump(fabric::Tick now);
    void submitDirect(const MemOp &op, fabric::Tick now);

    CoreConfig cfg_;
    const AddressMap &amap_;
    Biu biu_;
    CoreCounters ctr_;
    fabric::Tick period_ = 1;
    std::vector<Row> rows_;
    std::size_t next_ = 0;
    std::size_t pushed_ = 0;
    std::uint32_t id_ = 0;
    std::vector<Resp> responses_;
    bool scheduled_ = false;
    bool bypassBiu_ = false;
    std::array<std::size_t, 2> portByChan_{0, 1};
    std::unordered_map<std::uint64_t, DirectInflight> directInflight_;
    std::uint64_t nextDirectTag_ = 1;
    std::size_t rrChan_ = 0;
};

} // namespace coresim

#endif
