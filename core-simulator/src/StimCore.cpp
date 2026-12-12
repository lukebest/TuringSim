#include "coresim/StimCore.h"
#include "Utils.h"
#include "endpoints/Protocol.h"
#include "fabric/CalibTrace.h"
#include <algorithm>
#include <stdexcept>

namespace coresim {

StimCore::StimCore(std::string name, std::uint32_t coreId, CoreConfig cfg, const AddressMap &amap,
                   std::vector<Row> rows, bool bypassBiu)
    : fabric::TlmEndpoint(std::move(name)),
      cfg_(std::move(cfg)),
      amap_(amap),
      biu_(cfg_, amap_, fabric::periodFromGHz(cfg_.ghz), ctr_),
      period_(fabric::periodFromGHz(cfg_.ghz)),
      rows_(std::move(rows)),
      id_(coreId),
      bypassBiu_(bypassBiu) {
    std::stable_sort(rows_.begin(), rows_.end(), [](const Row &a, const Row &b) { return a.tick < b.tick; });
}

void StimCore::start() {
    if (ports_.size() != 2)
        throw std::runtime_error(name() + ": a stimulus core needs exactly 2 NoC ports, got " +
                                 std::to_string(ports_.size()));
    if (ports_[0]->info().id.die != ports_[1]->info().id.die)
        throw std::runtime_error(name() + ": both ports of a core must be on the same die");
    // Same bus-channel rule as AiCore::start(): channel 0 is the lower port id.
    const std::size_t lo = ports_[0]->info().id.port < ports_[1]->info().id.port ? 0 : 1;
    const std::size_t hi = 1 - lo;
    portByChan_[0] = lo;
    portByChan_[1] = hi;
    if (!bypassBiu_) {
        biu_.bind({{{lo, &ports_[lo]->info()}, {hi, &ports_[hi]->info()}}},
                  [this](fabric::TxnPtr t, std::size_t p) {
                      if (auto *ct = fabric::CalibTrace::active(); ct && t->channel == fabric::Channel::REQ) {
                          const auto &pid = ports_[p]->info().id;
                          ct->record(kernel_->now(), "STIM_INJ", pid.die, pid.port, t->tag, 0, t->channel, t->opcode,
                                     t->addr, t->reqSizeBytes, id_);
                      }
                      submit(std::move(t), kernel_->now(), p);
                  },
                  [](const MemOp &, fabric::Tick) {});
    }
    if (next_ < rows_.size()) {
        kernel_->scheduleAt(std::max(rows_[next_].tick, kernel_->now()),
                            [this] { pump(kernel_->now()); });
        scheduled_ = true;
    }
}

void StimCore::submitDirect(const MemOp &op, fabric::Tick now) {
    std::size_t busCh = 0;
    if (op.chan >= 0) {
        busCh = static_cast<std::size_t>(op.chan & 1);
    } else if (cfg_.portSelect == CoreConfig::PortSelect::RR) {
        busCh = rrChan_;
        rrChan_ ^= 1;
    } else {
        busCh = (op.addr / cfg_.rdBursts.front()) & 1;
    }
    const std::size_t portIdx = portByChan_[busCh];
    const fabric::PortInfo &pi = ports_[portIdx]->info();
    const std::uint64_t tag = (op.stimTag != 0xffffffffu) ? op.stimTag : nextDirectTag_++;
    const fabric::GlobalPortId dst = amap_.target(op.addr);

    auto info = std::make_shared<endpoints::ReqInfo>();
    info->requestId = tag;
    info->size = op.size;
    info->kind = op.kind == MemOp::Kind::Read          ? endpoints::ReqKind::Read
                 : op.kind == MemOp::Kind::Write       ? endpoints::ReqKind::Write
                 : op.kind == MemOp::Kind::AtomicStore ? endpoints::ReqKind::AtomicStore
                                                       : endpoints::ReqKind::AtomicLoad;
    info->datSlot = static_cast<int>(busCh);
    info->addr = op.addr;

    const std::uint16_t opcode = op.kind == MemOp::Kind::Read          ? endpoints::ReadNoSnp
                                 : op.kind == MemOp::Kind::Write       ? endpoints::WriteNoSnp
                                 : op.kind == MemOp::Kind::AtomicStore ? endpoints::AtomicStore
                                                                       : endpoints::AtomicLoad;
    auto t = endpoints::makeTxn(fabric::Channel::REQ, static_cast<endpoints::Opcode>(opcode), pi.id, dst, tag, 0, info);
    t->addr = op.addr;
    t->reqSizeBytes = op.size;
    t->subChannel = static_cast<std::uint8_t>(tag % static_cast<std::uint64_t>(pi.subChannels[fabric::idx(fabric::Channel::REQ)]));

    if (auto *ct = fabric::CalibTrace::active()) {
        ct->record(now, "STIM_INJ", pi.id.die, pi.id.port, tag, 0, fabric::Channel::REQ, opcode, op.addr, op.size, id_);
    }
    submit(std::move(t), now, portIdx);

    (busCh ? ctr_.requestsPort1 : ctr_.requestsPort0)++;
    if (op.kind == MemOp::Kind::Read) {
        ctr_.readsIssued++;
    } else if (op.kind == MemOp::Kind::Write) {
        ctr_.writesIssued++;
    } else {
        ctr_.atomicsIssued++;
    }
    if (op.partial) ctr_.partialRequests++;
    directInflight_.emplace(tag, DirectInflight{op, portIdx, busCh, now, std::move(info)});
}

void StimCore::pump(fabric::Tick now) {
    while (next_ < rows_.size() && rows_[next_].tick <= now) {
        const MemOp &op = rows_[next_].op;
        if (bypassBiu_) {
            submitDirect(op, now);
        } else {
            if (op.kind == MemOp::Kind::Read) {
                biu_.pushRead(op);
            } else {
                // pushWrite asserts when the store buffer is full; hold the row instead and
                // come back next cycle.
                if (!biu_.canAcceptWrite()) break;
                biu_.pushWrite(op, now);
            }
        }
        ++next_;
        ++pushed_;
    }
    if (!bypassBiu_) biu_.issueReads(now);

    const bool workLeft = next_ < rows_.size() ||
                          (bypassBiu_ ? !directInflight_.empty() : biu_.busy()) ||
                          pendingSends() > 0;
    if (!workLeft) {
        scheduled_ = false;
        return;
    }
    // Re-check next due row in bypassBiu mode, or step per core clock otherwise.
    fabric::Tick when = bypassBiu_
                            ? (next_ < rows_.size() ? std::max(rows_[next_].tick, now + 1) : (now + 1000))
                            : (now + period_);
    if (!bypassBiu_ && next_ < rows_.size()) when = std::min(when, std::max(rows_[next_].tick, now + 1));
    if (bypassBiu_ && next_ >= rows_.size()) {
        // Direct inflight waits purely for onReceive; no periodic tick needed.
        scheduled_ = false;
        return;
    }
    kernel_->scheduleAt(std::max(when, now + 1), [this] { pump(kernel_->now()); });
    scheduled_ = true;
}

bool StimCore::busy() const {
    return scheduled_ || next_ < rows_.size() ||
           (bypassBiu_ ? !directInflight_.empty() : biu_.busy()) ||
           pendingSends() > 0;
}

void StimCore::onReceive(fabric::TxnPtr txn, fabric::Tick now) {
    if (!txn) return;
    responses_.push_back(Resp{now, static_cast<int>(txn->channel), txn->sizeBytes});
    if (!bypassBiu_) {
        if (txn->opcode != endpoints::DBIDResp) {
            if (auto *ct = fabric::CalibTrace::active()) {
                ct->record(now, "STIM_DONE", txn->dst.die, txn->dst.port, txn->tag, 0, txn->channel,
                           txn->opcode, txn->addr, txn->sizeBytes, txn->cbusy);
            }
        }
        biu_.onResponse(txn, now);
        return;
    }

    auto it = directInflight_.find(txn->tag);
    ASSERT(it != directInflight_.end(), "StimCore direct: response for unknown tag " << txn->tag);
    DirectInflight &f = it->second;
    ctr_.cbusyHist[txn->cbusy]++;
    const double latNs = fabric::ticksToNs(now - f.issued);
    if (txn->opcode == endpoints::DBIDResp || txn->opcode == endpoints::CompDBIDResp) {
        ASSERT(f.op.kind != MemOp::Kind::Read, "StimCore direct: DBIDResp for a read");
        const fabric::PortInfo &pi = ports_[f.portIdx]->info();
        auto d = endpoints::makeTxn(fabric::Channel::DAT, endpoints::NCBWrData, pi.id, txn->src, txn->tag,
                                    f.op.size, f.info);
        d->subChannel = static_cast<std::uint8_t>(
            txn->tag % static_cast<std::uint64_t>(pi.subChannels[fabric::idx(fabric::Channel::DAT)]));
        submit(std::move(d), now, f.portIdx);
        if (txn->opcode == endpoints::DBIDResp || f.op.kind == MemOp::Kind::AtomicLoad) return;
    }
    if (auto *ct = fabric::CalibTrace::active()) {
        ct->record(now, "STIM_DONE", txn->dst.die, txn->dst.port, txn->tag, 0, txn->channel,
                   txn->opcode, txn->addr, txn->sizeBytes, txn->cbusy);
    }
    if (f.op.kind == MemOp::Kind::Read) {
        ASSERT(txn->opcode == endpoints::CompData, "StimCore direct: read completed by opcode " << txn->opcode);
        ctr_.readsCompleted++;
        ctr_.bytesRead += f.op.size;
        ctr_.readLatencyNs.add(latNs);
    } else {
        if (f.op.kind == MemOp::Kind::Write) ctr_.writesCompleted++;
        else ctr_.atomicsCompleted++;
        ctr_.bytesWritten += f.op.size;
        ctr_.writeLatencyNs.add(latNs);
    }
    directInflight_.erase(it);
}

void StimCore::kickstart(const BlockDispatch &) {
    throw std::runtime_error(name() + ": a stimulus core cannot be dispatched a workload block");
}

} // namespace coresim
