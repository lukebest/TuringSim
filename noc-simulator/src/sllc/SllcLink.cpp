#include "sllc/SllcLink.h"
#include "endpoints/Protocol.h"
#include "fabric/CalibTrace.h"
#include "Utils.h"
#include <algorithm>

namespace sllc {

using fabric::LinkFlit;
using fabric::Tick;

namespace {

void maxInto(fabric::Stats &s, const std::string &key, double v) {
    if (!s.has(key) || s.get(key) < v) s.set(key, v);
}

std::uint64_t calibGlobTx(const fabric::Transaction &tx) {
    const bool isReq = tx.channel == fabric::Channel::REQ || tx.channel == fabric::Channel::SNP;
    fabric::GlobalPortId cocPort = isReq ? tx.src : tx.dst;
    std::uint64_t tag = tx.tag;
    if (isReq && (tx.opcode == endpoints::ReadShared || tx.opcode == endpoints::MakeUnique ||
                  tx.opcode == endpoints::WriteBackFull) && tx.payload) {
        const auto *info = static_cast<const endpoints::ReqInfo *>(tx.payload.get());
        if (info && info->origRequester.valid()) {
            cocPort = info->origRequester;
            tag = info->origTag;
        }
    }
    return (static_cast<std::uint64_t>(cocPort.die) << 48) |
           (static_cast<std::uint64_t>(cocPort.port & 0xFFFFu) << 32) |
           static_cast<std::uint32_t>(tag);
}

} // namespace

class SllcLink::Port : public fabric::LinkPort {
  public:
    Port(SllcLink &l, int i) : l_(l), index(i) {}

    int credits(Channel ch, int sub) const override {
        const int c = fabric::idx(ch);
        if (sub < 0 || sub >= l_.cfg_.subChannels[c]) return 0;
        return std::max(0, l_.cfg_.rxBuf[c] - used[c][sub]);
    }

    void send(LinkFlit f, Tick now) override {
        ASSERT(f.txn, "SLLC " << l_.name_ << ": send without transaction");
        const Channel ch = f.txn->channel;
        const int c = fabric::idx(ch), sub = f.txn->subChannel;
        ASSERT(credits(ch, sub) > 0, "SLLC " << l_.name_ << " port " << index << ": " << fabric::channelName(ch)
                                             << " sub " << sub << " sent without credit");
        used[c][sub]++;
        l_.held_++;
        inbox.push_back({now, std::move(f)});
    }

    void bind(fabric::LinkPeer *p) override { peer = p; }

    SllcLink &l_;
    const int index;
    fabric::LinkPeer *peer = nullptr;
    std::array<std::array<Fifo, kMaxSub>, kChannelCount> rx, pipe, tx;
    std::array<std::array<int, kMaxSub>, kChannelCount> used{}, returning{};
    std::deque<std::pair<Tick, LinkFlit>> inbox;
    std::size_t rrStream = 0;
    std::size_t rrCtrl = 0;
    std::size_t rrDat = 0;
    std::size_t rrReqSnp = 0;
    std::size_t rrRsp = 0;
    std::array<int, kMaxSub> datBitsRem{};
    std::array<int, kMaxSub> datReserved{};
    int pldCarry = 0;
};

SllcLink::SllcLink(std::string name, const SllcConfig &cfg) : name_(std::move(name)), cfg_(cfg) {
    cfg_.validate(name_);
    ports_[0] = std::make_unique<Port>(*this, 0);
    ports_[1] = std::make_unique<Port>(*this, 1);
    const int datIdx = fabric::idx(Channel::DAT);
    const int reqIdx = fabric::idx(Channel::REQ);
    const int rspIdx = fabric::idx(Channel::RSP);
    const int snpIdx = fabric::idx(Channel::SNP);
    for (int c = 0; c < kChannelCount; c++) {
        for (int sub = 0; sub < cfg_.subChannels[c]; sub++) {
            streams_.push_back({c, sub});
            if (c == datIdx)
                datStreams_.push_back({c, sub});
            else
                ctrlStreams_.push_back({c, sub});
        }
    }
    const int reqSnpMax = std::max(cfg_.subChannels[reqIdx], cfg_.subChannels[snpIdx]);
    for (int sub = 0; sub < reqSnpMax; sub++) {
        if (sub < cfg_.subChannels[reqIdx]) reqSnpStreams_.push_back({reqIdx, sub});
        if (sub < cfg_.subChannels[snpIdx]) reqSnpStreams_.push_back({snpIdx, sub});
    }
    for (int sub = 0; sub < cfg_.subChannels[rspIdx]; sub++) rspStreams_.push_back({rspIdx, sub});
}

SllcLink::~SllcLink() = default;

fabric::LinkPort &SllcLink::port(int i) {
    ASSERT(i == 0 || i == 1, "SLLC " << name_ << ": no port " << i);
    return *ports_[i];
}

void SllcLink::elaborate(fabric::SimKernel &k) {
    for (auto &p : ports_) ASSERT(p->peer, "SLLC " << name_ << " port " << p->index << " is not bound");
    kernel_ = &k;
    domain_ = k.addDomain("sllc_clk", cfg_.phyGhz);
    k.addClocked(domain_, this);
}

void SllcLink::evaluate(fabric::Cycle cycle) {
    cycle_ = cycle;
    if (!held_ && !pendingCredits_) return;
    recvChiFlit();
    pipe2tx();
    sendChiFlit();
    sendChiCredit();
    rx2pipe();
}

void SllcLink::recvChiFlit() {
    const Tick now = kernel_->now();
    for (auto &pp : ports_) {
        Port &p = *pp;
        while (!p.inbox.empty() && p.inbox.front().first < now) {
            LinkFlit f = std::move(p.inbox.front().second);
            p.inbox.pop_front();
            const int c = fabric::idx(f.txn->channel), sub = f.txn->subChannel;
            Fifo &q = p.rx[c][sub];
            ASSERT(static_cast<int>(q.size()) < cfg_.rxBuf[c],
                   "SLLC " << name_ << " port " << p.index << " " << fabric::channelName(f.txn->channel) << " sub "
                           << sub << ": rx buffer full");
            q.push_back({std::move(f), cycle_, cycle_});
            if (auto *ct = fabric::CalibTrace::active(); ct && q.back().f.seq == 0 && q.back().f.txn) {
                const auto &tx = *q.back().f.txn;
                ct->record(now, "SLLC_RX", tx.src.die, static_cast<std::uint32_t>(p.index),
                           calibGlobTx(tx), static_cast<std::uint64_t>(tx.id), tx.channel, tx.opcode, tx.addr,
                           tx.sizeBytes, static_cast<std::int64_t>(p.index));
            }
            ChanStats &st = stats_[p.index][c];
            st.flitsIn++;
            st.rxPeak = std::max(st.rxPeak, static_cast<int>(q.size()));
        }
    }
}

void SllcLink::pipe2tx() {
    for (auto &po : ports_) {
        Port &o = *po;
        for (int c = 0; c < kChannelCount; c++) {
            for (int sub = 0; sub < cfg_.subChannels[c]; sub++) {
                Fifo &pq = o.pipe[c][sub];
                Fifo &tq = o.tx[c][sub];
                while (!pq.empty() && pq.front().ready <= cycle_ && static_cast<int>(tq.size()) < cfg_.txBuf[c]) {
                    tq.push_back(std::move(pq.front()));
                    pq.pop_front();
                    stats_[o.index][c].txPeak = std::max(stats_[o.index][c].txPeak, static_cast<int>(tq.size()));
                }
            }
        }
    }
}

void SllcLink::sendChiFlit() {
    const Tick now = kernel_->now();
    for (auto &po : ports_) {
        Port &o = *po;
        for (int c = 0; c < kChannelCount; c++) {
            const Channel ch = static_cast<Channel>(c);
            for (int sub = 0; sub < cfg_.subChannels[c]; sub++) {
                Fifo &q = o.tx[c][sub];
                while (!q.empty()) {
                    if (o.peer->credits(ch, sub) <= 0) {
                        txBlocked_++;
                        break;
                    }
                    Entry e = std::move(q.front());
                    q.pop_front();
                    held_--;
                    ChanStats &st = stats_[o.index][c];
                    st.flitsOut++;
                    st.datBytes += e.f.bytes;
                    const fabric::Cycle transit = cycle_ - e.recv;
                    st.transitSum += static_cast<std::uint64_t>(transit);
                    st.transitMax = std::max(st.transitMax, transit);
                    if (auto *ct = fabric::CalibTrace::active(); ct && e.f.seq == 0 && e.f.txn) {
                        const auto &tx = *e.f.txn;
                        ct->record(now, "SLLC_TX", tx.dst.die, static_cast<std::uint32_t>(o.index),
                                   calibGlobTx(tx), static_cast<std::uint64_t>(tx.id), ch, tx.opcode, tx.addr,
                                   tx.sizeBytes, static_cast<std::int64_t>(transit));
                    }
                    o.peer->accept(std::move(e.f), now);
                }
            }
        }
    }
}

void SllcLink::sendChiCredit() {
    for (auto &pp : ports_)
        for (int c = 0; c < kChannelCount; c++)
            for (int sub = 0; sub < kMaxSub; sub++) {
                pp->used[c][sub] -= pp->returning[c][sub];
                pendingCredits_ -= pp->returning[c][sub];
                pp->returning[c][sub] = 0;
            }
}

void SllcLink::rx2pipe() {
    const int lat = cfg_.pipelineLatency();
    const int datIdx = fabric::idx(Channel::DAT);
    const int cycBudget = cfg_.pldBitsPerCycle();
    const int datBits = cfg_.flitBits[datIdx];
    const bool twoDatFits =
        (cycBudget >= 2 * datBits) && (cfg_.maxFlitsPerCycle[datIdx] == 0 || cfg_.maxFlitsPerCycle[datIdx] >= 2);
    constexpr int kDatSegBits = 152;
    const int mode = cfg_.txPldPackMode;
    const bool segLaneMode = (mode == 3) && (cfg_.laneCnt > 1);
    const bool streamMode = (mode == 2) && (cfg_.laneCnt > 1);
    for (int srcIdx = 0; srcIdx < 2; srcIdx++) {
        Port &in = *ports_[srcIdx];
        Port &out = *ports_[srcIdx ^ 1];
        if (segLaneMode) {
            in.pldCarry = 0;
            std::array<int, kChannelCount> packed{};
            auto tryPackWhole = [&](const Stream &st, int &laneBudget, bool &lanePackedAny, bool &lanePackedDat) -> bool {
                const int c = st.ch;
                const int sub = st.sub;
                Fifo &rq = in.rx[c][sub];
                if (rq.empty()) return false;
                if (cfg_.maxFlitsPerCycle[c] > 0 && packed[c] >= cfg_.maxFlitsPerCycle[c]) return false;
                if (!cfg_.txPldDatMixEnable && lanePackedDat) return false;
                const int bits = cfg_.flitBits[c];
                if (bits > laneBudget) return false;
                Fifo &pq = out.pipe[c][sub];
                if (static_cast<int>(pq.size() + out.tx[c][sub].size()) >= cfg_.remoteCredit[c]) return false;

                Entry e = std::move(rq.front());
                rq.pop_front();
                e.ready = cycle_ + lat;
                pq.push_back(std::move(e));
                stats_[out.index][c].pipePeak = std::max(stats_[out.index][c].pipePeak, static_cast<int>(pq.size()));
                stats_[srcIdx][c].pldBitsUsed += static_cast<std::uint64_t>(bits);
                in.returning[c][sub]++;
                pendingCredits_++;
                laneBudget -= bits;
                packed[c]++;
                lanePackedAny = true;
                return true;
            };

            for (int lane = 0; lane < cfg_.laneCnt; lane++) {
                int laneBudget = cfg_.txPldBits;
                bool lanePackedAny = false;
                bool lanePackedDat = false;

                // Priority 2: REQ + SNP interleaved RR (at most 1 per lane).
                if (!reqSnpStreams_.empty()) {
                    const std::size_t n = reqSnpStreams_.size();
                    for (std::size_t k = 0; k < n; k++) {
                        const std::size_t si = (in.rrReqSnp + k) % n;
                        if (tryPackWhole(reqSnpStreams_[si], laneBudget, lanePackedAny, lanePackedDat)) {
                            in.rrReqSnp = (si + 1) % n;
                            break;
                        }
                    }
                }

                // Priority 3: RSP subchannel RR (at most 1 per lane).
                if (!rspStreams_.empty()) {
                    const std::size_t n = rspStreams_.size();
                    for (std::size_t k = 0; k < n; k++) {
                        const std::size_t si = (in.rrRsp + k) % n;
                        if (tryPackWhole(rspStreams_[si], laneBudget, lanePackedAny, lanePackedDat)) {
                            in.rrRsp = (si + 1) % n;
                            break;
                        }
                    }
                }

                // Priority 4: DAT 152-bit segmented packing (continuous fill without break).
                if (!datStreams_.empty() && (cfg_.txPldDatMixEnable || !lanePackedAny)) {
                    const std::size_t n = datStreams_.size();
                    while (laneBudget > 0) {
                        bool progressed = false;
                        for (std::size_t k = 0; k < n; k++) {
                            const std::size_t si = (in.rrDat + k) % n;
                            const int sub = datStreams_[si].sub;
                            if (in.datBitsRem[sub] == 0) {
                                if (in.rx[datIdx][sub].empty()) continue;
                                if (cfg_.maxFlitsPerCycle[datIdx] > 0 &&
                                    packed[datIdx] >= cfg_.maxFlitsPerCycle[datIdx])
                                    continue;
                                Fifo &pq = out.pipe[datIdx][sub];
                                if (static_cast<int>(pq.size() + out.tx[datIdx][sub].size()) + in.datReserved[sub] >=
                                    cfg_.remoteCredit[datIdx])
                                    continue;
                                if (laneBudget < std::min(kDatSegBits, datBits)) continue;
                                in.datBitsRem[sub] = datBits;
                                in.datReserved[sub] = 1;
                                packed[datIdx]++;
                            }
                            if (in.datBitsRem[sub] > 0 &&
                                laneBudget >= std::min(kDatSegBits, in.datBitsRem[sub])) {
                                while (in.datBitsRem[sub] > 0 &&
                                       laneBudget >= std::min(kDatSegBits, in.datBitsRem[sub])) {
                                    const int take = std::min(kDatSegBits, in.datBitsRem[sub]);
                                    laneBudget -= take;
                                    in.datBitsRem[sub] -= take;
                                    stats_[srcIdx][datIdx].pldBitsUsed += static_cast<std::uint64_t>(take);
                                    lanePackedAny = true;
                                    lanePackedDat = true;
                                }
                                if (in.datBitsRem[sub] == 0) {
                                    Fifo &rq = in.rx[datIdx][sub];
                                    Fifo &pq = out.pipe[datIdx][sub];
                                    Entry e = std::move(rq.front());
                                    rq.pop_front();
                                    in.datReserved[sub] = 0;
                                    e.ready = cycle_ + lat;
                                    pq.push_back(std::move(e));
                                    stats_[out.index][datIdx].pipePeak =
                                        std::max(stats_[out.index][datIdx].pipePeak, static_cast<int>(pq.size()));
                                    in.returning[datIdx][sub]++;
                                    pendingCredits_++;
                                }
                                in.rrDat = (si + 1) % n;
                                progressed = true;
                                break;
                            }
                        }
                        if (!progressed) break;
                    }
                }
            }
            continue;
        }
        int budget = streamMode ? (in.pldCarry + cycBudget) : cycBudget;
        std::array<int, kChannelCount> packed{};
        bool packedAny = false;
        bool packedDat = false;

        auto tryPack = [&](const Stream &st) -> bool {
            const int c = st.ch;
            const int sub = st.sub;
            Fifo &rq = in.rx[c][sub];
            if (rq.empty()) return false;
            if (cfg_.maxFlitsPerCycle[c] > 0 && packed[c] >= cfg_.maxFlitsPerCycle[c]) return false;
            const bool isDat = c == datIdx;
            if (!cfg_.txPldDatMixEnable && ((isDat && packedAny) || (!isDat && packedDat))) return false;
            const int bits = cfg_.flitBits[c];
            if (bits > budget) return false;
            Fifo &pq = out.pipe[c][sub];
            if (static_cast<int>(pq.size() + out.tx[c][sub].size()) >= cfg_.remoteCredit[c]) return false;

            Entry e = std::move(rq.front());
            rq.pop_front();
            e.ready = cycle_ + lat;
            pq.push_back(std::move(e));
            stats_[out.index][c].pipePeak = std::max(stats_[out.index][c].pipePeak, static_cast<int>(pq.size()));
            stats_[srcIdx][c].pldBitsUsed += static_cast<std::uint64_t>(bits);
            in.returning[c][sub]++;
            pendingCredits_++;
            budget -= bits;
            packed[c]++;
            packedAny = true;
            if (isDat) packedDat = true;
            return true;
        };

        auto packFill = [&](const std::vector<Stream> &list, std::size_t &rr) {
            const std::size_t n = list.size();
            if (n == 0) return;
            bool progress = true;
            while (progress && budget > 0) {
                progress = false;
                for (std::size_t k = 0; k < n; k++) {
                    const std::size_t si = (rr + k) % n;
                    if (tryPack(list[si])) {
                        rr = (si + 1) % n;
                        progress = true;
                        break;
                    }
                }
            }
        };

        auto packOnePass = [&](const std::vector<Stream> &list, std::size_t &rr) {
            const std::size_t n = list.size();
            if (n == 0 || budget <= 0) return;
            std::size_t nextRr = rr;
            for (std::size_t k = 0; k < n && budget > 0; k++) {
                const std::size_t si = (rr + k) % n;
                if (tryPack(list[si])) {
                    nextRr = (si + 1) % n;
                }
            }
            rr = nextRr;
        };

        if (mode == 1 && twoDatFits && cfg_.txPldDatMixEnable) {
            int readyDat = 0;
            for (const Stream &st : datStreams_) {
                const int inflight = static_cast<int>(out.pipe[st.ch][st.sub].size() + out.tx[st.ch][st.sub].size());
                const int avail = std::max(0, cfg_.remoteCredit[st.ch] - inflight);
                readyDat += std::min(static_cast<int>(in.rx[st.ch][st.sub].size()), avail);
            }
            bool ctrlAged = false;
            for (const Stream &st : ctrlStreams_) {
                const Fifo &rq = in.rx[st.ch][st.sub];
                if (rq.empty()) continue;
                const int inflight = static_cast<int>(out.pipe[st.ch][st.sub].size() + out.tx[st.ch][st.sub].size());
                if (inflight >= cfg_.remoteCredit[st.ch]) continue;
                if (cycle_ > rq.front().recv) {
                    ctrlAged = true;
                    break;
                }
            }
            if (readyDat >= 2 && !ctrlAged) {
                packFill(datStreams_, in.rrDat);
                packFill(ctrlStreams_, in.rrCtrl);
            } else {
                packOnePass(ctrlStreams_, in.rrCtrl);
                packFill(datStreams_, in.rrDat);
                packFill(ctrlStreams_, in.rrCtrl);
            }
            in.pldCarry = 0;
        } else if (streamMode) {
            packFill(streams_, in.rrStream);
            bool blockedByBudget = false;
            if (budget > 0 && cfg_.txPldDatMixEnable) {
                for (const Stream &st : streams_) {
                    const int c = st.ch;
                    const int sub = st.sub;
                    if (in.rx[c][sub].empty()) continue;
                    if (static_cast<int>(out.pipe[c][sub].size() + out.tx[c][sub].size()) >= cfg_.remoteCredit[c])
                        continue;
                    if (cfg_.flitBits[c] > budget) {
                        blockedByBudget = true;
                        break;
                    }
                }
            }
            in.pldCarry = blockedByBudget ? std::min(budget, cycBudget - 1) : 0;
        } else {
            packFill(streams_, in.rrStream);
            in.pldCarry = 0;
        }
    }
}

void SllcLink::resetStats() {
    stats_ = {};
    txBlocked_ = 0;
    statsStartCycle_ = kernel_ ? kernel_->cycles(domain_) : 0;
}

void SllcLink::collectStats(fabric::Stats &s) const {
    s.add("sllcInstances", 1);
    const fabric::Cycle elapsed = kernel_ ? (kernel_->cycles(domain_) - statsStartCycle_) : 0;
    std::uint64_t totalBytes = 0;
    std::uint64_t totalPldBits = 0;
    for (int ch = 0; ch < kChannelCount; ch++) {
        const std::string n = fabric::channelName(static_cast<Channel>(ch));
        std::uint64_t in = 0, out = 0, sum = 0;
        fabric::Cycle mx = 0;
        int rxPk = 0, pipePk = 0, txPk = 0;
        for (int p = 0; p < 2; p++) {
            const ChanStats &st = stats_[p][ch];
            in += st.flitsIn;
            out += st.flitsOut;
            sum += st.transitSum;
            mx = std::max(mx, st.transitMax);
            totalBytes += st.datBytes;
            totalPldBits += st.pldBitsUsed;
            rxPk = std::max(rxPk, st.rxPeak);
            pipePk = std::max(pipePk, st.pipePeak);
            txPk = std::max(txPk, st.txPeak);
        }
        s.add("sllcFlitsIn_" + n, static_cast<double>(in));
        s.add("sllcFlitsOut_" + n, static_cast<double>(out));
        s.add("sllcTransitCyclesSum_" + n, static_cast<double>(sum));
        const double total = s.get("sllcFlitsOut_" + n);
        s.set("averageSllcTransitCycles_" + n, total > 0 ? s.get("sllcTransitCyclesSum_" + n) / total : 0.0);
        maxInto(s, "maxSllcTransitCycles_" + n, static_cast<double>(mx));
        maxInto(s, "sllcRxPeak", rxPk);
        maxInto(s, "sllcPipePeak", pipePk);
        maxInto(s, "sllcTxPeak", txPk);
    }
    s.add("sllcDatBytes", static_cast<double>(totalBytes));
    s.add("sllcPldBitsUsed", static_cast<double>(totalPldBits));
    const double capBits = 2.0 * static_cast<double>(elapsed) * static_cast<double>(cfg_.pldBitsPerCycle());
    s.add("sllcPldBitsCapacity", capBits);
    const double totCap = s.get("sllcPldBitsCapacity");
    s.set("sllcPldUtil", totCap > 0.0 ? s.get("sllcPldBitsUsed") / totCap : 0.0);
    s.add("sllcTxBlockedCycles", static_cast<double>(txBlocked_));
}

std::string SllcLink::detailHeader() const {
    return "link,port,channel,cycles,flitsIn,flitsOut,datBytes,pldBitsUsed,pldUtil,avgTransitCycles,maxTransitCycles,"
           "rxPeak,pipePeak,txPeak";
}

void SllcLink::writeDetail(std::ostream &out) const {
    const fabric::Cycle elapsed = kernel_ ? (kernel_->cycles(domain_) - statsStartCycle_) : 0;
    const double capBits = static_cast<double>(elapsed) * static_cast<double>(cfg_.pldBitsPerCycle());
    for (int p = 0; p < 2; p++) {
        for (int ch = 0; ch < kChannelCount; ch++) {
            const ChanStats &st = stats_[p][ch];
            const double avgLat = st.flitsOut > 0 ? static_cast<double>(st.transitSum) / st.flitsOut : 0.0;
            const double util = capBits > 0.0 ? static_cast<double>(st.pldBitsUsed) / capBits : 0.0;
            out << name_ << ',' << p << ',' << fabric::channelName(static_cast<Channel>(ch)) << ',' << elapsed << ','
                << st.flitsIn << ',' << st.flitsOut << ',' << st.datBytes << ',' << st.pldBitsUsed << ',' << util << ','
                << avgLat << ',' << st.transitMax << ',' << st.rxPeak << ',' << st.pipePeak << ',' << st.txPeak << '\n';
        }
    }
}

} // namespace sllc
