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
    : cfg_(cfg), amap_(amap), ctr_(ctr), throttle_(cfg, corePeriod, ctr) {}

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
    t->subChannel = static_cast<std::uint8_t>(tag % static_cast<std::uint64_t>(pi.subChannels[fabric::idx(Channel::REQ)]));
    return t;
}

void Biu::issueReads(Tick now) {
    while (!readQ_.empty()) {
        const MemOp &op = readQ_.front();
        const int units = static_cast<int>((op.size + 63) / 64);
        if (readsInFlight_ >= cfg_.robDepth) break;
        if (readOstd64B_ + units > cfg_.readOstd64B) break;
        // A single request always fits, so a tiny waterline cannot deadlock.
        if (cfg_.cbusyEn && readOstd64B_ > 0 && readOstd64B_ + units > throttle_.limit(now)) {
            ctr_.throttleStalls++;
            break;
        }
        const std::uint64_t tag = nextTag_++;
        Inflight f;
        f.op = op;
        f.chan = channelOf(op.addr);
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
        (f.chan ? ctr_.requestsPort1 : ctr_.requestsPort0)++;
        readOstd64B_ += units;
        readsInFlight_++;
        ctr_.maxReadOstd64B = std::max<std::int64_t>(ctr_.maxReadOstd64B, readOstd64B_);
        ctr_.readsIssued++;
        if (op.partial) ctr_.partialRequests++;
        inflight_.emplace(tag, std::move(f));
        readQ_.pop_front();
    }
}

void Biu::pushWrite(const MemOp &op, Tick now) {
    ASSERT(canAcceptWrite(), "store buffer full");
    const std::uint64_t tag = nextTag_++;
    Inflight f;
    f.op = op;
    f.chan = channelOf(op.addr);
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
    (f.chan ? ctr_.requestsPort1 : ctr_.requestsPort0)++;
    stbUsed_++;
    ctr_.maxStoreBuffer = std::max<std::int64_t>(ctr_.maxStoreBuffer, stbUsed_);
    if (op.kind == MemOp::Kind::Write) ctr_.writesIssued++;
    else ctr_.atomicsIssued++;
    if (op.partial) ctr_.partialRequests++;
    inflight_.emplace(tag, std::move(f));
}

void Biu::onResponse(const TxnPtr &t, Tick now) {
    auto it = inflight_.find(t->tag);
    ASSERT(it != inflight_.end(), "core BIU: response for unknown tag " << t->tag);
    Inflight &f = it->second;
    ctr_.cbusyHist[t->cbusy]++;
    if (cfg_.cbusyEn) throttle_.observe(t->cbusy, now);
    const double latNs = fabric::ticksToNs(now - f.created);
    if (t->opcode == endpoints::DBIDResp) {
        ASSERT(f.op.kind != MemOp::Kind::Read, "core BIU: DBIDResp for a read");
        const fabric::PortInfo &pi = *chan_[f.chan].second;
        auto d = endpoints::makeTxn(Channel::DAT, endpoints::NCBWrData, pi.id, t->src, t->tag, f.op.size, f.info);
        d->subChannel =
            static_cast<std::uint8_t>(t->tag % static_cast<std::uint64_t>(pi.subChannels[fabric::idx(Channel::DAT)]));
        submit_(std::move(d), chan_[f.chan].first);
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
    } else {
        const std::uint16_t want = op.kind == MemOp::Kind::AtomicLoad ? endpoints::CompData : endpoints::Comp;
        ASSERT(t->opcode == want, "core BIU: write completed by opcode " << t->opcode);
        stbUsed_--;
        if (op.kind == MemOp::Kind::Write) ctr_.writesCompleted++;
        else ctr_.atomicsCompleted++;
        ctr_.bytesWritten += op.size;
        ctr_.writeLatencyNs.add(latNs);
    }
    inflight_.erase(it);
    done_(op, now);
}

} // namespace coresim
