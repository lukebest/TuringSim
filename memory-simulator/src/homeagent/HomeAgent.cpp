// TLM Home Agent: event driven, pipeline decisions on HHA clock edges.
// Nothing ticks while idle: every state change schedules the next cycle in
// which something can make progress (same scheme as the COC buffer).
#include "memsim/homeagent/HomeAgent.h"
#include "fabric/CalibTrace.h"
#include "Utils.h"
#include "memsim/l2buffer/L2Buffer.h"
#include <algorithm>
#include <bitset>

namespace memsim {

using endpoints::Opcode;
using endpoints::ReqInfo;
using fabric::Channel;
using fabric::Cycle;
using fabric::Tick;
using fabric::TxnPtr;

namespace {
int popcount(std::uint32_t m) { return static_cast<int>(std::bitset<32>(m).count()); }
} // namespace

namespace {
// The HA's sub-models de-interleave on the addresses one HHA sees.
HaConfig withInterleave(HaConfig c, const Interleaver *i) {
    if (!i) return c;
    c.l2b.l2BufNum = i->hhaNum();
    c.l2b.intlvLog = i->intlvLog();
    c.hbm.deintlvWays = i->hhaNum() * c.dmcCount();
    return c;
}
int log2Of(std::uint32_t v) {
    int b = 0;
    while ((std::uint32_t(1) << b) < v) b++;
    return b;
}
} // namespace

HomeAgent::HomeAgent(std::string name, const HaConfig &cfg, std::uint32_t id, std::shared_ptr<const Interleaver> intlv)
    : TlmEndpoint(std::move(name)), intlv_(std::move(intlv)), cfg_(withInterleave(cfg, intlv_.get())), id_(id),
      period_(fabric::periodFromGHz(cfg.ghz)), pq_(cfg.protocolQueue, cfg.pipelines), lock_(cfg.lockTable),
      merge_(cfg.mergeBuffer),
      tags_(cfg.l2Count, cfg.dirSets, cfg.tagWays, cfg.sectors, intlv_ ? intlv_->hhaNum() : 0,
            intlv_ ? intlv_->intlvLog() : 9, log2Of(cfg.cachelineBytes)),
      pipeFree_(static_cast<std::size_t>(cfg.pipelines), 0) {}

void HomeAgent::start() {
    ASSERT(ports_.size() == 1, name() << ": an HA binds exactly one ring port, got " << ports_.size());
    const fabric::PortInfo &pi = ports_[0]->info();
    // hha_core.cpp:969-980: the TX slots run at the NoC period unless the NoC
    // is at least as fast as the HHA, i.e. at the slower of the two clocks.
    txPeriod_ = std::max(pi.nocDomain.period, period_);
    const int rspSubs = std::max(1, std::min(pi.subChannels[fabric::idx(Channel::RSP)], cfg_.subPorts[1]));
    const int datSubs = std::max(1, pi.subChannels[fabric::idx(Channel::DAT)]);
    rspFree_.assign(static_cast<std::size_t>(rspSubs), 0);
    datFree_.assign(static_cast<std::size_t>(datSubs), 0);
    datLimiter_.assign(static_cast<std::size_t>(datSubs),
                       RateLimiter(cfg_.txDatLimit, cfg_.txDatLimitBytesPerCycle, cfg_.txDatLimitThreshold));
    l2_ = cfg_.l2Model == HaConfig::L2Model::Stub ? makeL2BufferStub(cfg_, *kernel_, ctr_)
                                                  : makeL2Buffer(cfg_.l2b, *kernel_, ctr_.l2b);
    if (cfg_.dmcModel == HaConfig::DmcModel::Hbm) {
        hbm_ = makeHbm(cfg_.hbm, *kernel_, ctr_.hbm, cfg_.dmcCount());
        for (int i = 0; i < hbm_->channels(); i++) dmc_.push_back(&hbm_->channel(i));
    } else {
        for (int i = 0; i < cfg_.dmcCount(); i++) {
            dmcStubs_.push_back(makeDmcStub(cfg_, *kernel_, ctr_));
            dmc_.push_back(dmcStubs_.back().get());
        }
    }
}

bool HomeAgent::busy() const {
    if (!reqs_.empty() || !proxyReqs_.empty() || !earlyWriteData_.empty() || writebacks_ > 0 || pendingSends() > 0 ||
        (l2_ && l2_->busy()))
        return true;
    for (const IDmc *d : dmc_)
        if (d->busy()) return true;
    return false;
}

// ------------------------------------------------------------- helpers

std::uint32_t HomeAgent::sectorMask(std::uint64_t line, std::uint64_t addr, std::uint32_t size) const {
    const std::uint64_t base = line * lineBytes();
    const std::uint64_t lo = std::max(addr, base);
    const std::uint64_t hi = std::min(addr + std::max<std::uint32_t>(size, 1), base + lineBytes());
    if (hi <= lo) return 0;
    const std::uint64_t sb = cfg_.sectorBytes();
    const auto first = static_cast<int>((lo - base) / sb), last = static_cast<int>((hi - 1 - base) / sb);
    std::uint32_t m = 0;
    for (int s = first; s <= last; s++) m |= 1u << s;
    return m;
}

// Shared Interleaver: the pipeline / DMC channel follows the DAW symIdDMC
// (DawResult::haPipId, answers 一.6), not the (pa>>9)%pipes bank-hash
// intermediate that peekAddrBank uses internally.
// Stand-alone: the addresses one HA sees are already interleaved over all
// HAs, so the low line bits are not uniform; hash them.
int HomeAgent::pipeOf(std::uint64_t addr) const {
    if (intlv_) return intlv_->daw(addr).haPipId % cfg_.pipelines;
    const std::uint64_t line = addr / lineBytes();
    const std::uint64_t h = (line * 0x9E3779B97F4A7C15ULL) >> 32;
    return static_cast<int>(h % static_cast<std::uint64_t>(cfg_.pipelines));
}

IDmc &HomeAgent::dmcOf(std::uint64_t line) {
    const auto dmcs = dmc_.size(), pipes = static_cast<std::size_t>(cfg_.pipelines);
    const auto pipe = static_cast<std::size_t>(pipeOf(line * lineBytes()));
    if (dmcs >= pipes) {
        const std::size_t per = dmcs / pipes;
        return *dmc_[pipe * per + static_cast<std::size_t>(line % per)];
    }
    return *dmc_[pipe % dmcs];
}

// ------------------------------------------------------------- rx

bool HomeAgent::canAccept(const fabric::Transaction &t) {
    if (t.channel != Channel::REQ && t.channel != Channel::SNP) return true;
    const int rxCap = cfg_.ingressBufDepth > 0 ? std::min(cfg_.rxReqDepth, cfg_.ingressBufDepth) : cfg_.rxReqDepth;
    const bool rxOk = static_cast<int>(rx_.size()) < rxCap;
    const bool datOk = cfg_.datBufSize <= 0 || static_cast<int>(reqs_.size()) < cfg_.datBufSize;
    if (rxOk && datOk) return true;
    ctr_.rxFull++;
    // RetryMany (hha_core.cpp:17422): a requester refused at least
    // p_retry_many_cnt_threshold times for p_retry_many_timeout_cycle_threshold
    // HHA cycles is flagged once. CHI-lite has no RETRY, so a refusal is a
    // back-pressured delivery attempt.
    Refusal &f = refused_[t.src];
    const Tick now = kernel_->now();
    if (f.count++ == 0) f.first = now;
    if (!f.flagged && f.count >= cfg_.retryManyCnt &&
        now - f.first >= static_cast<Tick>(cfg_.retryManyTimeoutCycles) * period_) {
        f.flagged = true;
        ctr_.retryManyTimeout++;
    }
    return false;
}

void HomeAgent::onReceive(TxnPtr t, Tick now) {
    ctr_.chiRx[fabric::idx(t->channel)]++;
    if (t->channel == Channel::REQ || t->channel == Channel::SNP) requestIn(t, now);
    else if (t->channel == Channel::RSP) rspIn(t, now);
    else if (t->opcode == endpoints::NCBWrData) writeDataIn(t, now);
    else
        ASSERT(false, name() << ": unexpected " << fabric::channelName(t->channel) << " opcode " << t->opcode << " from "
                             << t->src.str());
}

void HomeAgent::requestIn(const TxnPtr &t, Tick now) {
    auto info = std::static_pointer_cast<ReqInfo>(t->payload);
    ASSERT(info, name() << ": request from " << t->src.str() << " carries no ReqInfo");
    Kind kind = Kind::Read;
    switch (t->opcode) {
    case endpoints::ReadNoSnp:
    case endpoints::ReadShared:
    case endpoints::ReadOnce: kind = Kind::Read; break;
    case endpoints::WriteNoSnp:
    case endpoints::WriteNoSnpFull:
    case endpoints::MakeUnique: kind = Kind::Write; break;
    case endpoints::AtomicStore: kind = Kind::AtomicStore; break;
    case endpoints::AtomicLoad: kind = Kind::AtomicLoad; break;
    default: ASSERT(false, name() << ": unexpected request opcode " << t->opcode);
    }
    if (info->remoteHome.valid() && info->remoteHome != ports_[0]->info().id) {
        proxyForward(t, info, kind, now);
        return;
    }
    Req r;
    r.kind = kind;
    r.id = ++nextId_;
    r.addr = info->addr;
    r.size = info->size;
    r.src = t->src;
    r.tag = t->tag;
    r.isD2d = (t->opcode == endpoints::ReadShared || t->opcode == endpoints::MakeUnique);
    r.dataPeer = (r.isD2d && info->origRequester.valid()) ? info->origRequester : t->src;
    r.dataTag = (r.isD2d && info->origRequester.valid()) ? info->origTag : t->tag;
    r.datSlot = info->datSlot;
    r.pipe = pipeOf(r.addr);
    r.lineB = r.addr / lineBytes();
    r.lineE = (r.addr + std::max<std::uint32_t>(r.size, 1) + lineBytes() - 1) / lineBytes();
    r.arrived = now;
    r.rxReady = cfg_.reqLatRingToRx > 1 ? now + static_cast<Tick>(cfg_.reqLatRingToRx - 1) * period_ : now;
    if (auto *ct = fabric::CalibTrace::active()) {
        const std::uint64_t globTx =
            (static_cast<std::uint64_t>(r.src.die) << 48) |
            (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
            static_cast<std::uint32_t>(r.tag);
        ct->record(now, "HA_RX", ports_[0]->info().id.die, id_, globTx, r.id, t->channel, t->opcode, r.addr, r.size,
                   r.pipe);
    }
    switch (r.kind) {
    case Kind::Read:
        ctr_.readsIn++;
        ctr_.readBytes += r.size;
        break;
    case Kind::Write:
        ctr_.writesIn++;
        ctr_.writeBytes += r.size;
        break;
    default: ctr_.atomicsIn++; break;
    }
    refused_.erase(r.src);
    rx_.push_back(r.id);
    reqs_.emplace(r.id, r);
    kick(r.rxReady);
}

void HomeAgent::proxyForward(const TxnPtr &t, const std::shared_ptr<ReqInfo> &info, Kind kind, Tick now) {
    const fabric::PortInfo &pi = ports_[0]->info();
    // Separate proxy ReqID namespace from COC down.id so (srcid, txnid) does not collide in traces.
    const std::uint64_t ptag = (1ULL << 24) + (++nextId_);
    proxyReqs_.emplace(ptag, ProxyReq{info->remoteHome, t->src, t->tag, kind});
    const Tick base = edge(now) + period_;

    if (kind == Kind::Write) {
        // Send CompDBIDResp immediately to COC with remoteHome so NCBWrData goes directly via SLLC (DCT).
        auto rspInfo = std::make_shared<ReqInfo>();
        rspInfo->remoteHome = info->remoteHome;
        rspInfo->addr = info->addr;
        rspInfo->size = info->size;
        sendRspTo(t->src, t->tag, endpoints::CompDBIDResp, base, std::move(rspInfo));
    }

    auto fwdInfo = std::make_shared<ReqInfo>(*info);
    fwdInfo->remoteHome = fabric::GlobalPortId{};
    Channel ch = Channel::REQ;
    if (cfg_.d2dUseSnpChannel) {
        const int pipeBit = intlv_ ? (intlv_->daw(info->addr).haPipId & 1)
                                   : static_cast<int>((info->addr >> 9) & 1ULL);
        if (pipeBit == 1) ch = Channel::SNP;
    }
    const Opcode op = kind == Kind::Read ? endpoints::ReadShared : endpoints::MakeUnique;
    auto fwd = endpoints::makeTxn(ch, op, pi.id, info->remoteHome, ptag, 0, std::move(fwdInfo));
    fwd->traceZeroSize = (ch == Channel::SNP);
    Tick &freeSlot = (ch == Channel::SNP) ? snpFree_ : reqFree_;
    const Tick slot = (std::max(base, kernel_->now()) + txPeriod_ - 1) / txPeriod_ * txPeriod_;
    const Tick at = std::max(slot, freeSlot);
    freeSlot = at + txPeriod_;
    ctr_.chiTx[fabric::idx(ch)]++;
    submit(std::move(fwd), at);
}

void HomeAgent::rspIn(const TxnPtr &t, Tick now) {
    if (t->opcode == endpoints::CompAck) return;
    auto it = proxyReqs_.find(t->tag);
    ASSERT(it != proxyReqs_.end(), name() << ": unexpected RSP opcode " << t->opcode << " tag " << t->tag);
    if (t->opcode == endpoints::RespSepData) {
        sendRspTo(t->src, t->tag, endpoints::CompAck, edge(now) + period_);
        proxyReqs_.erase(it);
        return;
    }
    if (t->opcode == endpoints::Comp) {
        proxyReqs_.erase(it);
        return;
    }
    ASSERT(false, name() << ": unexpected RSP opcode " << t->opcode << " from " << t->src.str());
}

void HomeAgent::writeDataIn(const TxnPtr &t, Tick now) {
    const auto key = std::make_pair(t->src, t->tag);
    auto it = waitData_.find(key);
    if (it == waitData_.end()) {
        if (cfg_.strictOrderEn) {
            earlyWriteData_[key] = now;
            return;
        }
        ASSERT(false, name() << ": write data for unknown tag " << t->tag << " from " << t->src.str());
    }
    const std::uint64_t id = it->second;
    waitData_.erase(it);
    Req &r = reqs_.at(id);
    const Tick base = edge(now) + static_cast<Tick>(1 + cfg_.datLatRingToRx + cfg_.txLatDirectL2) * period_; // rx DAT buffer
    if (r.kind == Kind::Write) {
        r.ready = base;
        writeL2(id);
    } else {
        // Atomics read-modify-write: the old data must be in the L2 first.
        fetch(id, base, true, true, &HomeAgent::writeL2);
    }
}

// ------------------------------------------------------------- pipeline

void HomeAgent::kick(Tick now) {
    const Cycle c = std::max(now / period_ + 1, lastPump_ + 1);
    if (!wakeups_.insert(c).second) return;
    kernel_->scheduleAt(c * period_, [this, c] {
        wakeups_.erase(c);
        pump(c);
    });
}

void HomeAgent::pump(Cycle c) {
    if (c <= lastPump_) return;
    lastPump_ = c;
    bool again = false;

    // 1. rx REQ buffer -> protocol queue (p_ingress_queue_num per cycle).
    for (int n = 0; n < cfg_.ingressQueues && !rx_.empty(); n++) {
        const Tick rdy = reqs_.at(rx_.front()).rxReady;
        if (rdy >= c * period_) {
            kick(rdy);
            break;
        }
        if (pq_.full()) {
            ctr_.pqFull++;
            break;
        }
        const std::uint64_t id = rx_.front();
        rx_.pop_front();
        pq_.push(reqs_.at(id).pipe, id);
    }
    ctr_.pqPeak = std::max<std::int64_t>(ctr_.pqPeak, pq_.peak());
    if (!rx_.empty() && !pq_.full() && reqs_.at(rx_.front()).rxReady < c * period_) again = true;

    // 2. Each pipeline starts at most one request per cycle.
    for (int p = 0; p < cfg_.pipelines; p++) {
        auto &q = pq_.fifo(p);
        if (q.empty()) continue;
        if (pipeFree_[static_cast<std::size_t>(p)] > c) {
            again = true;
            continue;
        }
        const std::uint64_t id = q.front();
        Req &r = reqs_.at(id);
        if (cfg_.missBufCapacity > 0 && r.kind == Kind::Read && missInFlight_ >= cfg_.missBufCapacity) {
            continue;
        }
        if (const std::uint64_t owner = lock_.conflict(r.lineB, r.lineE)) {
            // Same line in flight: park on the owner, keep the queue slot.
            q.pop_front();
            lock_.park(owner, id);
            ctr_.lockConflicts++;
            pipeFree_[static_cast<std::size_t>(p)] = c + 1;
            again = again || !q.empty();
            continue;
        }
        if (lock_.full()) {
            ctr_.lockFull++; // retried when an entry is released
            continue;
        }
        q.pop_front();
        pq_.release();
        lock_.lock(id, r.lineB, r.lineE);
        ctr_.lockPeak = std::max<std::int64_t>(ctr_.lockPeak, lock_.peak());
        pipeFree_[static_cast<std::size_t>(p)] = c + 1;
        dispatch(r, c);
        again = again || !q.empty();
    }
    if (!rx_.empty() && !pq_.full() && reqs_.at(rx_.front()).rxReady < c * period_) again = true;
    if (again) kick(c * period_);
}

void HomeAgent::dispatch(Req &r, Cycle c) {
    const int pipeLat = cfg_.pipelineDepth + cfg_.pipeline2Delay;
    const Tick at = (c + cfg_.tagLatency + pipeLat + cfg_.txLatDirectL2) * period_;
    if (r.kind == Kind::Read) {
        fetch(r.id, at, cfg_.l2AllocOnReadMiss, true, &HomeAgent::readReady);
        return;
    }
    // Writes and atomics need a merge buffer entry before DBIDResp.
    if (mergeWait_.empty() && !merge_.full()) {
        grantMerge(r, (c + pipeLat) * period_);
    } else {
        ctr_.mergeFull++;
        mergeWait_.push_back(r.id);
    }
}

void HomeAgent::grantMerge(Req &r, Tick when) {
    merge_.alloc();
    ctr_.mergePeak = std::max<std::int64_t>(ctr_.mergePeak, merge_.peak());
    const auto key = std::make_pair(r.dataPeer, r.dataTag);
    if (r.isD2d) {
        auto early = earlyWriteData_.find(key);
        if (early != earlyWriteData_.end()) {
            const Tick arr = early->second;
            earlyWriteData_.erase(early);
            r.ready = std::max(when, edge(arr) + static_cast<Tick>(1 + cfg_.datLatRingToRx + cfg_.txLatDirectL2) * period_);
            writeL2(r.id);
            return;
        }
        waitData_.emplace(key, r.id);
        return;
    }
    waitData_.emplace(key, r.id);
    const Opcode op = (cfg_.strictOrderEn && r.kind == Kind::Write) ? endpoints::CompDBIDResp : endpoints::DBIDResp;
    Tick rspAt = when;
    if (cfg_.strictOrderEn && r.kind == Kind::Write && (cfg_.txLatDirectL2 > 0 || cfg_.datLatRingToRx > 0))
        rspAt += static_cast<Tick>(cfg_.txLatDirectL2 + 1 + cfg_.datLatRingToRx) * period_;
    const Tick rspSent = sendRsp(r, op, rspAt);
    if (auto *ct = fabric::CalibTrace::active()) {
        const std::uint64_t globTx =
            (static_cast<std::uint64_t>(r.src.die) << 48) |
            (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
            static_cast<std::uint32_t>(r.tag);
        ct->record(rspSent, "HA_TX", ports_[0]->info().id.die, id_, globTx, r.id, Channel::RSP, op, r.addr, r.size, 0);
    }
}

void HomeAgent::fetch(std::uint64_t id, Tick when, bool fill, bool readHits, Next next) {
    Req &r = reqs_.at(id);
    r.pending = 1; // guard: `next` runs once all accesses below completed
    r.ready = when;
    bool anyMiss = false;
    std::uint32_t hitBytes = 0;
    for (std::uint64_t line = r.lineB; line < r.lineE; line++) {
        const std::uint32_t mask = sectorMask(line, r.addr, r.size);
        const std::uint32_t miss = tags_.missing(line, mask);
        hitBytes += static_cast<std::uint32_t>(popcount(mask & ~miss)) * cfg_.sectorBytes();
        if (!miss) continue;
        anyMiss = true;
        r.pending++;
        const std::uint32_t bytes = static_cast<std::uint32_t>(popcount(miss)) * cfg_.sectorBytes();
        if (auto *ct = fabric::CalibTrace::active()) {
            const std::uint64_t globTx =
                (static_cast<std::uint64_t>(r.src.die) << 48) |
                (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
                static_cast<std::uint32_t>(r.tag);
            ct->record(when, "HA_DMC_ISSUE", ports_[0]->info().id.die, id_, globTx, id, Channel::REQ,
                       endpoints::ReadNoSnp, line * lineBytes(), bytes, r.pipe);
        }
        dmcIssue(IDmc::Op::Read, line * lineBytes(), bytes, when,
                          [this, id, line, miss, bytes, fill, next](Tick at) {
                              if (auto *ct = fabric::CalibTrace::active()) {
                                  const Req &rq = reqs_.at(id);
                                  const std::uint64_t globTx =
                                      (static_cast<std::uint64_t>(rq.src.die) << 48) |
                                      (static_cast<std::uint64_t>(rq.src.port & 0xFFFFu) << 32) |
                                      static_cast<std::uint32_t>(rq.tag);
                                  ct->record(at, "HA_DMC_DONE", ports_[0]->info().id.die, id_, globTx, id,
                                             Channel::DAT, endpoints::CompData, line * lineBytes(), bytes, rq.pipe);
                              }
                              if (fill) {
                                  // Refill through the HHA into its L2Buffer (doc 07 2.2),
                                  // off the critical path of the response.
                                  fillLine(line, miss, false, at);
                                  l2Write(line * lineBytes(), bytes, at, nullptr);
                              }
                              accessDone(id, at, next);
                          });
    }
    (anyMiss ? ctr_.tagMiss : ctr_.tagHit)++;
    if (auto *ct = fabric::CalibTrace::active()) {
        const std::uint64_t globTx =
            (static_cast<std::uint64_t>(r.src.die) << 48) |
            (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
            static_cast<std::uint32_t>(r.tag);
        ct->record(when, "HA_TAG", ports_[0]->info().id.die, id_, globTx, id, Channel::REQ, endpoints::ReadNoSnp,
                   r.addr, r.size, anyMiss ? 0 : 1);
    }
    if (anyMiss && !r.holdsMissBuf) {
        r.holdsMissBuf = true;
        missInFlight_++;
    }
    if (readHits && hitBytes) {
        r.pending++;
        l2Read(r.addr, hitBytes, when, [this, id, hitBytes, next](Tick at) {
            if (auto *ct = fabric::CalibTrace::active()) {
                const Req &rq = reqs_.at(id);
                const std::uint64_t globTx =
                    (static_cast<std::uint64_t>(rq.src.die) << 48) |
                    (static_cast<std::uint64_t>(rq.src.port & 0xFFFFu) << 32) |
                    static_cast<std::uint32_t>(rq.tag);
                ct->record(at, "HA_L2_DONE", ports_[0]->info().id.die, id_, globTx, id, Channel::DAT,
                           endpoints::CompData, rq.addr, hitBytes, rq.pipe);
            }
            accessDone(id, at, next);
        });
    }
    kernel_->scheduleAt(std::max(when, kernel_->now()), [this, id, when, next] { accessDone(id, when, next); });
}

void HomeAgent::accessDone(std::uint64_t id, Tick at, Next next) {
    Req &r = reqs_.at(id);
    r.ready = std::max(r.ready, at);
    if (--r.pending == 0) (this->*next)(id);
}

void HomeAgent::fillLine(std::uint64_t line, std::uint32_t mask, bool dirty, Tick when) {
    const ha::TagDir::Victim v = tags_.fill(line, mask, dirty);
    if (!v.valid) return;
    ctr_.evictions++;
    if (!v.dirtyMask) return;
    ctr_.dirtyWritebacks++;
    writebacks_++;
    const std::uint32_t bytes = static_cast<std::uint32_t>(popcount(v.dirtyMask)) * cfg_.sectorBytes();
    // The victim's data comes out of the L2Buffer before it goes to the DMC.
    const std::uint64_t addr = v.line * lineBytes(), vline = v.line;
    l2Read(addr, bytes, when, [this, addr, bytes, vline](Tick at) {
        dmcIssue(IDmc::Op::Write, addr, bytes, at, [this](Tick) { writebacks_--; });
    });
}

void HomeAgent::dmcIssue(IDmc::Op op, std::uint64_t addr, std::uint32_t bytes, Tick when, IDmc::Done done) {
    const std::uint32_t burst = cfg_.dmcBurstBytes;
    const std::int64_t moved = static_cast<std::int64_t>((bytes + burst - 1) / burst * burst);
    (op == IDmc::Op::Read ? ctr_.dmcRdBytes : ctr_.dmcWrBytes) += moved;
    dmcOf(addr / lineBytes()).issue(op, addr, bytes, when, std::move(done));
}

void HomeAgent::l2Read(std::uint64_t addr, std::uint32_t bytes, Tick when, IL2Buffer::Done done) {
    ctr_.l2RdBytes += bytes;
    l2_->read(addr, bytes, when, std::move(done));
}

void HomeAgent::l2Write(std::uint64_t addr, std::uint32_t bytes, Tick when, IL2Buffer::Done done) {
    ctr_.l2WrBytes += bytes;
    l2_->write(addr, bytes, when, std::move(done));
}

void HomeAgent::readReady(std::uint64_t id) {
    Req &r = reqs_.at(id);
    const Tick base = r.ready + cfg_.dataDelay * period_;
    const Tick sent = sendData(r, base);
    if (auto *ct = fabric::CalibTrace::active()) {
        const std::uint64_t globTx =
            (static_cast<std::uint64_t>(r.src.die) << 48) |
            (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
            static_cast<std::uint32_t>(r.tag);
        ct->record(sent, "HA_TX", ports_[0]->info().id.die, id_, globTx, r.id, Channel::DAT, endpoints::CompData,
                   r.addr, r.size, r.pipe);
    }
    if (r.isD2d) sendRsp(r, endpoints::RespSepData, base);
    ctr_.readLatencyNs.add(fabric::ticksToNs(sent - r.arrived));
    finish(id);
}

void HomeAgent::writeL2(std::uint64_t id) {
    Req &r = reqs_.at(id);
    if (r.kind == Kind::Write) {
        bool hit = true;
        for (std::uint64_t line = r.lineB; line < r.lineE; line++) hit = hit && tags_.contains(line);
        (hit ? ctr_.tagHit : ctr_.tagMiss)++;
    }
    // Write-allocate, write-back: the written sectors become valid and dirty.
    for (std::uint64_t line = r.lineB; line < r.lineE; line++)
        fillLine(line, sectorMask(line, r.addr, r.size), true, r.ready);
    r.pending = 1;
    l2Write(r.addr, r.size, r.ready, [this, id](Tick at) { accessDone(id, at, &HomeAgent::writeDone); });
}

void HomeAgent::writeDone(std::uint64_t id) {
    Req &r = reqs_.at(id);
    merge_.free();
    Tick sent = r.ready;
    if (r.kind == Kind::AtomicLoad) {
        sent = sendData(r, r.ready + cfg_.dataDelay * period_);
        if (auto *ct = fabric::CalibTrace::active()) {
            const std::uint64_t globTx =
                (static_cast<std::uint64_t>(r.src.die) << 48) |
                (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
                static_cast<std::uint32_t>(r.tag);
            ct->record(sent, "HA_TX", ports_[0]->info().id.die, id_, globTx, r.id, Channel::DAT, endpoints::CompData,
                       r.addr, r.size, r.pipe);
        }
    } else if (r.isD2d) {
        sent = sendRsp(r, endpoints::Comp, r.ready);
        if (auto *ct = fabric::CalibTrace::active()) {
            const std::uint64_t globTx =
                (static_cast<std::uint64_t>(r.src.die) << 48) |
                (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
                static_cast<std::uint32_t>(r.tag);
            ct->record(sent, "HA_TX", ports_[0]->info().id.die, id_, globTx, r.id, Channel::RSP, endpoints::Comp,
                       r.addr, r.size, r.pipe);
        }
    } else if (!(cfg_.strictOrderEn && r.kind == Kind::Write)) {
        sent = sendRsp(r, endpoints::Comp, r.ready);
        if (auto *ct = fabric::CalibTrace::active()) {
            const std::uint64_t globTx =
                (static_cast<std::uint64_t>(r.src.die) << 48) |
                (static_cast<std::uint64_t>(r.src.port & 0xFFFFu) << 32) |
                static_cast<std::uint32_t>(r.tag);
            ct->record(sent, "HA_TX", ports_[0]->info().id.die, id_, globTx, r.id, Channel::RSP, endpoints::Comp,
                       r.addr, r.size, r.pipe);
        }
    }
    ctr_.writeLatencyNs.add(fabric::ticksToNs(sent - r.arrived));
    // A merge entry is free: grant the oldest waiting write.
    if (!mergeWait_.empty()) {
        const std::uint64_t w = mergeWait_.front();
        mergeWait_.pop_front();
        grantMerge(reqs_.at(w), edge(kernel_->now()));
    }
    finish(id);
}

void HomeAgent::finish(std::uint64_t id) {
    auto it = reqs_.find(id);
    if (it != reqs_.end() && it->second.holdsMissBuf) {
        missInFlight_--;
        it->second.holdsMissBuf = false;
    }
    std::vector<std::uint64_t> waiters = lock_.release(id);
    // Parked requests re-enter the head of their pipeline in arrival order.
    for (auto it = waiters.rbegin(); it != waiters.rend(); ++it) pq_.fifo(reqs_.at(*it).pipe).push_front(*it);
    reqs_.erase(id);
    kick(kernel_->now());
}

// ------------------------------------------------------------- tx

Tick HomeAgent::sendRsp(const Req &r, Opcode op, Tick base) {
    return sendRspTo(r.src, r.tag, op, base);
}

Tick HomeAgent::sendRspTo(fabric::GlobalPortId dst, std::uint64_t tag, Opcode op, Tick base,
                          std::shared_ptr<void> payload) {
    const fabric::PortInfo &pi = ports_[0]->info();
    std::size_t sub = 0;
    for (std::size_t s = 1; s < rspFree_.size(); s++)
        if (rspFree_[s] < rspFree_[sub]) sub = s;
    const Tick slot = (std::max(base, kernel_->now()) + txPeriod_ - 1) / txPeriod_ * txPeriod_;
    const Tick at = std::max(slot, rspFree_[sub]);
    rspFree_[sub] = at + txPeriod_;
    auto t = endpoints::makeTxn(Channel::RSP, op, pi.id, dst, tag, 0, std::move(payload));
    t->subChannel = static_cast<std::uint8_t>(sub);
    t->cbusy = 0;
    ctr_.chiTx[fabric::idx(Channel::RSP)]++;
    submit(std::move(t), at);
    return at;
}

Tick HomeAgent::sendData(const Req &r, Tick base) {
    const fabric::PortInfo &pi = ports_[0]->info();
    const std::uint64_t key = r.datSlot >= 0 ? static_cast<std::uint64_t>(r.datSlot) : r.dataTag;
    const auto sub = static_cast<std::size_t>(key % datFree_.size());
    const Tick slot = (std::max(base, kernel_->now()) + txPeriod_ - 1) / txPeriod_ * txPeriod_;
    Tick at = std::max(slot, datFree_[sub]);
    // p_txdat_limit_*: accumulator in bytes, drained per DAT period.
    RateLimiter &lim = datLimiter_[sub];
    const Cycle c = at / txPeriod_, free = lim.nextFree(c);
    if (free > c) {
        ctr_.txDatLimitStallCycles += free - c;
        at = free * txPeriod_;
    }
    lim.onSend(r.size, at / txPeriod_);
    const std::uint32_t fb = std::max<std::uint32_t>(1, pi.flitBytes);
    const auto flits = static_cast<Tick>(std::max<std::uint32_t>(1, (r.size + fb - 1) / fb));
    datFree_[sub] = at + flits * txPeriod_;
    auto t = endpoints::makeTxn(Channel::DAT, endpoints::CompData, pi.id, r.dataPeer, r.dataTag, r.size);
    t->subChannel = static_cast<std::uint8_t>(sub);
    t->cbusy = 0;
    ctr_.chiTx[fabric::idx(Channel::DAT)]++;
    submit(std::move(t), at);
    return at;
}

// ------------------------------------------------------------- factory

std::unique_ptr<fabric::Endpoint> createHaNode(const MemParams &params, std::uint32_t haId, IHaNode **out,
                                               std::shared_ptr<const Interleaver> intlv) {
    const HaConfig cfg = HaConfig::from(params);
    if (intlv) {
        // doc 08 4.3: one interleave granule everywhere.
        if (cfg.hbm.intlvLog != intlv->intlvLog())
            throw std::runtime_error("ha: hbm.INTLV_LOG_SIZE must equal the DAW interleave_log_size");
        if (haId >= static_cast<std::uint32_t>(intlv->hhaNum()))
            throw std::runtime_error("ha: id " + std::to_string(haId) + " outside the interleaver's HHA count");
    }
    auto h = std::make_unique<HomeAgent>("ha" + std::to_string(haId), cfg, haId, std::move(intlv));
    if (out) *out = h.get();
    return h;
}

} // namespace memsim
