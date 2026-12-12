#include "coresim/Biu.h"
#include "Utils.h"
#include "endpoints/Protocol.h"
#include <algorithm>

namespace coresim {

using endpoints::ReqInfo;
using endpoints::ReqKind;
using fabric::Channel;
using fabric::Tick;
using fabric::TxnPtr;

// ------------------------------------------------------------ CbusyThrottle

CbusyThrottle::CbusyThrottle(const CoreConfig &cfg, Tick corePeriod, CoreCounters &ctr)
    : cfg_(cfg), ctr_(ctr), winLen_(corePeriod * cfg.cbusyWindow), winEnd_(winLen_), cur_(cfg.cbusyWaterline[0]) {}

void CbusyThrottle::roll(Tick now) {
    while (now >= winEnd_) {
        const int target = cfg_.cbusyWaterline[winMax_];
        const int before = cur_;
        if (cfg_.cbusyMostEn) {
            const int step = cfg_.cbusyMostStep[winMax_];
            cur_ = cur_ < target ? std::min(target, cur_ + step) : std::max(target, cur_ - step);
        } else {
            cur_ = target;
        }
        if (cur_ != before) ctr_.cbusyWindowUpdates++;
        winMax_ = 0;
        winEnd_ += winLen_;
        // Quiet windows only move the limit back to level 0; once there,
        // skip the remaining empty windows in one go.
        if (cur_ == cfg_.cbusyWaterline[0] && now >= winEnd_) winEnd_ += ((now - winEnd_) / winLen_ + 1) * winLen_;
    }
}

void CbusyThrottle::observe(int cbusy, Tick now) {
    roll(now);
    winMax_ = std::max(winMax_, std::min(cbusy, 3));
}

int CbusyThrottle::limit(Tick now) {
    roll(now);
    return cur_;
}

// ------------------------------------------------------------ Biu

Biu::Biu(const CoreConfig &cfg, const AddressMap &amap, Tick corePeriod, CoreCounters &ctr)
    : cfg_(cfg), amap_(amap), corePeriod_(corePeriod), ctr_(ctr), throttle_(cfg, corePeriod, ctr) {}

std::size_t Biu::selectChannel(std::uint64_t addr) {
    if (cfg_.portSelect == CoreConfig::PortSelect::RR) {
        const std::size_t ch = rrChan_;
        rrChan_ ^= 1;
        return ch;
    }
    return (addr / cfg_.rdBursts.front()) & 1;
}

bool Biu::hasReadyRead(Tick now) const {
    if (readQ_.empty() || readsInFlight_ >= cfg_.robDepth) return false;
    const int units = static_cast<int>((readQ_.front().op.size + 63) / 64);
    if (readOstd64B_ + units > cfg_.readOstd64B) return false;
    if (cfg_.cbusyEn && readOstd64B_ > 0 && readOstd64B_ + units > const_cast<CbusyThrottle &>(throttle_).limit(now))
        return false;
    return true;
}

void Biu::bind(std::array<std::pair<std::size_t, const fabric::PortInfo *>, 2> chanPorts, Submit submit, Done done) {
    chan_ = chanPorts;
    submit_ = std::move(submit);
    done_ = std::move(done);
}

static ReqKind reqKind(MemOp::Kind k) {
    switch (k) {
    case MemOp::Kind::Read: return ReqKind::Read;
    case MemOp::Kind::Write: return ReqKind::Write;
    case MemOp::Kind::AtomicStore: return ReqKind::AtomicStore;
    default: return ReqKind::AtomicLoad;
    }
}

TxnPtr Biu::request(std::uint64_t tag, const Inflight &f, std::uint16_t opcode) const {
    const fabric::PortInfo &pi = *chan_[f.chan].second;
    auto t = endpoints::makeTxn(Channel::REQ, static_cast<endpoints::Opcode>(opcode), pi.id, f.target, tag, 0, f.info);
    t->addr = f.op.addr;
    t->reqSizeBytes = f.op.size;
    t->subChannel = static_cast<std::uint8_t>(tag % static_cast<std::uint64_t>(pi.subChannels[fabric::idx(Channel::REQ)]));
    return t;
}

void Biu::pushRead(const MemOp &op) {
    const std::uint32_t link = dfwParams_.enabled && linkGroupFn_ ? linkGroupFn_(op.addr) : 0;
    readQ_.push_back({op, link});
}

void Biu::configureDfw(const srcfc_dfw::Params &p, ICoreNode::LinkGroupFn linkGroupFn) {
    dfwParams_ = p;
    linkGroupFn_ = std::move(linkGroupFn);
    dfwCore_.reset(dfwParams_);
    dfwTxn_.clear();
    dfwStats_ = DfwCoreStats{};
    pendingWriteBeatsSent_ = 0;
}

void Biu::resetDfwCounters() {
    while (pendingWriteBeatsSent_ > 0) {
        dfwCore_.on_write_beat_sent();
        --pendingWriteBeatsSent_;
    }
    dfwStats_ = DfwCoreStats{};
}

DfwCoreStats Biu::dfwStats() const {
    DfwCoreStats st = dfwStats_;
    st.txnResidual = dfwTxn_.size();
    const std::uint64_t rawRes = dfwCore_.total_residual();
    st.residual = rawRes > pendingWriteBeatsSent_ ? (rawRes - pendingWriteBeatsSent_) : 0;
    return st;
}

std::uint64_t Biu::emitRead(const MemOp &op, int units, Tick now) {
    // A stimulus row can pin the tag (op.stimTag) so both simulators carry the same
    // transaction id in their flit logs; 0xffffffff means "allocate one".
    const std::uint64_t tag = (op.stimTag != 0xffffffffu) ? op.stimTag : nextTag_++;
    Inflight f;
    f.op = op;
    f.chan = op.chan >= 0 ? static_cast<std::size_t>(op.chan) : selectChannel(op.addr);
    f.target = amap_.target(op.addr);
    f.created = now;
    f.units = units;
    auto info = std::make_shared<ReqInfo>();
    info->requestId = tag;
    info->size = op.size;
    info->kind = ReqKind::Read;
    info->datSlot = static_cast<int>(f.chan);
    info->addr = op.addr;
    f.info = info;
    submit_(request(tag, f, endpoints::ReadNoSnp), chan_[f.chan].first);
    if (cfg_.issueIntervalCycles > 0) nextIssueTick_ = now + static_cast<Tick>(cfg_.issueIntervalCycles) * corePeriod_;
    (f.chan ? ctr_.requestsPort1 : ctr_.requestsPort0)++;
    readOstd64B_ += units;
    readsInFlight_++;
    ctr_.maxReadOstd64B = std::max<std::int64_t>(ctr_.maxReadOstd64B, readOstd64B_);
    ctr_.readsIssued++;
    if (op.partial) ctr_.partialRequests++;
    inflight_.emplace(tag, std::move(f));
    return tag;
}

std::uint64_t Biu::emitWrite(const MemOp &op, Tick now, bool countStb) {
    const std::uint64_t tag = (op.stimTag != 0xffffffffu) ? op.stimTag : nextTag_++;
    Inflight f;
    f.op = op;
    f.chan = op.chan >= 0 ? static_cast<std::size_t>(op.chan) : selectChannel(op.addr);
    f.target = amap_.target(op.addr);
    f.created = now;
    f.units = 0;
    auto info = std::make_shared<ReqInfo>();
    info->requestId = tag;
    info->size = op.size;
    info->kind = reqKind(op.kind);
    info->datSlot = static_cast<int>(f.chan);
    info->addr = op.addr;
    f.info = info;
    std::uint16_t opcode = op.kind == MemOp::Kind::Write         ? endpoints::WriteNoSnp
                           : op.kind == MemOp::Kind::AtomicStore ? endpoints::AtomicStore
                                                                 : endpoints::AtomicLoad;
    submit_(request(tag, f, opcode), chan_[f.chan].first);
    if (cfg_.issueIntervalCycles > 0) nextIssueTick_ = now + static_cast<Tick>(cfg_.issueIntervalCycles) * corePeriod_;
    (f.chan ? ctr_.requestsPort1 : ctr_.requestsPort0)++;
    if (countStb) {
        stbUsed_++;
        ctr_.maxStoreBuffer = std::max<std::int64_t>(ctr_.maxStoreBuffer, stbUsed_);
    }
    if (op.kind == MemOp::Kind::Write) ctr_.writesIssued++;
    else ctr_.atomicsIssued++;
    if (op.partial) ctr_.partialRequests++;
    inflight_.emplace(tag, std::move(f));
    return tag;
}

void Biu::issueReads(Tick now) {
    if (dfwParams_.enabled) return;
    while (!readQ_.empty()) {
        if (!canIssueReq(now)) break;
        const MemOp &op = readQ_.front().op;
        const int units = static_cast<int>((op.size + 63) / 64);
        if (readsInFlight_ >= cfg_.robDepth) break;
        if (readOstd64B_ + units > cfg_.readOstd64B) break;
        // A single request always fits, so a tiny waterline cannot deadlock.
        if (cfg_.cbusyEn && readOstd64B_ > 0 && readOstd64B_ + units > throttle_.limit(now)) {
            ctr_.throttleStalls++;
            break;
        }
        emitRead(op, units, now);
        readQ_.pop_front();
    }
}

void Biu::pushWrite(const MemOp &op, Tick now) {
    ASSERT(canAcceptWrite(), "store buffer full");
    if (dfwParams_.enabled && op.kind == MemOp::Kind::Write) {
        const std::uint32_t link = linkGroupFn_ ? linkGroupFn_(op.addr) : 0;
        writeQ_.push_back({op, link});
        stbUsed_++;
        ctr_.maxStoreBuffer = std::max<std::int64_t>(ctr_.maxStoreBuffer, stbUsed_);
        return;
    }
    emitWrite(op, now, /*countStb=*/true);
}

void Biu::issueDfwReads(Tick now) {
    const std::size_t depth = std::max<std::size_t>(1, dfwParams_.lookahead);
    while (!readQ_.empty()) {
        if (readsInFlight_ >= cfg_.robDepth) break;
        const std::size_t limit = std::min(depth, readQ_.size());
        std::size_t pick = limit;
        for (std::size_t i = 0; i < limit; ++i) {
            const QueuedOp &q = readQ_[i];
            const int units = std::max(1, static_cast<int>((q.op.size + 63) / 64));
            if (readOstd64B_ + units > cfg_.readOstd64B) continue;
            if (!dfwCore_.can_issue_read(q.link, static_cast<std::uint32_t>(units))) continue;
            pick = i;
            break;
        }
        if (pick == limit) break;
        QueuedOp q = readQ_[pick];
        readQ_.erase(readQ_.begin() + static_cast<std::ptrdiff_t>(pick));
        const int units = std::max(1, static_cast<int>((q.op.size + 63) / 64));
        const std::uint32_t beats = static_cast<std::uint32_t>(units);
        const auto predKind = dfwCore_.read_kind(q.link, beats);
        if (predKind == srcfc_dfw::Kind::DioRead && dfwCore_.rd_inflight(q.link) + beats > dfwParams_.priv) {
            dfwStats_.rdBorrowIssues++;
        }
        const std::uint64_t tag = emitRead(q.op, units, now);
        const auto kind = dfwCore_.on_issue_read(q.link, beats);
        if (kind == srcfc_dfw::Kind::L15Read) dfwStats_.l15Issues++;
        dfwTxn_.add(tag, q.link, kind, beats);
    }
}

void Biu::issueDfwWrites(Tick now) {
    const std::size_t depth = std::max<std::size_t>(1, dfwParams_.lookahead);
    while (!writeQ_.empty()) {
        const std::size_t limit = std::min(depth, writeQ_.size());
        std::size_t pick = limit;
        for (std::size_t i = 0; i < limit; ++i) {
            const QueuedOp &q = writeQ_[i];
            // Do not bypass an earlier write to the same 64B cache line.
            const std::uint64_t line = q.op.addr >> 6;
            bool conflict = false;
            for (std::size_t j = 0; j < i; ++j) {
                if ((writeQ_[j].op.addr >> 6) == line) {
                    conflict = true;
                    break;
                }
            }
            if (conflict) continue;
            const std::uint32_t beats = std::max<std::uint32_t>(1, (q.op.size + 63) / 64);
            if (!dfwCore_.can_issue_write(q.link, beats)) continue;
            pick = i;
            break;
        }
        if (pick == limit) break;
        QueuedOp q = writeQ_[pick];
        writeQ_.erase(writeQ_.begin() + static_cast<std::ptrdiff_t>(pick));
        const std::uint32_t beats = std::max<std::uint32_t>(1, (q.op.size + 63) / 64);
        if (dfwParams_.wwin && dfwCore_.wr_inflight(q.link) >= dfwParams_.wwin) {
            dfwStats_.wrBorrowIssues++;
        }
        const std::uint64_t tag = emitWrite(q.op, now, /*countStb=*/false);
        dfwCore_.on_issue_write(q.link, beats);
        dfwStats_.wqMax = std::max<std::uint64_t>(dfwStats_.wqMax, dfwCore_.wr_unsent());
        dfwTxn_.add(tag, q.link, srcfc_dfw::Kind::Write, beats);
    }
}

void Biu::dfwTick(fabric::Cycle cycle, Tick now) {
    if (!dfwParams_.enabled) return;
    // ④ END of previous AIC cycle: latch all DAT dfwLevels arrived during [cycle-1, cycle).
    if (cycle > 0) {
        const auto latch = dfwCore_.end_cycle();
        if (latch.busy && dfwStats_.firstBusyNs == 0.0) {
            dfwStats_.firstBusyNs = fabric::ticksToNs(now);
        }
        if (!dfwCore_.invariant_ok()) dfwStats_.poolMismatch++;
    }
    // ① BEGIN of this AIC cycle: prescaler strobe decrements hold[L].
    dfwCore_.begin_cycle();
    for (std::uint32_t l = 0; l < 8; ++l)
        if (dfwCore_.hold(l) > 0) dfwStats_.closedLinkCycles++;
    // ①' v3 stale L1.5 mark timer expiry.
    const std::uint32_t tmo = dfwCore_.expire_timers();
    if (tmo) {
        dfwStats_.l15Timeouts += tmo;
        dfwStats_.markFlips += tmo;
    }
    // ①'' W1: drain write-data beats accepted by NI since last AIC tick.
    while (pendingWriteBeatsSent_ > 0) {
        dfwCore_.on_write_beat_sent();
        --pendingWriteBeatsSent_;
    }
    // ② ISSUE: read and write queues with lookahead 16.
    issueDfwReads(now);
    issueDfwWrites(now);
}

void Biu::onResponse(const TxnPtr &t, Tick now) {
    auto it = inflight_.find(t->tag);
    ASSERT(it != inflight_.end(), "core BIU: response for unknown tag " << t->tag);
    Inflight &f = it->second;
    ctr_.cbusyHist[t->cbusy]++;
    if (cfg_.cbusyEn) throttle_.observe(t->cbusy, now);
    const double latNs = fabric::ticksToNs(now - f.created);
    if (t->opcode == endpoints::DBIDResp || t->opcode == endpoints::CompDBIDResp) {
        ASSERT(f.op.kind != MemOp::Kind::Read, "core BIU: DBIDResp for a read");
        if (dfwParams_.enabled && f.op.kind == MemOp::Kind::Write) {
            const std::uint32_t beats = std::max<std::uint32_t>(1, (f.op.size + 63) / 64);
            dfwCore_.on_write_dbid(beats);
            dfwStats_.wqMax = std::max<std::uint64_t>(dfwStats_.wqMax, dfwCore_.wr_unsent());
        }
        const fabric::PortInfo &pi = *chan_[f.chan].second;
        auto d = endpoints::makeTxn(Channel::DAT, endpoints::NCBWrData, pi.id, t->src, t->tag, f.op.size, f.info);
        d->subChannel =
            static_cast<std::uint8_t>(t->tag % static_cast<std::uint64_t>(pi.subChannels[fabric::idx(Channel::DAT)]));
        submit_(std::move(d), chan_[f.chan].first);
        if (t->opcode == endpoints::DBIDResp || f.op.kind == MemOp::Kind::AtomicLoad) return;
        // CompDBIDResp combines Comp + DBIDResp: complete the write immediately.
        MemOp op = f.op;
        stbUsed_--;
        if (op.kind == MemOp::Kind::Write) {
            ctr_.writesCompleted++;
            if (dfwParams_.enabled) {
                srcfc_dfw::TxnTable::Entry e;
                if (dfwTxn_.on_write_comp(t->tag, e)) dfwCore_.on_write_done(e.link, e.beats);
            }
        } else {
            ctr_.atomicsCompleted++;
        }
        ctr_.bytesWritten += op.size;
        ctr_.writeLatencyNs.add(latNs);
        inflight_.erase(it);
        done_(op, now);
        return;
    }
    MemOp op = f.op;
    if (op.kind == MemOp::Kind::Read) {
        ASSERT(t->opcode == endpoints::CompData, "core BIU: read completed by opcode " << t->opcode);
        readOstd64B_ -= f.units;
        readsInFlight_--;
        ctr_.readsCompleted++;
        ctr_.bytesRead += op.size;
        ctr_.readLatencyNs.add(latNs);
        if (dfwParams_.enabled) {
            while (true) {
                const auto bt = dfwTxn_.on_read_beat(t->tag);
                if (!bt.tracked) break;
                const std::uint32_t lv =
                    (t->dfwSrc == srcfc_dfw::kSrcCocL15) ? 0u : static_cast<std::uint32_t>(t->dfwLevel);
                if (dfwCore_.on_read_beat(bt.e.link, lv, t->dfwSrc)) dfwStats_.markFlips++;
                if (bt.last) {
                    const bool actualL15 = (t->dfwSrc == srcfc_dfw::kSrcCocL15);
                    const bool predL15 = (bt.e.kind == srcfc_dfw::Kind::L15Read);
                    if (actualL15 != predL15) dfwStats_.mispredict++;
                    dfwCore_.on_read_done(bt.e.link, bt.e.kind, bt.e.beats);
                    break;
                }
            }
        }
    } else {
        const std::uint16_t want = op.kind == MemOp::Kind::AtomicLoad ? endpoints::CompData : endpoints::Comp;
        ASSERT(t->opcode == want, "core BIU: write completed by opcode " << t->opcode);
        stbUsed_--;
        if (op.kind == MemOp::Kind::Write) {
            ctr_.writesCompleted++;
            if (dfwParams_.enabled) {
                srcfc_dfw::TxnTable::Entry e;
                if (dfwTxn_.on_write_comp(t->tag, e)) {
                    dfwCore_.on_write_done(e.link, e.beats);
                }
            }
        } else {
            ctr_.atomicsCompleted++;
        }
        ctr_.bytesWritten += op.size;
        ctr_.writeLatencyNs.add(latNs);
    }
    inflight_.erase(it);
    done_(op, now);
}

} // namespace coresim
