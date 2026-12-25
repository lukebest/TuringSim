#include "memsim/coc/Coc.h"
#include "fabric/CalibTrace.h"
#include "memsim/api/Interleave.h"
#include "Utils.h"
#include <algorithm>
#include <limits>

namespace memsim {

using endpoints::Opcode;
using endpoints::ReqInfo;
using endpoints::ReqKind;
using fabric::Channel;
using fabric::Tick;
using fabric::TxnPtr;

namespace {

bool kindOf(std::uint16_t opcode, CocKind &k) {
    switch (opcode) {
    case endpoints::ReadNoSnp:
    case endpoints::ReadShared:
    case endpoints::ReadOnce: k = CocKind::Read; return true;
    case endpoints::WriteNoSnp:
    case endpoints::WriteNoSnpFull:
    case endpoints::MakeUnique: k = CocKind::Write; return true;
    case endpoints::AtomicStore: k = CocKind::AtomicStore; return true;
    case endpoints::AtomicLoad: k = CocKind::AtomicLoad; return true;
    default: return false;
    }
}

Opcode requestOpcode(CocKind k, bool strictOrder) {
    switch (k) {
    case CocKind::Read: return endpoints::ReadNoSnp;
    case CocKind::Write: return strictOrder ? endpoints::WriteNoSnpFull : endpoints::WriteNoSnp;
    case CocKind::AtomicStore: return endpoints::AtomicStore;
    default: return endpoints::AtomicLoad;
    }
}

ReqKind reqKind(CocKind k) {
    switch (k) {
    case CocKind::Read: return ReqKind::Read;
    case CocKind::Write: return ReqKind::Write;
    case CocKind::AtomicStore: return ReqKind::AtomicStore;
    default: return ReqKind::AtomicLoad;
    }
}

} // namespace

Coc::Coc(std::string name, const CocConfig &cfg, std::uint32_t id, std::shared_ptr<const Interleaver> intlv,
         int topDie)
    : TlmEndpoint(std::move(name)), cfg_(cfg), intlv_(std::move(intlv)), topDie_(topDie), id_(id),
      period_(fabric::periodFromGHz(cfg.ghz)) {}

void Coc::start() {
    ASSERT(ports_.size() == static_cast<std::size_t>(cfg_.ringPorts) + 1,
           name() << ": needs " << cfg_.ringPorts << " ring ports and 1 IO port, got " << ports_.size() << " ports");
    ringPorts_ = ports_.size() - 1;
    io_ = ringPorts_;
    upDatFree_.assign(ringPorts_, 0);
    upDatSubRr_.assign(ringPorts_, 0);
    die_ = ports_[0]->info().id.die;
    for (fabric::NocPort *p : ports_)
        ASSERT(p->info().id.die == die_, name() << ": port " << p->info().name << " is not on die " << die_);
    const int routeDie = topDie_ >= 0 ? topDie_ : die_;
    cb_ = makeCoalesceBuffer(cfg_, *kernel_, *this, ctr_, intlv_, routeDie);
}

bool Coc::busy() const { return (cb_ && cb_->busy()) || !down_.empty() || pendingSends() > 0; }

// Lock table occupancy as a 2-bit level: how many of the three watermarks
// (percents of the capacity) the number of entries in use has reached.
std::uint8_t Coc::lockLevel() const {
    const int cap = cb_->lockCapacity();
    if (cap <= 0) return 0;
    const int pct = cb_->lockUsed() * 100 / cap;
    return static_cast<std::uint8_t>((pct >= lockT1_) + (pct >= lockT2_) + (pct >= lockT3_));
}

bool Coc::isRingPort(const fabric::GlobalPortId &id) const {
    for (std::size_t p = 0; p < ringPorts_; p++)
        if (ports_[p]->info().id == id) return true;
    return false;
}

bool Coc::canAccept(const fabric::Transaction &t) {
    if (t.channel != Channel::REQ || t.dst.die == die_ || cb_->canAccept()) return true;
    ctr_.schdBufFull++;
    return false;
}

void Coc::onReceive(TxnPtr t, Tick now) {
    if (t->dst == ports_[io_]->info().id) {
        fromHome(t, now);
        return;
    }
    ctr_.ringRx[fabric::idx(t->channel)]++;
    // The internal carries ordinary requests on the SNP sub-channel when the home
    // partition is even, so an SNP-channel transaction with request payload is a
    // request, not a snoop. Distinguish by payload, not by channel name.
    const bool reqLike = (t->channel == Channel::REQ || t->channel == Channel::SNP) &&
                         t->opcode != endpoints::NCBWrData &&
                         std::static_pointer_cast<ReqInfo>(t->payload) != nullptr;
    if (reqLike && t->dst.die != die_) requestIn(t, now);
    else if (t->opcode == endpoints::NCBWrData && isRingPort(t->dst)) writeDataIn(t, now);
    else
        ASSERT(false, name() << ": unexpected " << fabric::channelName(t->channel) << " opcode " << t->opcode << " from "
                             << t->src.str() << " to " << t->dst.str());
}

// ------------------------------------------------------------- upstream

std::size_t Coc::bestRingPort(const fabric::GlobalPortId &dst) const {
    std::size_t best = 0;
    double bestCost = std::numeric_limits<double>::infinity();
    for (std::size_t p = 0; p < ringPorts_; p++) {
        const double c = ports_[p]->costTo(dst, Channel::DAT);
        if (c >= 0 && c < bestCost) {
            bestCost = c;
            best = p;
        }
    }
    return best;
}

void Coc::requestIn(const TxnPtr &t, Tick now) {
    auto info = std::static_pointer_cast<ReqInfo>(t->payload);
    ASSERT(info, name() << ": request from " << t->src.str() << " carries no ReqInfo");
    auto r = std::make_shared<CocReq>();
    const bool known = kindOf(t->opcode, r->kind);
    ASSERT(known, name() << ": unexpected request opcode " << t->opcode);
    r->id = ++nextReq_;
    r->addr = info->addr;
    r->size = info->size;
    r->requester = t->src;
    r->home = t->dst;
    r->upTag = t->tag;
    r->ringPort = static_cast<int>(bestRingPort(t->src));
    r->datSlot = info->datSlot;
    r->noAlloc = info->noAlloc;
    r->arrived = now;
    switch (r->kind) {
    case CocKind::Read:
        ctr_.readsIn++;
        ctr_.readBytesIn += r->size;
        ctr_.readSizes[r->size]++;
        break;
    case CocKind::Write:
        ctr_.writesIn++;
        ctr_.writeBytesIn += r->size;
        ctr_.writeSizes[r->size]++;
        break;
    default: ctr_.atomicsIn++; break;
    }
    if (cfg_.tagEnable && cfg_.tagAlwaysHit && r->kind == CocKind::Read) {
        ctr_.tagHit++;
        const Tick readyAt = edge(now) + lat(cfg_.rxReqLat + cfg_.cacheRdLat);
        const std::uint8_t src = dfwEnabled_ ? fabric::Transaction::kDfwSrcCocL15 : 0;
        const Tick at = respond(*r, endpoints::CompData, readyAt, 0, 0, src);
        if (dfwEnabled_) dfwL15BeatsMarked_ += std::max<std::uint32_t>(1, (r->size + 63) / 64);
        ctr_.readResidencyNs.add(fabric::ticksToNs(at - r->arrived));
        return;
    }
    if (auto *ct = fabric::CalibTrace::active()) {
        ct->record(now, "COC_RX", die_, id_, r->upTag, 0, t->channel, t->opcode, r->addr, r->size, r->ringPort);
    }
    if (!isRead(r->kind)) {
        const bool fresh = upWrites_.emplace(std::make_pair(r->requester, r->upTag), r).second;
        ASSERT(fresh, name() << ": duplicate write tag " << r->upTag << " from " << r->requester.str());
    }
    cb_->push(std::move(r), now);
}

void Coc::writeDataIn(const TxnPtr &t, Tick now) {
    auto it = upWrites_.find({t->src, t->tag});
    ASSERT(it != upWrites_.end(), name() << ": write data for unknown tag " << t->tag << " from " << t->src.str());
    const CocReqPtr r = it->second;
    upWrites_.erase(it);
    DownState &st = down_.at(r->downId);
    st.dataIn++;
    maybeSendWriteData(st, edge(now) + lat(cfg_.rxDatLat));
}

Tick Coc::datSlot(Tick &freeAt, Tick base, std::uint32_t bytes) const {
    const std::uint32_t fb = cfg_.datFlitBytes();
    const std::uint32_t flits = std::max<std::uint32_t>(1, (bytes + fb - 1) / fb);
    const auto cycles = static_cast<Tick>((flits + cfg_.datFlitsPerCycle - 1) / cfg_.datFlitsPerCycle);
    const Tick start = std::max(edge(base), freeAt);
    freeAt = start + cycles * period_;
    return start;
}

Tick Coc::respond(const CocReq &m, Opcode op, Tick base, std::uint8_t cbusy, std::uint8_t dfwLevel,
                  std::uint8_t dfwSrc) {
    const auto p = static_cast<std::size_t>(m.ringPort);
    const fabric::PortInfo &pi = ports_[p]->info();
    TxnPtr r;
    Tick at;
    if (op == endpoints::CompData) {
        r = endpoints::makeTxn(Channel::DAT, op, pi.id, m.requester, m.upTag, m.size);
        const std::uint8_t subs = static_cast<std::uint8_t>(std::max(1, pi.subChannels[fabric::idx(Channel::DAT)]));
        if (m.datSlot >= 0) {
            r->subChannel = static_cast<std::uint8_t>(static_cast<std::uint64_t>(m.datSlot) % subs);
        } else {
            r->subChannel = upDatSubRr_[p];
            upDatSubRr_[p] = static_cast<std::uint8_t>((upDatSubRr_[p] + 1) % subs);
        }
        at = datSlot(upDatFree_[p], base, m.size) + lat(cfg_.txDatLat);
    } else {
        r = endpoints::makeTxn(Channel::RSP, op, pi.id, m.requester, m.upTag, 0);
        at = edge(base) + lat(cfg_.txRspLat);
    }
    r->cbusy = cbusy;
    r->dfwLevel = dfwLevel;
    r->dfwSrc = dfwSrc;
    r->lockLevel = dfwLockLevel_ ? lockLevel() : 0;
    if (dfwLockLevel_) dfwLockLv_[std::min<std::uint32_t>(r->lockLevel, 3)]++;
    ctr_.ringTx[fabric::idx(r->channel)]++;
    if (auto *ct = fabric::CalibTrace::active()) {
        const auto &ioId = ports_[io_]->info().id;
        const std::uint64_t globDown =
            (static_cast<std::uint64_t>(ioId.die) << 48) |
            (static_cast<std::uint64_t>(ioId.port & 0xFFFFu) << 32) |
            m.downId;
        ct->record(at, "COC_TX_UP", die_, id_, m.upTag, globDown, r->channel, op, m.addr, m.size, cbusy);
    }
    submit(std::move(r), at, p);
    return at;
}

// ------------------------------------------------------------- buffer host

void Coc::onGrant(const CocReq &req, const DownReqPtr &down, Tick when) {
    DownState &st = down_[down->id];
    if (!st.down) {
        st.down = down;
        st.info = std::make_shared<ReqInfo>();
        st.info->requestId = down->id;
        st.info->size = down->size;
        st.info->kind = reqKind(down->kind);
        st.info->addr = down->addr;
    }
    if (auto *ct = fabric::CalibTrace::active()) {
        const auto &ioId = ports_[io_]->info().id;
        const std::uint64_t globDown =
            (static_cast<std::uint64_t>(ioId.die) << 48) |
            (static_cast<std::uint64_t>(ioId.port & 0xFFFFu) << 32) |
            down->id;
        ct->record(when, "COC_MERGE", die_, id_, req.upTag, globDown, Channel::REQ,
                   requestOpcode(down->kind, cfg_.strictOrderEn), req.addr, req.size,
                   static_cast<std::int64_t>(down->members.size()));
    }
    if (!isRead(req.kind)) {
        const Opcode rspOp = (cfg_.strictOrderEn && req.kind == CocKind::Write) ? endpoints::CompDBIDResp
                                                                                : endpoints::DBIDResp;
        const Tick at = respond(req, rspOp, when, lastDownCbusy_);
        if (rspOp == endpoints::CompDBIDResp)
            ctr_.writeResidencyNs.add(fabric::ticksToNs(at - req.arrived));
    }
}

void Coc::onIssue(const DownReqPtr &down, Tick when) {
    DownState &st = down_.at(down->id);
    const fabric::GlobalPortId ioId = ports_[io_]->info().id;
    fabric::GlobalPortId dst = down->home;
    st.info->origRequester = ioId;
    st.info->origTag = down->id;
    st.info->remoteHome = fabric::GlobalPortId{};
    st.info->noAlloc = down->noAlloc;
    if (proxyRouter_ && localBottomDie_ >= 0 && down->home.die != localBottomDie_) {
        const fabric::GlobalPortId proxy = proxyRouter_(down->home);
        if (proxy.valid()) {
            st.info->remoteHome = down->home;
            dst = proxy;
        }
    }
    Channel ch = Channel::REQ;
    if (cfg_.topUseSnpForReq && intlv_) {
        // Measured on the internal model: COC picks the sub-channel from
        // m_local3DioPortId = daw(addr, routeDie).ioPortId (0 -> SNP, 1 -> REQ),
        // which splits each COC's (p, p+8) pair 50/50 between REQ and SNP.
        const int routeDie = topDie_ >= 0 ? topDie_ : die_;
        try {
            ch = (intlv_->daw(down->addr, routeDie).ioPortId & 1) ? Channel::REQ : Channel::SNP;
        } catch (const std::exception &) {
            ch = Channel::REQ;
        }
    }
    auto t = endpoints::makeTxn(ch, requestOpcode(down->kind, cfg_.strictOrderEn), ioId, dst, down->id, 0, st.info);
    if (cfg_.strictOrderEn && down->kind == CocKind::Write && !down->members.empty()) {
        t->traceSrc = down->members.front()->requester;
    }
    switch (down->kind) {
    case CocKind::Read:
        ctr_.readsOut++;
        ctr_.readBytesOut += down->size;
        break;
    case CocKind::Write:
        ctr_.writesOut++;
        ctr_.writeBytesOut += down->size;
        break;
    default: ctr_.atomicsOut++; break;
    }
    ctr_.ioTx[fabric::idx(ch)]++;
    if (auto *ct = fabric::CalibTrace::active()) {
        const auto &ioId = ports_[io_]->info().id;
        const std::uint64_t globDown =
            (static_cast<std::uint64_t>(ioId.die) << 48) |
            (static_cast<std::uint64_t>(ioId.port & 0xFFFFu) << 32) |
            down->id;
        ct->record(when + lat(cfg_.txReqLat), "COC_TX_IO", die_, id_, 0, globDown, ch, t->opcode,
                   down->addr, down->size, static_cast<std::int64_t>(down->members.size()));
    }
    submit(std::move(t), when + lat(cfg_.txReqLat), io_);
}

bool Coc::canIssue() const { return canIssue(false); }

bool Coc::canIssue(bool useSnp) const {
    const Channel ch = useSnp ? Channel::SNP : Channel::REQ;
    return adapters_[io_]->effectivePending(ch, kernel_->now()) < static_cast<std::size_t>(cfg_.ioSendWindow);
}

// ------------------------------------------------------------- downstream

void Coc::maybeSendWriteData(DownState &st, Tick base) {
    if (st.dataSent || !st.dbid || st.dataIn < st.down->members.size()) return;
    const fabric::PortInfo &io = ports_[io_]->info();
    auto d = endpoints::makeTxn(Channel::DAT, endpoints::NCBWrData, io.id, st.dbidSrc, st.down->id, st.down->size,
                                st.info);
    d->subChannel = static_cast<std::uint8_t>(st.down->id %
                                              static_cast<std::uint64_t>(io.subChannels[fabric::idx(Channel::DAT)]));
    const Tick at = datSlot(downDatFree_, base, st.down->size) + lat(cfg_.txDatLat);
    ctr_.ioTx[fabric::idx(Channel::DAT)]++;
    st.dataSent = true;
    const std::uint64_t doneId = st.down->id;
    const bool retireNow = cfg_.strictOrderEn && st.down->kind == CocKind::Write;
    submit(std::move(d), at, io_);
    if (retireNow) {
        // Keep the lock-table/schedule entry occupied until NCBWrData is actually
        // emitted onto the IO link so write bursts cannot outrun downDatFree_ and
        // overflow the HA's merge/lock buffers.
        const Tick retAt = std::max(at, kernel_->now());
        kernel_->scheduleAt(retAt, [this, doneId, retAt] {
            if (down_.erase(doneId)) cb_->retire(doneId, retAt);
        });
    }
}

void Coc::fromHome(const TxnPtr &t, Tick now) {
    ctr_.ioRx[fabric::idx(t->channel)]++;
    lastDownCbusy_ = t->cbusy;
    auto it = down_.find(t->tag);
    ASSERT(it != down_.end(), name() << ": response for unknown downstream request " << t->tag);
    DownState &st = it->second;
    const DownReq &d = *st.down;
    if (auto *ct = fabric::CalibTrace::active()) {
        const auto &ioId = ports_[io_]->info().id;
        const std::uint64_t globDown =
            (static_cast<std::uint64_t>(ioId.die) << 48) |
            (static_cast<std::uint64_t>(ioId.port & 0xFFFFu) << 32) |
            d.id;
        ct->record(now, "COC_RX_IO", die_, id_, 0, globDown, t->channel, t->opcode, d.addr, t->sizeBytes, t->cbusy);
    }
    const int rx = t->channel == Channel::DAT ? cfg_.rxDatLat : cfg_.rxRspLat;
    const Tick base = edge(now) + lat(rx);
    if (t->opcode == endpoints::DBIDResp || t->opcode == endpoints::CompDBIDResp) {
        ASSERT(!isRead(d.kind), name() << ": DBIDResp for a read");
        st.dbid = true;
        // For remote writes via proxy HA, CompDBIDResp payload carries remoteHome for direct DCT data.
        auto rinfo = std::static_pointer_cast<ReqInfo>(t->payload);
        st.dbidSrc = (rinfo && rinfo->remoteHome.valid()) ? rinfo->remoteHome : t->src;
        maybeSendWriteData(st, base);
        return;
    }
    const Opcode want = d.kind == CocKind::Read || d.kind == CocKind::AtomicLoad ? endpoints::CompData : endpoints::Comp;
    ASSERT(t->opcode == want, name() << ": downstream request " << d.id << " completed by opcode " << t->opcode);
    if (cfg_.strictOrderEn && d.kind == CocKind::Read &&
        (localBottomDie_ < 0 || t->src.die == localBottomDie_)) {
        const int rspSubs = std::max(1, ports_[io_]->info().subChannels[fabric::idx(Channel::RSP)]);
        auto ack = endpoints::makeTxn(Channel::RSP, endpoints::CompAck, ports_[io_]->info().id, t->src, d.id, 0);
        ack->addr = d.addr;
        ack->subChannel = static_cast<std::uint8_t>(d.id % static_cast<std::uint64_t>(rspSubs));
        ctr_.ioTx[fabric::idx(Channel::RSP)]++;
        submit(std::move(ack), base + lat(cfg_.txRspLat), io_);
    }
    for (const CocReqPtr &m : d.members) {
        const std::uint8_t dlv = dfwEnabled_ ? t->dfwLevel : 0;
        const Tick at = respond(*m, want, base, t->cbusy, dlv, 0);
        (isRead(m->kind) ? ctr_.readResidencyNs : ctr_.writeResidencyNs).add(fabric::ticksToNs(at - m->arrived));
    }
    const std::uint64_t id = d.id;
    down_.erase(it);
    cb_->retire(id, now);
}

// ------------------------------------------------------------- factory

std::unique_ptr<fabric::Endpoint> createCocNode(const MemParams &params, std::uint32_t cocId, ICocNode **out,
                                                std::shared_ptr<const Interleaver> intlv, int topDie) {
    const CocConfig cfg = CocConfig::from(params);
    if (intlv && intlv->granule() != cfg.interleaveBytes)
        throw std::runtime_error("coc param 'p_interleave_size' must equal the DAW interleave granule");
    auto c = std::make_unique<Coc>("coc" + std::to_string(cocId), cfg, cocId, std::move(intlv), topDie);
    if (out) *out = c.get();
    return c;
}

} // namespace memsim
