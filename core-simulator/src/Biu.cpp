#include "coresim/Biu.h"
#include "Utils.h"
#include "endpoints/Protocol.h"
#include <algorithm>
#include <unordered_set>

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

void Biu::pushRead(const MemOp &op, Tick now) {
    const std::uint32_t link = dfwParams_.enabled && linkGroupFn_ ? linkGroupFn_(op.addr) : 0;
    readQ_.push_back({op, link, now});
    if (dfwParams_.enabled && dfwParams_.cell_cred && laneGroupFn_)
        readQ_.back().lane = laneGroupFn_(op.addr) & 3u;
    readByAddr_.emplace(op.addr, std::prev(readQ_.end()));
}

void Biu::trackReadIt(ReadIt it) { readByAddr_.emplace(it->op.addr, it); }

void Biu::untrackReadIt(ReadIt it) {
    auto range = readByAddr_.equal_range(it->op.addr);
    for (auto k = range.first; k != range.second; ++k) {
        if (k->second == it) {
            readByAddr_.erase(k);
            return;
        }
    }
}

void Biu::untrackWriteIt(WriteIt it) {
    auto range = writeByAddr_.equal_range(it->op.addr);
    for (auto k = range.first; k != range.second; ++k) {
        if (k->second == it) {
            writeByAddr_.erase(k);
            return;
        }
    }
}

bool Biu::tryMergeWrite(WriteIt head, WriteIt &partner, MemOp &merged) const {
    if (!dfwParams_.enabled || !dfwParams_.wmerge_max) return false;
    const MemOp &a = head->op;
    if (a.kind != MemOp::Kind::Write || a.partial || a.size == 0) return false;
    if (a.size != 64 && a.size != 128 && a.size != 256) return false;
    const std::uint32_t msize = a.size * 2;
    if (msize > dfwParams_.wmerge_max) return false;
    for (int dir = 0; dir < 2; ++dir) {
        if (dir == 1 && a.addr < a.size) continue;
        const std::uint64_t want = dir == 0 ? a.addr + a.size : a.addr - a.size;
        auto range = writeByAddr_.equal_range(want);
        for (auto k = range.first; k != range.second; ++k) {
            WriteIt cand = k->second;
            if (cand == head) continue;
            const MemOp &b = cand->op;
            if (b.kind != MemOp::Kind::Write || b.partial || b.size != a.size) continue;
            if (b.chan != a.chan) continue;
            if (head->link != cand->link) continue;
            const std::uint64_t base = dir == 0 ? a.addr : b.addr;
            if (base % msize != 0) continue;
            partner = cand;
            merged = a;
            merged.addr = base;
            merged.size = msize;
            merged.partial = false;
            return true;
        }
    }
    return false;
}

bool Biu::tryMergeRead(ReadIt head, ReadIt &partner, MemOp &merged) const {
    if (!dfwParams_.enabled || !dfwParams_.merge_max) return false;
    const MemOp &a = head->op;
    if (a.kind != MemOp::Kind::Read || a.partial || a.size == 0) return false;
    if (a.size != 64 && a.size != 128 && a.size != 256) return false;
    const std::uint32_t msize = a.size * 2;
    if (msize > dfwParams_.merge_max) return false;
    for (int dir = 0; dir < 2; ++dir) {
        if (dir == 1 && a.addr < a.size) continue;
        const std::uint64_t want = dir == 0 ? a.addr + a.size : a.addr - a.size;
        auto range = readByAddr_.equal_range(want);
        for (auto k = range.first; k != range.second; ++k) {
            ReadIt cand = k->second;
            if (cand == head) continue;
            const MemOp &b = cand->op;
            if (b.kind != MemOp::Kind::Read || b.partial || b.size != a.size) continue;
            if (b.chan != a.chan) continue;
            if (head->link != cand->link) continue;
            const std::uint64_t base = dir == 0 ? a.addr : b.addr;
            if (base % msize != 0) continue;
            partner = cand;
            merged = a;
            merged.addr = base;
            merged.size = msize;
            merged.partial = false;
            return true;
        }
    }
    return false;
}

void Biu::configureDfw(const srcfc_dfw::Params &p, ICoreNode::LinkGroupFn linkGroupFn, std::uint32_t coreId,
                       ICoreNode::LinkGroupFn laneGroupFn) {
    dfwParams_ = p;
    dfwParams_.core_read_budget = static_cast<std::uint32_t>(std::max(0, cfg_.readOstd64B));
    dfwParams_.core_write_budget = static_cast<std::uint32_t>(std::max(0, cfg_.stbDepth));
    linkGroupFn_ = std::move(linkGroupFn);
    laneGroupFn_ = std::move(laneGroupFn);
    coreId_ = coreId;
    staggerUntil_ = 0;
    noAllocOn_ = p.no_alloc == 1;
    warmSchedOn_ = !p.post_warm;
    dfwCore_.reset(dfwParams_);
    dfwTxn_.clear();
    dfwStats_ = DfwCoreStats{};
    rdOwnerInflight_.clear();
    rdRateStart_ = 0;
    rdRateCount_ = 0;
    pendingWriteBeatsSent_ = 0;
    dfwEdgeTick_ = 0;
    dfwCycle_ = 0;
    rdRotSeq_ = 0;
    wrRotSeq_ = 0;
    rdFairIssued_ = 0;
    if (dfwParams_.fair_slack && dfwParams_.global && coreId_ < 128)
        dfwParams_.global->progress[coreId_].store(0);
}

std::uint32_t Biu::cellKey(std::uint32_t link, std::uint32_t lane) const {
    const std::uint32_t dg = (coreId_ / 10u) & 127u;
    return dg * 32u + (link & 7u) * 4u + (lane & 3u);
}

bool Biu::cellRoom(std::uint32_t key) const {
    if (!dfwParams_.cell_cred || !dfwParams_.global || key >= dfwParams_.global->cellLoad.size()) return true;
    return dfwParams_.global->cellLoad[key].load(std::memory_order_relaxed) < static_cast<int>(dfwParams_.cell_cred);
}

void Biu::cellTake(std::uint32_t key) {
    if (dfwParams_.cell_cred && dfwParams_.global && key < dfwParams_.global->cellLoad.size())
        dfwParams_.global->cellLoad[key].fetch_add(1, std::memory_order_relaxed);
}

void Biu::cellDrop(std::uint32_t key) {
    if (dfwParams_.cell_cred && dfwParams_.global && key < dfwParams_.global->cellLoad.size())
        dfwParams_.global->cellLoad[key].fetch_sub(1, std::memory_order_relaxed);
}

void Biu::resetDfwCounters() {
    // The warmup runs the same traffic, so its windows have already settled where the measured part
    // should start. Re-arming here lengthens the slowest block of the read-heavy cases. Only the
    // reported counters are cleared. Nothing is in flight: the warmup drained before this is called.
    dfwTxn_.clear();
    dfwStats_ = DfwCoreStats{};
    if (dfwParams_.no_alloc == 2) noAllocOn_ = true;
    if (dfwParams_.warm_only) warmSchedOn_ = false;
    if (dfwParams_.post_warm) warmSchedOn_ = true;
    rdOwnerInflight_.clear();
    rdRateStart_ = 0;
    rdRateCount_ = 0;
    pendingWriteBeatsSent_ = 0;
    lastIssueTick_ = 0;
    rdRotSeq_ = 0;
    wrRotSeq_ = 0;
    rdFairIssued_ = 0;
    if (dfwParams_.fair_slack && dfwParams_.global && coreId_ < 128)
        dfwParams_.global->progress[coreId_].store(0);
}

DfwCoreStats Biu::dfwStats() const {
    DfwCoreStats st = dfwStats_;
    st.txnResidual = dfwTxn_.size();
    const std::uint64_t rawRes = dfwCore_.total_residual();
    st.residual = rawRes > pendingWriteBeatsSent_ ? (rawRes - pendingWriteBeatsSent_) : 0;
    return st;
}

void Biu::noteIssue(Tick now, bool isRead) {
    if (lastIssueWasRead_ != 2) {
        // Reuse two gap buckets nothing else fills: a same-direction issue and a turn.
        if (static_cast<bool>(lastIssueWasRead_) == isRead) dfwStats_.issueGapHist[1]++;
        else dfwStats_.issueGapHist[2]++;
    }
    lastIssueWasRead_ = isRead ? 1 : 0;
    if (!corePeriod_ || now < lastIssueTick_) return;
    const std::uint64_t gap = lastIssueTick_ ? static_cast<std::uint64_t>((now - lastIssueTick_) / corePeriod_) : 0;
    const int bucket = gap <= 3 ? static_cast<int>(gap) : gap < 8 ? 4 : gap < 16 ? 5 : gap < 32 ? 6 : 7;
    dfwStats_.issueGapHist[bucket]++;
    lastIssueTick_ = now;
}


std::uint64_t Biu::emitRead(const MemOp &op, int units, Tick now, std::vector<MemOp> subs) {
    // A stimulus row can pin the tag (op.stimTag) so both simulators carry the same
    // transaction id in their flit logs; 0xffffffff means "allocate one".
    const std::uint64_t tag = (op.stimTag != 0xffffffffu) ? op.stimTag : nextTag_++;
    Inflight f;
    f.op = op;
    f.subs = std::move(subs);
    const std::uint64_t nsums = f.subs.empty() ? 1 : static_cast<std::uint64_t>(f.subs.size());
    f.chan = op.chan >= 0 ? static_cast<std::size_t>(op.chan) : selectChannel(op.addr);
    f.target = amap_.target(op.addr);
    f.created = now;
    f.units = units;
    auto info = std::make_shared<ReqInfo>();
    info->requestId = tag;
    info->size = op.size;
    info->kind = ReqKind::Read;
    info->datSlot = -1;
    info->addr = op.addr;
    info->noAlloc = dfwParams_.enabled && noAllocOn_;
    f.info = info;
    submit_(request(tag, f, endpoints::ReadNoSnp), chan_[f.chan].first);
    if (cfg_.issueIntervalCycles > 0) nextIssueTick_ = now + static_cast<Tick>(cfg_.issueIntervalCycles) * corePeriod_;
    noteIssue(now, true);
    (f.chan ? ctr_.requestsPort1 : ctr_.requestsPort0)++;
    readOstd64B_ += units;
    readsInFlight_++;
    if (dfwParams_.enabled && dfwParams_.global) dfwParams_.global->reads.fetch_add(1, std::memory_order_relaxed);
    if (dfwParams_.enabled && dfwParams_.rd_serial && op.owner != UINT32_MAX) ++rdOwnerInflight_[op.owner];
    ctr_.maxReadOstd64B = std::max<std::int64_t>(ctr_.maxReadOstd64B, readOstd64B_);
    ctr_.maxReadInFlight = std::max<std::int64_t>(ctr_.maxReadInFlight, readsInFlight_);
    ctr_.readsIssued += static_cast<std::int64_t>(nsums);
    if (op.partial) ctr_.partialRequests++;
    inflight_.emplace(tag, std::move(f));
    return tag;
}

std::uint64_t Biu::emitWrite(const MemOp &op, Tick now, bool countStb, std::vector<MemOp> subs) {
    const std::uint64_t tag = (op.stimTag != 0xffffffffu) ? op.stimTag : nextTag_++;
    Inflight f;
    f.op = op;
    f.subs = std::move(subs);
    const std::uint64_t nsums = f.subs.empty() ? 1 : static_cast<std::uint64_t>(f.subs.size());
    f.chan = op.chan >= 0 ? static_cast<std::size_t>(op.chan) : selectChannel(op.addr);
    f.target = amap_.target(op.addr);
    f.created = now;
    f.units = 0;
    auto info = std::make_shared<ReqInfo>();
    info->requestId = tag;
    info->size = op.size;
    info->kind = reqKind(op.kind);
    info->datSlot = -1;
    info->addr = op.addr;
    f.info = info;
    std::uint16_t opcode = op.kind == MemOp::Kind::Write         ? endpoints::WriteNoSnp
                           : op.kind == MemOp::Kind::AtomicStore ? endpoints::AtomicStore
                                                                 : endpoints::AtomicLoad;
    submit_(request(tag, f, opcode), chan_[f.chan].first);
    if (cfg_.issueIntervalCycles > 0) nextIssueTick_ = now + static_cast<Tick>(cfg_.issueIntervalCycles) * corePeriod_;
    noteIssue(now, false);
    (f.chan ? ctr_.requestsPort1 : ctr_.requestsPort0)++;
    if (countStb) {
        stbUsed_++;
        ctr_.maxStoreBuffer = std::max<std::int64_t>(ctr_.maxStoreBuffer, stbUsed_);
        ctr_.maxWriteInFlight = std::max<std::int64_t>(ctr_.maxWriteInFlight, stbUsed_);
    }
    if (op.kind == MemOp::Kind::Write) ctr_.writesIssued += static_cast<std::int64_t>(nsums);
    else ctr_.atomicsIssued++;
    if (op.partial) ctr_.partialRequests++;
    inflight_.emplace(tag, std::move(f));
    return tag;
}

void Biu::issueReads(Tick now) {
    while (!readQ_.empty()) {
        if (!canIssueReq(now)) break;
        if (dfwParams_.fair_slack && dfwParams_.global && warmSchedOn_) {
            std::uint64_t mn = UINT64_MAX;
            for (std::uint32_t i = 0; i < 128; ++i) {
                const std::uint64_t v = dfwParams_.global->progress[i].load(std::memory_order_relaxed);
                if (v < mn) mn = v;
            }
            if (rdFairIssued_ > mn + dfwParams_.fair_slack &&
                readsInFlight_ >= static_cast<int>(dfwParams_.fair_window))
                return;
        }
        if (dfwParams_.enabled && dfwParams_.merge_max &&
            (dfwParams_.merge_wait || dfwParams_.merge_tmo)) {
            ReadIt head = readQ_.begin();
            ReadIt p = head;
            MemOp merged;
            if (!tryMergeRead(head, p, merged)) {
                const bool waitSize = dfwParams_.merge_wait && readQ_.size() < dfwParams_.merge_wait;
                const bool waitTmo = dfwParams_.merge_tmo && head->queuedAt &&
                                     now - head->queuedAt <
                                         static_cast<Tick>(dfwParams_.merge_tmo) * corePeriod_;
                if (waitSize && (dfwParams_.merge_tmo == 0 || waitTmo)) return;
            }
        }
        std::uint32_t gateOwner = UINT32_MAX;
        if (dfwParams_.enabled && dfwParams_.rd_serial) {
            for (const auto &kv : rdOwnerInflight_)
                if (kv.second > 0 && kv.first < gateOwner) gateOwner = kv.first;
        }
        ReadIt chosen = readQ_.end();
        ReadIt partner = chosen;
        MemOp merged;
        std::vector<MemOp> subs;
        MemOp op;
        int units = 0;
        std::uint32_t beats = 0;
        bool doMerge = false;

        // Strict FIFO by default. With read_ahead > 0, a head blocked by its link
        // window may be passed by a nearby read on another link that still has room,
        // so one saturated group does not stall every other destination of the core.
        const bool balance = dfwParams_.enabled && dfwParams_.balance && warmSchedOn_;
        // L1.5-confirmed reads are served locally by the COC and keep their
        // strict order; only 3DIO-window-blocked heads use the link lookahead.
        const bool headL15 = dfwParams_.enabled && !readQ_.empty() &&
            dfwCore_.read_kind(readQ_.begin()->link,
                static_cast<uint32_t>(std::max(1, static_cast<int>((readQ_.begin()->op.size + 63) / 64)))) ==
                srcfc_dfw::Kind::L15Read;
        const bool allowAhead = dfwParams_.enabled && dfwParams_.read_ahead && warmSchedOn_ && !headL15;
        std::size_t scanned = 0;
        std::size_t visited = 0;
        std::uint32_t bestLoad = UINT32_MAX;
        std::uint32_t bestTie = UINT32_MAX;
        for (ReadIt it = readQ_.begin(); it != readQ_.end(); ++it) {
            if (it != readQ_.begin()) {
                if (balance) {
                    if (visited >= dfwParams_.balance) break;
                } else if (!allowAhead || scanned >= dfwParams_.read_ahead) {
                    break;
                }
            }
            ++visited;
            if (dfwParams_.enabled && dfwParams_.rd_serial && gateOwner != UINT32_MAX &&
                it->op.owner != UINT32_MAX && it->op.owner > gateOwner)
                break;
            ReadIt candPartner = it;
            MemOp candMerged;
            bool candDoMerge = tryMergeRead(it, candPartner, candMerged);
            MemOp candOp = it->op;
            if (candDoMerge) candOp = candMerged;
            const int candUnits = static_cast<int>((candOp.size + 63) / 64);
            const std::uint32_t candBeats = static_cast<std::uint32_t>(std::max(1, candUnits));
            if (readsInFlight_ >= cfg_.robDepth) break;
            if (readOstd64B_ + candUnits > cfg_.readOstd64B) break;
            if (cfg_.cbusyEn && readOstd64B_ > 0 && readOstd64B_ + candUnits > throttle_.limit(now)) {
                ctr_.throttleStalls++;
                return;
            }
            if (dfwParams_.enabled) {
                if (!dfwCore_.lock_ok(it->link)) {
                    if (it == readQ_.begin()) {
                        dfwStats_.lkRdBlocks++;
                        break;
                    }
                    ++scanned;
                    continue;
                }
                if (!dfwCore_.can_issue_read(it->link, candBeats)) {
                    ++scanned;
                    continue;
                }
                if (dfwParams_.cell_cred && !cellRoom(cellKey(it->link, it->lane))) {
                    if (it == readQ_.begin() && !balance) break;
                    ++scanned;
                    continue;
                }
            }
            if (balance) {
                const bool fastHead = dfwParams_.cell_cred && it == readQ_.begin();
                const std::uint32_t load =
                    dfwCore_.rd_inflight(it->link) + dfwCore_.l15_inflight(it->link);
                // On equal window load spread the cores' starting link group by core id, so
                // every core does not walk the same link in lockstep and burst one shared bank.
                std::uint32_t tie =
                    (static_cast<std::uint32_t>(it->link) + 8u -
                     (coreId_ % 8u)) % 8u;
                bool take = false;
                if (fastHead) {
                    take = true;
                    bestLoad = load;
                    bestTie = 0;
                } else if (dfwParams_.rd_rot) {
                    const std::uint64_t unit = std::uint64_t(1) << dfwParams_.rd_shift;
                    const std::uint32_t phase =
                        static_cast<std::uint32_t>((it->op.addr / unit) % dfwParams_.rd_rot);
                    const std::uint32_t cur = (coreId_ + rdRotSeq_) % dfwParams_.rd_rot;
                    tie = (phase + dfwParams_.rd_rot - cur) % dfwParams_.rd_rot;
                    take = chosen == readQ_.end() || tie < bestTie;
                } else {
                    take = chosen == readQ_.end() ||
                           load < bestLoad || (load == bestLoad && tie < bestTie);
                }
                if (!take) continue;
                bestLoad = load;
                bestTie = tie;
                chosen = it;
                partner = candPartner;
                merged = candMerged;
                doMerge = candDoMerge;
                op = candOp;
                units = candUnits;
                beats = candBeats;
                subs.clear();
                if (candDoMerge) {
                    subs.push_back(it->op);
                    subs.push_back(candPartner->op);
                    if (subs[0].addr > subs[1].addr) std::swap(subs[0], subs[1]);
                }
                if (fastHead) break;
                if (dfwParams_.rd_rot && tie == 0) break;
                continue;
            }
            chosen = it;
            partner = candPartner;
            merged = candMerged;
            doMerge = candDoMerge;
            op = candOp;
            units = candUnits;
            beats = candBeats;
            if (candDoMerge) {
                subs.push_back(it->op);
                subs.push_back(candPartner->op);
                if (subs[0].addr > subs[1].addr) std::swap(subs[0], subs[1]);
            }
            break;
        }
        if (chosen == readQ_.end()) return;
        const std::uint32_t ckey = cellKey(chosen->link, chosen->lane);
        const std::uint64_t tag = emitRead(op, units, now, std::move(subs));
        cellTake(ckey);
        if (dfwParams_.enabled && dfwParams_.rd_rot) ++rdRotSeq_;
        if (dfwParams_.enabled && dfwParams_.fair_slack && dfwParams_.global && warmSchedOn_) {
            ++rdFairIssued_;
            if (coreId_ < 128)
                dfwParams_.global->progress[coreId_].store(rdFairIssued_, std::memory_order_relaxed);
        }
        if (dfwParams_.enabled) {
            if (dfwCore_.read_kind(chosen->link, beats) == srcfc_dfw::Kind::DioRead &&
                dfwCore_.rd_inflight(chosen->link) + beats > dfwParams_.priv)
                dfwStats_.rdBorrowIssues++;
            const auto kind = dfwCore_.on_issue_read(chosen->link, beats);
            if (kind == srcfc_dfw::Kind::L15Read) dfwStats_.l15Issues++;
            dfwTxn_.add(tag, chosen->link, kind, beats, ckey);
        }
        if (doMerge) {
            untrackReadIt(partner);
            readQ_.erase(partner);
        }
        untrackReadIt(chosen);
        readQ_.erase(chosen);
    }
}

std::uint64_t Biu::portKey(std::uint64_t addr) const {
    const fabric::GlobalPortId &t = amap_.target(addr);
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(t.die)) << 32) | t.port;
}

void Biu::flushQueuedWrites(Tick now) {
    flushWrites_ = true;
    if (dfwParams_.enabled) dfwIssue(now);
}

bool Biu::dfwWriteWake() const {
    return dfwParams_.enabled && dfwParams_.wr_defer_global && dfwParams_.global && !writeQ_.empty() &&
           readQ_.empty() && readsInFlight_ == 0 &&
           dfwParams_.global->reads.load(std::memory_order_relaxed) > 0;
}

void Biu::pushWrite(const MemOp &op, Tick now) {
    ASSERT(canAcceptWrite(), "store buffer full");
    if (dfwParams_.enabled && op.kind == MemOp::Kind::Write) {
        const std::uint32_t link = linkGroupFn_ ? linkGroupFn_(op.addr) : 0;
        const std::uint64_t home = dfwParams_.wgroup ? portKey(op.addr) : 0;
        // Every write is queued and leaves in order. Issuing the ones the window accepts
        // immediately, and the rest later, splits one burst across two paths and reorders it.
        writeQ_.push_back({op, link, now, home});
        if (dfwParams_.cell_cred && laneGroupFn_) writeQ_.back().lane = laneGroupFn_(op.addr) & 3u;
        writeByAddr_.emplace(op.addr, std::prev(writeQ_.end()));
        stbUsed_++;
        ctr_.maxStoreBuffer = std::max<std::int64_t>(ctr_.maxStoreBuffer, stbUsed_);
        ctr_.maxWriteInFlight = std::max<std::int64_t>(ctr_.maxWriteInFlight, stbUsed_);
        return;
    }
    emitWrite(op, now, /*countStb=*/true);
}

void Biu::issueDfwReads(Tick now) {
    while (!readQ_.empty()) {
        if (readsInFlight_ >= cfg_.robDepth) break;
        // Issue in queue order, the same order flow control off uses. Skipping ahead to a
        // later read reorders the burst and stretches the slowest block.
        ReadIt hit = readQ_.begin();
        const QueuedOp &head = *hit;
        const int units = std::max(1, static_cast<int>((head.op.size + 63) / 64));
        if (readOstd64B_ + units > cfg_.readOstd64B) break;
        if (!dfwCore_.lock_ok(head.link)) {
            dfwStats_.lkRdBlocks++;
            break;
        }
        if (!dfwCore_.can_issue_read(head.link, static_cast<std::uint32_t>(units))) break;
        const std::uint32_t ckey = cellKey(head.link, head.lane);
        if (dfwParams_.cell_cred && !cellRoom(ckey)) break;
        QueuedOp q = *hit;
        untrackReadIt(hit);
        readQ_.pop_front();
        const std::uint32_t beats = static_cast<std::uint32_t>(units);
        const auto predKind = dfwCore_.read_kind(q.link, beats);
        if (predKind == srcfc_dfw::Kind::DioRead && dfwCore_.rd_inflight(q.link) + beats > dfwParams_.priv) {
            dfwStats_.rdBorrowIssues++;
        }
        const std::uint64_t tag = emitRead(q.op, units, now);
        cellTake(ckey);
        const auto kind = dfwCore_.on_issue_read(q.link, beats);
        if (kind == srcfc_dfw::Kind::L15Read) dfwStats_.l15Issues++;
        dfwTxn_.add(tag, q.link, kind, beats, ckey);
    }
}

void Biu::issueDfwWrites(Tick now) {
    // Read/write phase separation: while the core still has reads queued or in flight,
    // let them drain first. The store buffer absorbs the block's writes so the next
    // tile's loads can still be issued; once the reads finish, the writes go out
    // together and allocate their L2 lines over clean read-filled lines.
    if (dfwParams_.wr_defer_reads &&
        (!readQ_.empty() || readsInFlight_ >= static_cast<int>(dfwParams_.wr_defer_reads)))
        return;
    if (dfwParams_.wr_defer_global && dfwParams_.global && !writeQ_.empty() &&
        (dfwParams_.global->reads.load(std::memory_order_relaxed) > 0 || !readQ_.empty() ||
         readsInFlight_ > 0))
        return;
    if (dfwParams_.wgroup && !writeQ_.empty() &&
        (!dfwCore_.read_issued() || dfwParams_.wgroup_mixed)) {
        // Home-grouped burst scheduling. Keep a window of writes queued so requests to one
        // target HA (and therefore one DRAM channel/row) leave back to back instead of
        // interleaving one row per core. At block end the core releases the window early.
        const bool full = writeQ_.size() >= dfwParams_.wgroup;
        const bool tmo = dfwParams_.wgroup_tmo && writeQ_.front().queuedAt &&
                         now - writeQ_.front().queuedAt >=
                             static_cast<Tick>(dfwParams_.wgroup_tmo) * corePeriod_;
        if (!full && !flushWrites_ && !tmo) return;
        struct Item {
            MemOp op;
            std::uint32_t link = 0;
            std::uint64_t home = 0;
            std::uint32_t lane = 0;
            std::vector<MemOp> subs;
        };
        std::vector<Item> items;
        items.reserve(writeQ_.size());
        const bool mergeOn = dfwParams_.wmerge_max != 0;
        if (mergeOn) {
            std::vector<WriteIt> all;
            all.reserve(writeQ_.size());
            for (WriteIt it = writeQ_.begin(); it != writeQ_.end(); ++it) all.push_back(it);
            std::unordered_set<const QueuedOp *> used;
            for (WriteIt it : all) {
                if (used.count(&*it)) continue;
                WriteIt partner = writeQ_.end();
                MemOp merged;
                if (tryMergeWrite(it, partner, merged) && !used.count(&*partner)) {
                    used.insert(&*it);
                    used.insert(&*partner);
                    Item item;
                    item.op = merged;
                    item.link = it->link;
                    item.home = it->home;
                    item.lane = it->lane;
                    item.subs.push_back(it->op);
                    item.subs.push_back(partner->op);
                    if (item.subs[0].addr > item.subs[1].addr) std::swap(item.subs[0], item.subs[1]);
                    items.push_back(std::move(item));
                    continue;
                }
                used.insert(&*it);
                Item item;
                item.op = it->op;
                item.link = it->link;
                item.home = it->home;
                item.lane = it->lane;
                items.push_back(std::move(item));
            }
        } else {
            for (WriteIt it = writeQ_.begin(); it != writeQ_.end(); ++it) {
                Item item;
                item.op = it->op;
                item.link = it->link;
                item.home = it->home;
                item.lane = it->lane;
                items.push_back(std::move(item));
            }
        }
        writeQ_.clear();
        writeByAddr_.clear();
        // Every core has the same low-address sequence, so all cores would otherwise target the
        // same home agent in lockstep. A core-specific permutation spreads the groups over HAs.
        auto mix = [&](std::uint64_t h) {
            std::uint64_t x = h ^ (static_cast<std::uint64_t>(coreId_ + 1) * 0x9e3779b97f4a7c15ULL);
            x ^= x >> 33;
            x *= 0xff51afd7ed558ccdULL;
            x ^= x >> 33;
            x *= 0xc4ceb9fe1a85ec53ULL;
            x ^= x >> 33;
            return x;
        };
        std::stable_sort(items.begin(), items.end(), [&](const Item &a, const Item &b) {
            const std::uint64_t ha = mix(a.home), hb = mix(b.home);
            return ha != hb ? ha < hb : a.home < b.home;
        });
        std::size_t idx = 0;
        for (; idx < items.size(); ++idx) {
            Item &item = items[idx];
            const std::uint32_t beats = std::max<std::uint32_t>(1, (item.op.size + 63) / 64);
            if (!dfwCore_.lock_ok_write(item.link) || !dfwCore_.can_issue_write(item.link, beats)) break;
            const std::uint32_t ckey = cellKey(item.link, item.lane);
            if (dfwParams_.cell_cred && !cellRoom(ckey)) break;
            if (dfwParams_.wwin && dfwCore_.wr_inflight(item.link) >= dfwParams_.wwin) dfwStats_.wrBorrowIssues++;
            const std::uint64_t tag =
                emitWrite(item.op, now, /*countStb=*/false, std::move(item.subs));
            cellTake(ckey);
            dfwCore_.on_issue_write(item.link, beats);
            dfwStats_.wqMax = std::max<std::uint64_t>(dfwStats_.wqMax, dfwCore_.wr_unsent());
            dfwTxn_.add(tag, item.link, srcfc_dfw::Kind::Write, beats, ckey);
        }
        for (; idx < items.size(); ++idx) {
            QueuedOp q;
            q.op = items[idx].op;
            q.link = items[idx].link;
            q.queuedAt = now;
            q.home = items[idx].home;
            q.lane = items[idx].lane;
            q.subs = std::move(items[idx].subs);
            writeQ_.push_back(std::move(q));
            writeByAddr_.emplace(writeQ_.back().op.addr, std::prev(writeQ_.end()));
        }
        if (writeQ_.empty()) flushWrites_ = false;
        return;
    }
    const std::size_t depth = std::max<std::size_t>(1, dfwParams_.lookahead);
    const bool mergeOn = dfwParams_.wmerge_max != 0;
    while (!writeQ_.empty()) {
        WriteIt head = writeQ_.begin();
        if (mergeOn) {
            WriteIt partner = writeQ_.end();
            MemOp merged;
            if (tryMergeWrite(head, partner, merged)) {
                const std::uint32_t beats = std::max<std::uint32_t>(1, (merged.size + 63) / 64);
                const std::uint32_t link = head->link;
                const std::uint32_t ckey = cellKey(link, head->lane);
                if (!dfwCore_.lock_ok_write(link) || !dfwCore_.can_issue_write(link, beats)) break;
                if (dfwParams_.cell_cred && !cellRoom(ckey)) break;
                MemOp a = head->op;
                MemOp b = partner->op;
                untrackWriteIt(partner);
                writeQ_.erase(partner);
                untrackWriteIt(head);
                writeQ_.erase(head);
                if (dfwParams_.wwin && dfwCore_.wr_inflight(link) >= dfwParams_.wwin) dfwStats_.wrBorrowIssues++;
                const std::uint64_t tag = emitWrite(merged, now, /*countStb=*/false, {a, b});
                cellTake(ckey);
                dfwCore_.on_issue_write(link, beats);
                dfwStats_.wqMax = std::max<std::uint64_t>(dfwStats_.wqMax, dfwCore_.wr_unsent());
                dfwTxn_.add(tag, link, srcfc_dfw::Kind::Write, beats, ckey);
                continue;
            }
            // No partner queued yet: hold the head while the pairing window can still fill.
            // In load-adaptive mode this batching only runs above the production request
            // envelope; a core inside its normal budget issues writes immediately.
            bool hold = false;
            if (!dfwCore_.write_gate_bypass() && !dfwCore_.read_issued()) {
                if (dfwParams_.wmerge_wait && writeQ_.size() < dfwParams_.wmerge_wait) hold = true;
                if (dfwParams_.wmerge_tmo && head->queuedAt &&
                    now - head->queuedAt < static_cast<Tick>(dfwParams_.wmerge_tmo) * corePeriod_)
                    hold = true;
            }
            if (hold) break;
        }
        // A blocked head may only be passed by a later write to the same link. That keeps a run of
        // writes on one saturated link from stalling the burst, which is where the write-only cases
        // gain, without reordering a burst whose links alternate, which is where g02 loses.
        const std::uint32_t headLink = head->link;
        const bool skipOther = dfwCore_.write_skip_other();
        const bool wrRot = dfwParams_.enabled && dfwParams_.wr_rot;
        const std::size_t limit = std::min(depth, writeQ_.size());
        WriteIt pick = writeQ_.end();
        std::uint32_t bestTie = UINT32_MAX;
        std::size_t i = 0;
        for (WriteIt it = writeQ_.begin(); it != writeQ_.end() && i < limit; ++it, ++i) {
            if (i > 0 && it->link != headLink && !skipOther && !wrRot) continue;
            const std::uint32_t beats = std::max<std::uint32_t>(1, (it->op.size + 63) / 64);
            if (!dfwCore_.lock_ok_write(it->link) || !dfwCore_.can_issue_write(it->link, beats)) {
                if (i == 0) dfwStats_.lkWrBlocks++;
                continue;
            }
            if (dfwParams_.cell_cred && !cellRoom(cellKey(it->link, it->lane))) continue;
            if (wrRot) {
                const std::uint64_t unit = std::uint64_t(1) << dfwParams_.wr_shift;
                const std::uint32_t phase =
                    static_cast<std::uint32_t>((it->op.addr / unit) % dfwParams_.wr_rot);
                const std::uint32_t cur = (coreId_ + wrRotSeq_) % dfwParams_.wr_rot;
                const std::uint32_t tie = (phase + dfwParams_.wr_rot - cur) % dfwParams_.wr_rot;
                if (pick != writeQ_.end() && tie >= bestTie) continue;
                bestTie = tie;
                pick = it;
                if (tie == 0) break;
                continue;
            }
            pick = it;
            break;
        }
        if (pick == writeQ_.end()) break;
        QueuedOp q = *pick;
        untrackWriteIt(pick);
        writeQ_.erase(pick);
        const std::uint32_t beats = std::max<std::uint32_t>(1, (q.op.size + 63) / 64);
        if (dfwParams_.wwin && dfwCore_.wr_inflight(q.link) >= dfwParams_.wwin) dfwStats_.wrBorrowIssues++;
        // This write was counted in the store buffer when it was queued.
        const std::uint32_t ckey = cellKey(q.link, q.lane);
        const std::uint64_t tag = emitWrite(q.op, now, /*countStb=*/false);
        cellTake(ckey);
        if (dfwParams_.enabled && dfwParams_.wr_rot) ++wrRotSeq_;
        dfwCore_.on_issue_write(q.link, beats);
        dfwStats_.wqMax = std::max<std::uint64_t>(dfwStats_.wqMax, dfwCore_.wr_unsent());
        dfwTxn_.add(tag, q.link, srcfc_dfw::Kind::Write, beats, ckey);
    }
}

void Biu::dfwService(Tick now) {
    if (!dfwParams_.enabled) return;
    // The admission state machine is still counted in requester cycles, but the
    // decision to issue is not. A clock edge only ever reopened the windows; the
    // requests themselves left the core the moment the pipeline produced them, so
    // holding them to the next edge stretches every transfer by part of a cycle.
    while (dfwEdgeTick_ + corePeriod_ <= now) {
        ++dfwCycle_;
        const auto latch = dfwCore_.end_cycle();
        if (latch.busy && dfwStats_.firstBusyNs == 0.0) {
            dfwStats_.firstBusyNs = fabric::ticksToNs(now);
        }
        if (!dfwCore_.invariant_ok()) dfwStats_.poolMismatch++;
        dfwCore_.begin_cycle();
        for (std::uint32_t l = 0; l < 8; ++l)
            if (dfwCore_.hold(l) > 0) dfwStats_.closedLinkCycles++;
        const std::uint32_t tmo = dfwCore_.expire_timers();
        if (tmo) {
            dfwStats_.l15Timeouts += tmo;
            dfwStats_.markFlips += tmo;
        }
        dfwEdgeTick_ += corePeriod_;
    }
    // Write-data beats the port has taken free their place in the write window now,
    // not at the next edge, or the window stays shut for a beat that already left.
    while (pendingWriteBeatsSent_ > 0) {
        dfwCore_.on_write_beat_sent();
        --pendingWriteBeatsSent_;
    }
    dfwIssue(now);
}

void Biu::dfwIssue(Tick now) {
    if (!dfwParams_.enabled || pumpDefer_) return;
    if (dfwParams_.wr_first) {
        issueDfwWrites(now);
        issueReads(now);
    } else {
        issueReads(now);
        issueDfwWrites(now);
    }
}

void Biu::endPumpDefer(Tick now) {
    if (!pumpDefer_) return;
    pumpDefer_ = false;
    if (!dfwParams_.enabled) return;
    issueReads(now);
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
            srcfc_dfw::TxnTable::Entry pe;
            if (dfwTxn_.peek_write(t->tag, pe)) dfwCore_.on_write_level(pe.link, t->lockLevel);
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
        std::vector<MemOp> wsubs = std::move(f.subs);
        const std::size_t nsubs = wsubs.empty() ? 1 : wsubs.size();
        stbUsed_ -= static_cast<int>(nsubs);
        if (op.kind == MemOp::Kind::Write) {
            ctr_.writesCompleted += static_cast<std::int64_t>(nsubs);
            if (dfwParams_.enabled) {
                srcfc_dfw::TxnTable::Entry e;
                if (dfwTxn_.on_write_comp(t->tag, e)) {
                    cellDrop(e.cell);
                    dfwCore_.on_write_done(e.link, e.beats);
                    if (corePeriod_) dfwCore_.on_write_latency(static_cast<std::uint32_t>((now - f.created) / corePeriod_));
                }
            }
        } else {
            ctr_.atomicsCompleted++;
        }
        ctr_.bytesWritten += op.size;
        for (std::size_t k = 0; k < nsubs; ++k) ctr_.writeLatencyNs.add(latNs);
        inflight_.erase(it);
        if (wsubs.empty()) done_(op, now);
        else for (const MemOp &so : wsubs) done_(so, now);
        return;
    }
    MemOp op = f.op;
    if (op.kind == MemOp::Kind::Read) {
        ASSERT(t->opcode == endpoints::CompData, "core BIU: read completed by opcode " << t->opcode);
        const std::uint64_t nsubs = f.subs.empty() ? 1 : static_cast<std::uint64_t>(f.subs.size());
        readOstd64B_ -= f.units;
        readsInFlight_--;
        if (dfwParams_.enabled && dfwParams_.global) dfwParams_.global->reads.fetch_sub(1, std::memory_order_relaxed);
        if (dfwParams_.enabled && dfwParams_.rd_serial && op.owner != UINT32_MAX) {
            auto oi = rdOwnerInflight_.find(op.owner);
            if (oi != rdOwnerInflight_.end() && --oi->second <= 0) rdOwnerInflight_.erase(oi);
        }
        ctr_.readsCompleted += static_cast<std::int64_t>(nsubs);
        ctr_.bytesRead += op.size;
        ctr_.readLatencyNs.add(latNs);
        if (dfwParams_.enabled && dfwParams_.rate_steer && dfwParams_.lat_target && corePeriod_) {
            const std::uint64_t cyc = now / corePeriod_;
            if (rdRateStart_ == 0) rdRateStart_ = cyc;
            if (++rdRateCount_ >= dfwParams_.pool_int) {
                const std::uint64_t iv = cyc > rdRateStart_ ? cyc - rdRateStart_ : 1;
                rdRateStart_ = cyc;
                rdRateCount_ = 0;
                dfwCore_.on_read_rate_interval(iv);
            }
        }
        if (dfwParams_.enabled) {
            bool firstBeat = true;
            while (true) {
                const auto bt = dfwTxn_.on_read_beat(t->tag);
                if (!bt.tracked) break;
                if (firstBeat) {
                    dfwCore_.on_lock_level(bt.e.link, t->lockLevel);
                    firstBeat = false;
                }
                if (bt.last) cellDrop(bt.e.cell);
                const std::uint32_t lv =
                    (t->dfwSrc == srcfc_dfw::kSrcCocL15) ? 0u : static_cast<std::uint32_t>(t->dfwLevel);
                if (dfwCore_.on_read_beat(bt.e.link, lv, t->dfwSrc)) dfwStats_.markFlips++;
                if (bt.last) {
                    const bool actualL15 = (t->dfwSrc == srcfc_dfw::kSrcCocL15);
                    const bool predL15 = (bt.e.kind == srcfc_dfw::Kind::L15Read);
                    if (actualL15 != predL15) dfwStats_.mispredict++;
                    dfwCore_.on_read_done(bt.e.link, bt.e.kind, bt.e.beats);
                    if (corePeriod_)
                        dfwCore_.on_read_latency(static_cast<std::uint32_t>((now - f.created) / corePeriod_));
                    break;
                }
            }
        }
    } else {
        const std::uint16_t want = op.kind == MemOp::Kind::AtomicLoad ? endpoints::CompData : endpoints::Comp;
        ASSERT(t->opcode == want, "core BIU: write completed by opcode " << t->opcode);
        std::vector<MemOp> wsubs = std::move(f.subs);
        const std::size_t nsubs = wsubs.empty() ? 1 : wsubs.size();
        stbUsed_ -= static_cast<int>(nsubs);
        if (op.kind == MemOp::Kind::Write) {
            ctr_.writesCompleted += static_cast<std::int64_t>(nsubs);
            if (dfwParams_.enabled) {
                srcfc_dfw::TxnTable::Entry e;
                if (dfwTxn_.on_write_comp(t->tag, e)) {
                    cellDrop(e.cell);
                    dfwCore_.on_write_done(e.link, e.beats);
                    if (corePeriod_) dfwCore_.on_write_latency(static_cast<std::uint32_t>((now - f.created) / corePeriod_));
                }
            }
        } else {
            ctr_.atomicsCompleted++;
        }
        ctr_.bytesWritten += op.size;
        for (std::size_t k = 0; k < nsubs; ++k) ctr_.writeLatencyNs.add(latNs);
        inflight_.erase(it);
        if (wsubs.empty()) done_(op, now);
        else for (const MemOp &so : wsubs) done_(so, now);
        return;
    }
    std::vector<MemOp> subs = std::move(f.subs);
    inflight_.erase(it);
    if (op.kind == MemOp::Kind::Read && !subs.empty()) {
        for (const MemOp &so : subs) done_(so, now);
    } else {
        done_(op, now);
    }
}
} // namespace coresim
