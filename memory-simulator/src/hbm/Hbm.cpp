#include "memsim/hbm/Hbm.h"
#include "Utils.h"
#include <algorithm>

namespace memsim {

using fabric::Tick;
using hbm::DmcReq;
using hbm::DmcReqPtr;

// One channel: TDdrInt AXI slave + DMC (LPINTF / DRAMSim).
class Hbm::Channel final : public IDmc {
  public:
    Channel(const HbmConfig &cfg, fabric::SimKernel &k, HbmCounters &ctr, hbm::Tdm &tdm, int id)
        : cfg_(cfg), k_(k), ctr_(ctr), tdm_(tdm), id_(id), axi_(cfg.dmcGhz, cfg.axiBytes),
          dmc_(cfg, k, ctr, [this](const DmcReqPtr &r, Tick at) { readData(r, at); },
               [this](const DmcReqPtr &r, Tick at) { writeTaken(r, at); }) {}

    void issue(Op op, std::uint64_t addr, std::uint32_t bytes, Tick now, Done done) override {
        auto r = std::make_shared<DmcReq>();
        r->read = op == Op::Read;
        r->addr = addr;
        r->bytes = std::max<std::uint32_t>(bytes, 1);
        r->issued = now;
        r->done = std::move(done);
        const std::uint32_t bb = cfg_.burstBytes();
        const std::uint64_t moved = ((addr + r->bytes + bb - 1) / bb - addr / bb) * bb;
        if (r->read) {
            ctr_.rdReqs++;
            ctr_.rdBytes += static_cast<std::int64_t>(moved);
        } else {
            ctr_.wrReqs++;
            ctr_.wrBytes += static_cast<std::int64_t>(moved);
        }
        const Tick t = tdm_.admit(id_, std::max(now, k_.now()));
        tdm_.outstanding(id_, 1, t);
        outstanding_++;
        const Tick ctrl = cfg_.ctrlLatency * axi_.period();
        if (r->read) {
            dmc_.submit(r, axi_.ar(t) + axi_.period() + ctrl);
        } else {
            const Tick a = axi_.aw(t);
            dmc_.submit(r, axi_.w(a, static_cast<std::uint32_t>(moved)) + ctrl);
        }
    }
    bool busy() const override { return outstanding_ > 0 || dmc_.busy(); }

  private:
    const HbmConfig &cfg_;
    fabric::SimKernel &k_;
    HbmCounters &ctr_;
    hbm::Tdm &tdm_;
    int id_;
    hbm::DdrInterface axi_;
    hbm::Dmc dmc_;
    int outstanding_ = 0;

    void finish(const DmcReqPtr &r, Tick at) {
        outstanding_++; // until the completion event
        k_.scheduleAt(at, [this, r, at] {
            outstanding_ -= 2;
            (r->read ? ctr_.readLatencyNs : ctr_.writeLatencyNs).add(fabric::ticksToNs(at - r->issued));
            tdm_.outstanding(id_, -1, at);
            if (r->done) r->done(at);
        });
    }
    // Each read burst goes back on AXI R; the request completes with its last beat.
    void readData(const DmcReqPtr &r, Tick at) {
        r->last = std::max(r->last, axi_.r(at, cfg_.burstBytes()));
        if (--r->left == 0) finish(r, r->last);
    }
    // Posted write: B one DMC cycle after the data is in the write queue,
    // or at least write_ack_latency_ns after issue when configured (spec 08).
    void writeTaken(const DmcReqPtr &r, Tick at) {
        r->left = 0;
        Tick ack = at + axi_.period();
        if (cfg_.writeAckLatencyNs > 0)
            ack = std::max(ack, r->issued + fabric::nsToTicks(cfg_.writeAckLatencyNs));
        finish(r, ack);
    }
};

Hbm::Hbm(const HbmConfig &cfg, fabric::SimKernel &k, HbmCounters &ctr, int channels)
    : cfg_(cfg), tdm_(cfg_, ctr, channels) {
    ASSERT(channels >= 1, "Hbm needs at least one channel");
    for (int i = 0; i < channels; i++) ch_.push_back(std::make_unique<Channel>(cfg_, k, ctr, tdm_, i));
}

Hbm::~Hbm() = default;

IDmc &Hbm::channel(int i) { return *ch_.at(static_cast<std::size_t>(i)); }

bool Hbm::busy() const {
    for (const auto &c : ch_)
        if (c->busy()) return true;
    return false;
}

std::unique_ptr<Hbm> makeHbm(const HbmConfig &cfg, fabric::SimKernel &k, HbmCounters &ctr, int channels) {
    return std::make_unique<Hbm>(cfg, k, ctr, channels);
}

} // namespace memsim
