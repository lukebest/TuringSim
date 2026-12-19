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
      period_(fabric::periodFromGHz(cfg.ghz)), pq_(cfg.protocolQueuePoolCount(), cfg.pipelines, cfg.sharedPools),
      d2dPq_(cfg.protocolQueuePoolCount(), cfg.pipelines, cfg.sharedPools),
      lock_(static_cast<std::size_t>(cfg.lockPoolsShared() ? 1 : cfg.pipelines),
            ha::LockTable(cfg.lockTablePoolCount())),
      proxyLock_(static_cast<std::size_t>(cfg.lockPoolsShared() ? 1 : cfg.pipelines),
                 ha::LockTable(cfg.lockTablePoolCount())),
      merge_(static_cast<std::size_t>(cfg.sharedPools ? 1 : cfg.pipelines), ha::MergeBuffer(cfg.mergeBuffer)),
      tags_(cfg.l2Count, cfg.dirSets, cfg.tagWays, cfg.sectors, intlv_ ? intlv_->hhaNum() : 0,
            intlv_ ? intlv_->intlvLog() : 9, log2Of(cfg.cachelineBytes), cfg.dirGlobalSets, intlv_.get(),
            cfg.dirSetMode, cfg.dirSetMsbBit, cfg.dmcCount()),
      mergeWait_(static_cast<std::size_t>(cfg.sharedPools ? 1 : cfg.pipelines)),
      pipeFree_(static_cast<std::size_t>(cfg.pipelines), 0),
      datBuf_(static_cast<std::size_t>(cfg.pipelines)),
      missInFlight_(static_cast<std::size_t>(cfg.missPoolsShared() ? 1 : cfg.pipelines), 0),
      proxyMissInFlight_(static_cast<std::size_t>(cfg.missPoolsShared() ? 1 : cfg.pipelines), 0),
      localInFlight_(static_cast<std::size_t>(cfg.pipelines), 0),
      d2dInFlight_(static_cast<std::size_t>(cfg.pipelines), 0),
      localActive_(static_cast<std::size_t>(cfg.pipelines), 0),
      d2dActive_(static_cast<std::size_t>(cfg.pipelines), 0) {}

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
    // ESL p_tx_dat_buffer_depth: a read response occupies a TX DAT entry until the ring
    // accepts it. When the entry frees up, wake the pipeline so held responses (and the
    // reads gated behind them) make progress again.
    if (!adapters_.empty()) {
        adapters_[0]->setOnSend([this](Channel ch, int, Tick now) {
            if (ch != Channel::DAT || cfg_.txDatBufDepth <= 0) return;
            if (!txDatWait_.empty() || txDatGated_) kick(now);
        });
    }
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
    if (!reqs_.empty() || !proxyReqs_.empty() || !earlyWriteData_.empty() || writebacks_ > 0 || !txDatWait_.empty() ||
        pendingSends() > 0 ||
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

std::uint64_t HomeAgent::calibGlobTx(const Req &r) {
    return (static_cast<std::uint64_t>(r.dataPeer.die) << 48) |
           (static_cast<std::uint64_t>(r.dataPeer.port & 0xFFFFu) << 32) |
           static_cast<std::uint32_t>(r.dataTag);
}

// ------------------------------------------------------------- rx

bool HomeAgent::canAccept(const fabric::Transaction &t) {
    if (t.channel != Channel::REQ && t.channel != Channel::SNP) return true;
    // In multi-die D2D CHI-lite without RetryAck/PCrdGrant, stalling the shared
    // bottom-ring REQ/SNP eject port on Class-0 local requests blocks Class-1 D2D
    // ReadShared/MakeUnique/WriteBackFull and causes a 2-die cyclic deadlock;
    // ingress pressure is still accounted in requestIn() and gated via
    // localActive_/d2dActive_ and pq_/d2dPq_ in pump().
    if (multiDieD2d()) return true;
    const int rxCap = cfg_.ingressBufDepth > 0 ? std::min(cfg_.rxReqDepth, cfg_.ingressBufDepth) : cfg_.rxReqDepth;
    const bool isD2d = (t.opcode == endpoints::ReadShared || t.opcode == endpoints::MakeUnique ||
                        t.opcode == endpoints::WriteBackFull);
    int p = 0;
    if (auto info = std::static_pointer_cast<ReqInfo>(t.payload)) p = pipeOf(info->addr);
    const auto pu = static_cast<std::size_t>(p);
    const int rxSize = static_cast<int>(isD2d ? d2dRx_.size() : rx_.size());
    const int inFlight = isD2d ? d2dInFlight_[pu] : localInFlight_[pu];
    const bool rxOk = rxSize < rxCap;
    const bool datOk = cfg_.datBufSize <= 0 || inFlight < cfg_.datBufSize;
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
    case endpoints::WriteBackFull: kind = Kind::WriteBack; break;
    case endpoints::AtomicStore: kind = Kind::AtomicStore; break;
    case endpoints::AtomicLoad: kind = Kind::AtomicLoad; break;
    default: ASSERT(false, name() << ": unexpected request opcode " << t->opcode);
    }
    const bool isProxy = info->remoteHome.valid() && info->remoteHome != ports_[0]->info().id;
    if (isProxy && !cfg_.proxyL2Cache) {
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
    r.isD2d = (t->opcode == endpoints::ReadShared || t->opcode == endpoints::MakeUnique ||
               t->opcode == endpoints::WriteBackFull);
    if (isProxy) {
        r.remoteHome = info->remoteHome;
        r.reqInfo = info;
    }
    r.dataPeer = (r.isD2d && info->origRequester.valid()) ? info->origRequester : t->src;
    r.dataTag = (r.isD2d && info->origRequester.valid()) ? info->origTag : t->tag;
    r.datSlot = info->datSlot;
    r.pipe = pipeOf(r.addr);
    r.lineB = r.addr / lineBytes();
    r.lineE = (r.addr + std::max<std::uint32_t>(r.size, 1) + lineBytes() - 1) / lineBytes();
    r.arrived = now;
    r.rxReady = cfg_.reqLatRingToRx > 1 ? now + static_cast<Tick>(cfg_.reqLatRingToRx - 1) * period_ : now;
    if (auto *ct = fabric::CalibTrace::active()) {
        ct->record(now, "HA_RX", ports_[0]->info().id.die, id_, calibGlobTx(r), r.id, t->channel, t->opcode, r.addr,
                   r.size, r.pipe);
    }
    switch (r.kind) {
    case Kind::Read:
        ctr_.readsIn++;
        ctr_.readBytes += r.size;
        break;
    case Kind::Write:
    case Kind::WriteBack:
        ctr_.writesIn++;
        ctr_.writeBytes += r.size;
        break;
    default: ctr_.atomicsIn++; break;
    }
    refused_.erase(r.src);
    if (multiDieD2d()) {
        const int rxCap = cfg_.ingressBufDepth > 0 ? std::min(cfg_.rxReqDepth, cfg_.ingressBufDepth) : cfg_.rxReqDepth;
        const int rxSize = static_cast<int>(r.isD2d ? d2dRx_.size() : rx_.size());
        const auto pu = static_cast<std::size_t>(r.pipe);
        const int active = r.isD2d ? d2dActive_[pu] : localActive_[pu];
        if (rxSize >= rxCap || (cfg_.datBufSize > 0 && active >= cfg_.datBufSize)) ctr_.rxFull++;
    }
    const auto pu = static_cast<std::size_t>(r.pipe);
    if (r.isD2d) {
        d2dRx_.push_back(r.id);
        d2dInFlight_[pu]++;
    } else {
        rx_.push_back(r.id);
        localInFlight_[pu]++;
    }
    reqs_.emplace(r.id, std::move(r));
    kick(reqs_.at(nextId_).rxReady);
}

void HomeAgent::proxyForward(const TxnPtr &t, const std::shared_ptr<ReqInfo> &info, Kind kind, Tick now) {
    // Separate proxy ReqID namespace from COC down.id so (srcid, txnid) does not collide in traces.
    const std::uint64_t ptag = (1ULL << 24) + (++nextId_);
    proxyReqs_.emplace(ptag, ProxyReq{info->remoteHome, t->src, t->tag, kind, 0});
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
    emitProxyFwd(info->remoteHome, ptag, kind, std::move(fwdInfo), base);
}

void HomeAgent::emitProxyFwd(const fabric::GlobalPortId &remoteHome, std::uint64_t ptag, Kind kind,
                             std::shared_ptr<ReqInfo> fwdInfo, Tick base) {
    const fabric::PortInfo &pi = ports_[0]->info();
    Channel ch = Channel::REQ;
    if (cfg_.d2dUseSnpChannel) {
        const int pipeBit = intlv_ ? (intlv_->daw(fwdInfo->addr).haPipId & 1)
                                   : static_cast<int>((fwdInfo->addr >> 9) & 1ULL);
        if (pipeBit == 1) ch = Channel::SNP;
    }
    const Opcode op = kind == Kind::Read      ? endpoints::ReadShared
                    : kind == Kind::WriteBack ? endpoints::WriteBackFull
                                              : endpoints::MakeUnique;
    auto fwd = endpoints::makeTxn(ch, op, pi.id, remoteHome, ptag, 0, std::move(fwdInfo));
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
    const ProxyReq preq = it->second;
    proxyReqs_.erase(it);
    if (t->opcode == endpoints::RespSepData) {
        // The remote HA drops a CompAck on this path, so emitting it would only burn
        // SLLC RSP bandwidth (one 70-bit flit displaces a 760-bit DAT flit per cycle).
        if (cfg_.d2dRespCompAck) sendRspTo(t->src, t->tag, endpoints::CompAck, edge(now) + period_);
        if (preq.reqId != 0) {
            Req &r = reqs_.at(preq.reqId);
            if (r.kind == Kind::Read && cfg_.l2AllocOnReadMiss) {
                for (std::uint64_t line = r.lineB; line < r.lineE; line++) {
                    const std::uint32_t mask = sectorMask(line, r.addr, r.size);
                    const std::uint32_t miss = tags_.missing(line, mask);
                    if (!miss) continue;
                    const std::uint32_t bytes = static_cast<std::uint32_t>(popcount(miss)) * cfg_.sectorBytes();
                    fillLine(line, miss, false, now, r.remoteHome);
                    l2Write(line * lineBytes(), bytes, now, nullptr);
                }
            }
            ctr_.readLatencyNs.add(fabric::ticksToNs(now - r.arrived));
            finish(preq.reqId);
        }
        return;
    }
    if (t->opcode == endpoints::Comp) {
        if (preq.isWriteBack) {
            writebacks_--;
            return;
        }
        if (preq.reqId != 0) {
            Req &r = reqs_.at(preq.reqId);
            if (r.waitD2dRsp) {
                r.waitD2dRsp = false;
                if (r.waitL2Write) return;
            }
            if (!cfg_.strictOrderEn && r.kind == Kind::Write) sendRsp(r, endpoints::Comp, now);
            ctr_.writeLatencyNs.add(fabric::ticksToNs(now - r.arrived));
            finish(preq.reqId);
        }
        return;
    }
    ASSERT(false, name() << ": unexpected RSP opcode " << t->opcode << " from " << t->src.str());
}

void HomeAgent::writeDataIn(const TxnPtr &t, Tick now) {
    const auto key = std::make_pair(t->src, t->tag);
    auto it = waitData_.find(key);
    if (it == waitData_.end()) {
        if (cfg_.strictOrderEn || cfg_.proxyL2Cache) {
            earlyWriteData_[key] = now;
            return;
        }
        ASSERT(false, name() << ": write data for unknown tag " << t->tag << " from " << t->src.str());
    }
    const std::uint64_t id = it->second;
    waitData_.erase(it);
    Req &r = reqs_.at(id);
    const Tick base = edge(now) + static_cast<Tick>(1 + cfg_.datLatRingToRx + cfg_.txLatDirectL2) * period_; // rx DAT buffer
    if (r.kind == Kind::WriteBack) {
        writeBackDmc(id, base);
    } else if (r.kind == Kind::Write) {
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
    txDatGated_ = false;

    // 0. TX DAT buffer (p_tx_dat_buffer_depth): release read responses the ring had no slot for.
    if (!txDatWait_.empty() && cfg_.txDatBufDepth > 0) {
        const auto cap = static_cast<std::size_t>(cfg_.txDatBufDepth);
        while (!txDatWait_.empty() && adapters_[0]->pending(Channel::DAT) < cap) {
            const std::uint64_t id = txDatWait_.front();
            txDatWait_.pop_front();
            emitReadReady(id);
        }
        if (!txDatWait_.empty()) again = true;
    }

    // 0b. data buffer -> TX DAT buffer for responses whose data already came back.
    drainDatBuf(again);

    // 1. rx REQ buffers -> protocol queues (p_ingress_queue_num per cycle; D2D first for deadlock freedom).
    int qMoved = 0;
    auto drainRx = [&](std::deque<std::uint64_t> &rxQ, ha::ProtocolQueue &pqTarget, std::vector<int> &active) {
        while (qMoved < cfg_.ingressQueues && !rxQ.empty()) {
            const Req &fr = reqs_.at(rxQ.front());
            const Tick rdy = fr.rxReady;
            if (rdy >= c * period_) {
                kick(rdy);
                break;
            }
            const auto pu = static_cast<std::size_t>(fr.pipe);
            if (cfg_.datBufSize > 0 && active[pu] >= cfg_.datBufSize) break;
            if (pqTarget.full(fr.pipe)) {
                ctr_.pqFull++;
                break;
            }
            const std::uint64_t id = rxQ.front();
            rxQ.pop_front();
            pqTarget.push(fr.pipe, id);
            active[pu]++;
            qMoved++;
        }
    };
    drainRx(d2dRx_, d2dPq_, d2dActive_);
    drainRx(rx_, pq_, localActive_);
    ctr_.pqPeak = std::max<std::int64_t>(ctr_.pqPeak, std::max(pq_.peak(), d2dPq_.peak()));
    auto rxNeedsRetry = [&](const std::deque<std::uint64_t> &rxQ, const ha::ProtocolQueue &pqTarget,
                            const std::vector<int> &active) {
        if (rxQ.empty()) return false;
        const Req &fr = reqs_.at(rxQ.front());
        const auto pu = static_cast<std::size_t>(fr.pipe);
        return !pqTarget.full(fr.pipe) && (cfg_.datBufSize <= 0 || active[pu] < cfg_.datBufSize) &&
               fr.rxReady < c * period_;
    };
    if (rxNeedsRetry(d2dRx_, d2dPq_, d2dActive_) || rxNeedsRetry(rx_, pq_, localActive_)) again = true;

    // 2. Each pipeline starts at most one request per cycle (Class-1 D2D has priority).
    auto tryQueue = [&](int p, ha::ProtocolQueue &qObj) -> bool {
        auto &q = qObj.fifo(p);
        if (q.empty()) return false;
        const std::uint64_t id = q.front();
        Req &r = reqs_.at(id);
        const bool useProxyLock = r.remoteHome.valid();
        const auto pu = static_cast<std::size_t>(p);
        int &missCnt = useProxyLock ? proxyMissInFlight_[missIdx(pu)] : missInFlight_[missIdx(pu)];
        ha::LockTable &lt = useProxyLock ? proxyLock_[lockIdx(pu)] : lock_[lockIdx(pu)];
        const int missCap = cfg_.missBufPoolCount();
        if (missCap > 0 && r.kind == Kind::Read && missCnt >= missCap) {
            return false;
        }
        // A read only completes once its CompData gets a TX DAT entry; when the buffer is
        // full, stop starting new reads so the L2/DMC (and HBM) feel the back-pressure.
        if (cfg_.txDatDispatchGate && cfg_.txDatBufDepth > 0 && r.kind == Kind::Read &&
            adapters_[0]->pending(Channel::DAT) >= static_cast<std::size_t>(cfg_.txDatBufDepth)) {
            ctr_.txDatFull++;
            txDatGated_ = true;
            return false;
        }
        if (const std::uint64_t owner = lt.conflict(r.lineB, r.lineE)) {
            // Same line in flight: park on the owner, keep the queue slot.
            q.pop_front();
            lt.park(owner, id);
            ctr_.lockConflicts++;
            pipeFree_[pu] = c + 1;
            again = again || !pq_.fifo(p).empty() || !d2dPq_.fifo(p).empty();
            return true;
        }
        if (lt.full()) {
            ctr_.lockFull++; // retried when an entry is released
            return false;
        }
        q.pop_front();
        qObj.release(p);
        lt.lock(id, r.lineB, r.lineE);
        ctr_.lockPeak = std::max<std::int64_t>(ctr_.lockPeak, lt.peak());
        pipeFree_[pu] = c + 1;
        dispatch(r, c);
        again = again || !pq_.fifo(p).empty() || !d2dPq_.fifo(p).empty();
        return true;
    };

    for (int p = 0; p < cfg_.pipelines; p++) {
        if (d2dPq_.fifo(p).empty() && pq_.fifo(p).empty()) continue;
        if (pipeFree_[static_cast<std::size_t>(p)] > c) {
            again = true;
            continue;
        }
        if (!tryQueue(p, d2dPq_)) tryQueue(p, pq_);
    }
    if (rxNeedsRetry(d2dRx_, d2dPq_, d2dActive_) || rxNeedsRetry(rx_, pq_, localActive_)) again = true;
    if (again) kick(c * period_);
}

void HomeAgent::dispatch(Req &r, Cycle c) {
    const int pipeLat = cfg_.pipelineDepth + cfg_.pipeline2Delay;
    if (r.kind == Kind::WriteBack) {
        const auto key = std::make_pair(r.src, r.tag);
        auto early = earlyWriteData_.find(key);
        if (early != earlyWriteData_.end()) {
            const Tick arr = early->second;
            earlyWriteData_.erase(early);
            const Tick at = std::max(
                (c + pipeLat) * period_,
                edge(arr) + static_cast<Tick>(1 + cfg_.datLatRingToRx + cfg_.txLatDirectL2) * period_);
            writeBackDmc(r.id, at);
            return;
        }
        waitData_.emplace(key, r.id);
        return;
    }
    if (r.isD2d && r.kind == Kind::Write && cfg_.proxyL2Cache) {
        for (std::uint64_t line = r.lineB; line < r.lineE; line++) tags_.invalidate(line);
        const Tick rspAt = (c + cfg_.tagLatency + pipeLat) * period_;
        const Tick sent = sendRsp(r, endpoints::Comp, rspAt);
        ctr_.writeLatencyNs.add(fabric::ticksToNs(sent - r.arrived));
        finish(r.id);
        return;
    }
    if (r.remoteHome.valid()) {
        if (r.kind == Kind::Read) {
            proxyDispatchRead(r, c);
            return;
        }
        if (r.kind != Kind::Write) {
            proxyDispatchWrite(r, c);
            return;
        }
        // Remote writes under proxyL2Cache write-allocate in local Proxy L2 via MergeBuffer.
    }
    const Tick at = (c + cfg_.tagLatency + pipeLat + cfg_.txLatDirectL2) * period_;
    if (r.kind == Kind::Read) {
        const bool fill = cfg_.l2AllocOnReadMiss && !(cfg_.proxyL2Cache && r.isD2d);
        fetch(r.id, at, fill, true, &HomeAgent::readReady);
        return;
    }
    // Writes and atomics need a merge buffer entry before DBIDResp.
    const auto pu = static_cast<std::size_t>(r.pipe);
    const auto mi = mergeIdx(pu);
    if (mergeWait_[mi].empty() && !merge_[mi].full()) {
        grantMerge(r, (c + pipeLat) * period_);
    } else {
        ctr_.mergeFull++;
        mergeWait_[mi].push_back(r.id);
    }
}

void HomeAgent::proxyDispatchRead(Req &r, Cycle c) {
    const std::uint64_t id = r.id;
    const int pipeLat = cfg_.pipelineDepth + cfg_.pipeline2Delay;
    const Tick l2At = (c + cfg_.tagLatency + pipeLat + cfg_.txLatDirectL2) * period_;
    bool anyMiss = false;
    std::uint32_t hitBytes = 0;
    for (std::uint64_t line = r.lineB; line < r.lineE; line++) {
        const std::uint32_t mask = sectorMask(line, r.addr, r.size);
        const std::uint32_t miss = tags_.missing(line, mask);
        hitBytes += static_cast<std::uint32_t>(popcount(mask & ~miss)) * cfg_.sectorBytes();
        if (miss) anyMiss = true;
    }
    (anyMiss ? ctr_.tagMiss : ctr_.tagHit)++;
    if (auto *ct = fabric::CalibTrace::active()) {
        ct->record(l2At, "HA_TAG", ports_[0]->info().id.die, id_, calibGlobTx(r), id, Channel::REQ,
                   endpoints::ReadNoSnp, r.addr, r.size, anyMiss ? 0 : 1);
    }
    if (!anyMiss) {
        r.pending = 1;
        r.ready = l2At;
        if (hitBytes > 0) {
            r.pending++;
            l2Read(r.addr, hitBytes, l2At, [this, id, hitBytes](Tick at) {
                if (auto *ct = fabric::CalibTrace::active()) {
                    const Req &rq = reqs_.at(id);
                    ct->record(at, "HA_L2_DONE", ports_[0]->info().id.die, id_, calibGlobTx(rq), id,
                               Channel::DAT, endpoints::CompData, rq.addr, hitBytes, rq.pipe);
                }
                accessDone(id, at, &HomeAgent::readReady);
            });
        }
        kernel_->scheduleAt(std::max(l2At, kernel_->now()),
                            [this, id, l2At] { accessDone(id, l2At, &HomeAgent::readReady); });
        return;
    }
    if (!r.holdsMissBuf) {
        r.holdsMissBuf = true;
        proxyMissInFlight_[missIdx(static_cast<std::size_t>(r.pipe))]++;
    }
    const std::uint64_t ptag = (1ULL << 24) + (++nextId_);
    proxyReqs_.emplace(ptag, ProxyReq{r.remoteHome, r.src, r.tag, r.kind, id});
    auto fwdInfo = r.reqInfo ? std::make_shared<ReqInfo>(*r.reqInfo) : std::make_shared<ReqInfo>();
    fwdInfo->addr = r.addr;
    fwdInfo->size = r.size;
    fwdInfo->remoteHome = fabric::GlobalPortId{};
    fwdInfo->origRequester = r.src;
    fwdInfo->origTag = r.tag;
    fwdInfo->datSlot = r.datSlot;
    const Tick fwdBase = (c + cfg_.tagLatency + pipeLat) * period_;
    emitProxyFwd(r.remoteHome, ptag, Kind::Read, std::move(fwdInfo), fwdBase);
}

void HomeAgent::proxyDispatchWrite(Req &r, Cycle c) {
    for (std::uint64_t line = r.lineB; line < r.lineE; line++) tags_.invalidate(line);
    const int pipeLat = cfg_.pipelineDepth + cfg_.pipeline2Delay;
    const Tick base = (c + pipeLat) * period_;
    const std::uint64_t ptag = (1ULL << 24) + (++nextId_);
    proxyReqs_.emplace(ptag, ProxyReq{r.remoteHome, r.src, r.tag, r.kind, r.id});

    if (r.kind == Kind::Write) {
        auto rspInfo = std::make_shared<ReqInfo>();
        rspInfo->remoteHome = r.remoteHome;
        rspInfo->addr = r.addr;
        rspInfo->size = r.size;
        Tick rspAt = base;
        if (cfg_.strictOrderEn && (cfg_.txLatDirectL2 > 0 || cfg_.datLatRingToRx > 0))
            rspAt += static_cast<Tick>(cfg_.txLatDirectL2 + 1 + cfg_.datLatRingToRx) * period_;
        const Tick rspSent = sendRspTo(r.src, r.tag, endpoints::CompDBIDResp, rspAt, std::move(rspInfo));
        if (auto *ct = fabric::CalibTrace::active()) {
            ct->record(rspSent, "HA_TX", ports_[0]->info().id.die, id_, calibGlobTx(r), r.id, Channel::RSP,
                       endpoints::CompDBIDResp, r.addr, r.size, 0);
        }
    }

    auto fwdInfo = r.reqInfo ? std::make_shared<ReqInfo>(*r.reqInfo) : std::make_shared<ReqInfo>();
    fwdInfo->addr = r.addr;
    fwdInfo->size = r.size;
    fwdInfo->remoteHome = fabric::GlobalPortId{};
    fwdInfo->origRequester = r.src;
    fwdInfo->origTag = r.tag;
    fwdInfo->datSlot = r.datSlot;
    emitProxyFwd(r.remoteHome, ptag, r.kind, std::move(fwdInfo), base);
}

void HomeAgent::grantMerge(Req &r, Tick when) {
    const auto pu = static_cast<std::size_t>(r.pipe);
    const auto mi = mergeIdx(pu);
    merge_[mi].alloc();
    for (const auto &m : merge_) ctr_.mergePeak = std::max<std::int64_t>(ctr_.mergePeak, m.peak());
    const auto key = std::make_pair(r.dataPeer, r.dataTag);
    if (r.remoteHome.valid() && r.kind == Kind::Write) {
        const Opcode op = cfg_.strictOrderEn ? endpoints::CompDBIDResp : endpoints::DBIDResp;
        Tick rspAt = when;
        if (cfg_.strictOrderEn && (cfg_.txLatDirectL2 > 0 || cfg_.datLatRingToRx > 0))
            rspAt += static_cast<Tick>(cfg_.txLatDirectL2 + 1 + cfg_.datLatRingToRx) * period_;
        // Null payload keeps COC NCBWrData targeting this local Proxy HA (write-allocate in Proxy L2).
        const Tick rspSent = sendRspTo(r.src, r.tag, op, rspAt);
        if (auto *ct = fabric::CalibTrace::active()) {
            ct->record(rspSent, "HA_TX", ports_[0]->info().id.die, id_, calibGlobTx(r), r.id, Channel::RSP, op,
                       r.addr, r.size, 0);
        }
        const std::uint64_t ptag = (1ULL << 24) + (++nextId_);
        proxyReqs_.emplace(ptag, ProxyReq{r.remoteHome, r.src, r.tag, Kind::Write, r.id, false});
        auto fwdInfo = r.reqInfo ? std::make_shared<ReqInfo>(*r.reqInfo) : std::make_shared<ReqInfo>();
        fwdInfo->addr = r.addr;
        fwdInfo->size = r.size;
        fwdInfo->remoteHome = fabric::GlobalPortId{};
        fwdInfo->origRequester = r.src;
        fwdInfo->origTag = r.tag;
        fwdInfo->datSlot = r.datSlot;
        emitProxyFwd(r.remoteHome, ptag, Kind::Write, std::move(fwdInfo), when);
        r.waitL2Write = true;
        r.waitD2dRsp = true;
        auto early = earlyWriteData_.find(key);
        if (early != earlyWriteData_.end()) {
            const Tick arr = early->second;
            earlyWriteData_.erase(early);
            r.ready =
                std::max(when, edge(arr) + static_cast<Tick>(1 + cfg_.datLatRingToRx + cfg_.txLatDirectL2) * period_);
            writeL2(r.id);
            return;
        }
        waitData_.emplace(key, r.id);
        return;
    }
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
            ct->record(when, "HA_DMC_ISSUE", ports_[0]->info().id.die, id_, calibGlobTx(r), id, Channel::REQ,
                       endpoints::ReadNoSnp, line * lineBytes(), bytes, r.pipe);
        }
        dmcIssue(IDmc::Op::Read, line * lineBytes(), bytes, when,
                          [this, id, line, miss, bytes, fill, next](Tick at) {
                              if (auto *ct = fabric::CalibTrace::active()) {
                                  const Req &rq = reqs_.at(id);
                                  ct->record(at, "HA_DMC_DONE", ports_[0]->info().id.die, id_, calibGlobTx(rq), id,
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
        ct->record(when, "HA_TAG", ports_[0]->info().id.die, id_, calibGlobTx(r), id, Channel::REQ,
                   endpoints::ReadNoSnp, r.addr, r.size, anyMiss ? 0 : 1);
    }
    if (anyMiss && !r.holdsMissBuf) {
        r.holdsMissBuf = true;
        missInFlight_[missIdx(static_cast<std::size_t>(r.pipe))]++;
    }
    if (readHits && hitBytes) {
        r.pending++;
        l2Read(r.addr, hitBytes, when, [this, id, hitBytes, next](Tick at) {
            if (auto *ct = fabric::CalibTrace::active()) {
                const Req &rq = reqs_.at(id);
                ct->record(at, "HA_L2_DONE", ports_[0]->info().id.die, id_, calibGlobTx(rq), id, Channel::DAT,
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

void HomeAgent::fillLine(std::uint64_t line, std::uint32_t mask, bool dirty, Tick when,
                         fabric::GlobalPortId remoteHome) {
    const ha::TagDir::Victim v = tags_.fill(line, mask, dirty, remoteHome.valid() ? remoteHome.die : -1,
                                            remoteHome.valid() ? remoteHome.port : 0);
    if (!v.valid) return;
    ctr_.evictions++;
    if (!v.dirtyMask) return;
    ctr_.dirtyWritebacks++;
    writebacks_++;
    const std::uint32_t bytes = static_cast<std::uint32_t>(popcount(v.dirtyMask)) * cfg_.sectorBytes();
    // The victim's data comes out of the L2Buffer before it goes to the DMC (or remote home HA over SLLC).
    const std::uint64_t addr = v.line * lineBytes();
    l2Read(addr, bytes, when, [this, addr, bytes, v](Tick at) {
        if (v.homeDie >= 0) {
            const fabric::GlobalPortId remote{v.homeDie, v.homePort};
            const std::uint64_t wbTag = (1ULL << 24) + (++nextId_);
            proxyReqs_.emplace(wbTag, ProxyReq{remote, ports_[0]->info().id, wbTag, Kind::WriteBack, 0, true});
            auto wbInfo = std::make_shared<ReqInfo>();
            wbInfo->addr = addr;
            wbInfo->size = bytes;
            wbInfo->kind = endpoints::ReqKind::Write;
            wbInfo->origRequester = ports_[0]->info().id;
            wbInfo->origTag = wbTag;
            emitProxyFwd(remote, wbTag, Kind::WriteBack, std::move(wbInfo), at);
            sendDataTo(remote, wbTag, -1, endpoints::NCBWrData, bytes, at + cfg_.dataDelay * period_);
            return;
        }
        dmcIssue(IDmc::Op::Write, addr, bytes, at, [this](Tick) { writebacks_--; });
    });
}

void HomeAgent::writeBackDmc(std::uint64_t id, Tick when) {
    const Req &r = reqs_.at(id);
    dmcIssue(IDmc::Op::Write, r.addr, r.size, when, [this, id](Tick doneAt) {
        const Req &rq = reqs_.at(id);
        const Tick sent = sendRsp(rq, endpoints::Comp, doneAt);
        ctr_.writeLatencyNs.add(fabric::ticksToNs(sent - rq.arrived));
        finish(id);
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
    // ESL pipeline (06_hha_l2buf.md 3.3): pipeline -> data buffer (p_datbuf_size) ->
    // TX DAT buffer (p_tx_dat_buffer_depth) -> ring. The request is done as soon as its
    // data sits in the data buffer, so the miss-buffer entry, the line lock and the
    // pipeline slot are released here; only the data buffer itself may stall the pipeline.
    Req &r = reqs_.at(id);
    const auto pu = static_cast<std::size_t>(r.pipe);
    const bool datFull = cfg_.sharedPools
                             ? (cfg_.datBufSize > 0 && static_cast<int>(datBufUsed()) >= cfg_.datBufSize)
                             : (cfg_.datBufSize > 0 && static_cast<int>(datBuf_[pu].size()) >= cfg_.datBufSize);
    if (datFull) {
        ctr_.datBufFull++;
        txDatWait_.push_back(id);
        kick(kernel_->now());
        return;
    }
    releasePipelineResources(id);
    datBuf_[pu].push_back(id);
    kick(kernel_->now());
}

void HomeAgent::drainDatBuf(bool &again) {
    const auto cap = cfg_.txDatBufDepth > 0 ? static_cast<std::size_t>(cfg_.txDatBufDepth)
                                            : std::numeric_limits<std::size_t>::max();
    for (int p = 0; p < cfg_.pipelines; p++) {
        auto &q = datBuf_[static_cast<std::size_t>(p)];
        while (!q.empty() && adapters_[0]->pending(Channel::DAT) < cap) {
            const std::uint64_t id = q.front();
            q.pop_front();
            emitReadReady(id);
        }
        if (!q.empty()) {
            ctr_.txDatFull++;
            again = true;
        }
    }
}

void HomeAgent::emitReadReady(std::uint64_t id) {
    Req &r = reqs_.at(id);
    const Tick base = r.ready + cfg_.dataDelay * period_;
    const Tick sent = sendData(r, base);
    if (auto *ct = fabric::CalibTrace::active()) {
        ct->record(sent, "HA_TX", ports_[0]->info().id.die, id_, calibGlobTx(r), r.id, Channel::DAT,
                   endpoints::CompData, r.addr, r.size, r.pipe);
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
        fillLine(line, sectorMask(line, r.addr, r.size), true, r.ready, r.remoteHome);
    r.pending = 1;
    l2Write(r.addr, r.size, r.ready, [this, id](Tick at) { accessDone(id, at, &HomeAgent::writeDone); });
}

void HomeAgent::writeDone(std::uint64_t id) {
    Req &r = reqs_.at(id);
    const auto pu = static_cast<std::size_t>(r.pipe);
    const auto mi = mergeIdx(pu);
    merge_[mi].free();
    // A merge entry is free: grant the oldest waiting write before possibly parking on D2D Comp.
    if (!mergeWait_[mi].empty()) {
        const std::uint64_t w = mergeWait_[mi].front();
        mergeWait_[mi].pop_front();
        grantMerge(reqs_.at(w), edge(kernel_->now()));
    }
    if (r.remoteHome.valid() && r.kind == Kind::Write) {
        r.waitL2Write = false;
        if (r.waitD2dRsp) return;
        if (!cfg_.strictOrderEn) sendRsp(r, endpoints::Comp, r.ready);
        ctr_.writeLatencyNs.add(fabric::ticksToNs(r.ready - r.arrived));
        finish(id);
        return;
    }
    Tick sent = r.ready;
    if (r.kind == Kind::AtomicLoad) {
        sent = sendData(r, r.ready + cfg_.dataDelay * period_);
        if (auto *ct = fabric::CalibTrace::active()) {
            ct->record(sent, "HA_TX", ports_[0]->info().id.die, id_, calibGlobTx(r), r.id, Channel::DAT,
                       endpoints::CompData, r.addr, r.size, r.pipe);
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
    finish(id);
}

void HomeAgent::finish(std::uint64_t id) {
    auto it = reqs_.find(id);
    if (it == reqs_.end()) return;
    if (!it->second.released) releasePipelineResources(id);
    reqs_.erase(it);
    kick(kernel_->now());
}

void HomeAgent::releasePipelineResources(std::uint64_t id) {
    auto it = reqs_.find(id);
    if (it == reqs_.end() || it->second.released) return;
    Req &r = it->second;
    const bool wasD2d = r.isD2d;
    const bool wasProxy = r.remoteHome.valid();
    const auto pu = static_cast<std::size_t>(r.pipe);
    (wasD2d ? d2dInFlight_[pu] : localInFlight_[pu])--;
    (wasD2d ? d2dActive_[pu] : localActive_[pu])--;
    if (r.holdsMissBuf) {
        const auto mi = missIdx(pu);
        (wasProxy ? proxyMissInFlight_[mi] : missInFlight_[mi])--;
        r.holdsMissBuf = false;
    }
    const auto li = lockIdx(pu);
    std::vector<std::uint64_t> waiters = (wasProxy ? proxyLock_[li] : lock_[li]).release(id);
    // Parked requests re-enter the head of their pipeline in arrival order.
    for (auto wit = waiters.rbegin(); wit != waiters.rend(); ++wit) {
        Req &wr = reqs_.at(*wit);
        (wr.isD2d ? d2dPq_ : pq_).fifo(wr.pipe).push_front(*wit);
    }
    r.released = true;
}

// ------------------------------------------------------------- tx

Tick HomeAgent::sendRsp(const Req &r, Opcode op, Tick base) {
    return sendRspTo(r.src, r.tag, op, base);
}

Tick HomeAgent::sendRspTo(fabric::GlobalPortId dst, std::uint64_t tag, Opcode op, Tick base,
                          std::shared_ptr<void> payload) {
    const fabric::PortInfo &pi = ports_[0]->info();
    const Tick slot = (std::max(base, kernel_->now()) + txPeriod_ - 1) / txPeriod_ * txPeriod_;
    std::size_t sub = rspRr_ % rspFree_.size();
    Tick at = std::max(slot, rspFree_[sub]);
    for (std::size_t k = 1; k < rspFree_.size(); k++) {
        const std::size_t cand = (rspRr_ + k) % rspFree_.size();
        const Tick candAt = std::max(slot, rspFree_[cand]);
        if (candAt < at) {
            sub = cand;
            at = candAt;
        }
    }
    rspRr_ = (sub + 1) % rspFree_.size();
    rspFree_[sub] = at + txPeriod_;
    auto t = endpoints::makeTxn(Channel::RSP, op, pi.id, dst, tag, 0, std::move(payload));
    t->subChannel = static_cast<std::uint8_t>(sub);
    t->cbusy = 0;
    ctr_.chiTx[fabric::idx(Channel::RSP)]++;
    submit(std::move(t), at);
    return at;
}

Tick HomeAgent::sendData(const Req &r, Tick base) {
    return sendDataTo(r.dataPeer, r.dataTag, r.datSlot, endpoints::CompData, r.size, base);
}

Tick HomeAgent::sendDataTo(fabric::GlobalPortId dst, std::uint64_t tag, int datSlot, Opcode op,
                           std::uint32_t size, Tick base) {
    const fabric::PortInfo &pi = ports_[0]->info();
    const std::uint64_t key = datSlot >= 0 ? static_cast<std::uint64_t>(datSlot) : tag;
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
    lim.onSend(size, at / txPeriod_);
    const std::uint32_t fb = std::max<std::uint32_t>(1, pi.flitBytes);
    const auto flits = static_cast<Tick>(std::max<std::uint32_t>(1, (size + fb - 1) / fb));
    datFree_[sub] = at + flits * txPeriod_;
    auto t = endpoints::makeTxn(Channel::DAT, op, pi.id, dst, tag, size);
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
