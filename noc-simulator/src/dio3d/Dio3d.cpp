#include "dio3d/Dio3d.h"
#include "fabric/CalibTrace.h"
#include "Utils.h"
#include "endpoints/Protocol.h"
#include <algorithm>
#include <limits>

namespace dio3d {

using fabric::LinkFlit;
using fabric::Tick;

class Dio3d::Port : public fabric::LinkPort {
  public:
    Port(Dio3d &d, int i) : d_(d), index(i) {}

    int credits(Channel ch, int sub) const override {
        const int c = fabric::idx(ch);
        if (sub < 0 || sub >= d_.cfg_.subChannels[c]) return 0;
        const int window = d_.cfg_.creditWindow(d_.side(index), ch) - used[c][sub];
        const int pool = d_.cfg_.resourcePoolSize - d_.poolUsed_[c];
        return std::max(0, std::min(window, pool));
    }

    void send(LinkFlit f, Tick now) override {
        ASSERT(f.txn, "3DIO " << d_.name_ << ": send without transaction");
        const Channel ch = f.txn->channel;
        const int c = fabric::idx(ch), sub = f.txn->subChannel;
        ASSERT(credits(ch, sub) > 0, "3DIO " << d_.name_ << " port " << index << ": " << fabric::channelName(ch)
                                             << " sub " << sub << " sent without credit");
        used[c][sub]++;
        d_.poolUsed_[c]++;
        d_.perf_.onPool(ch, d_.poolUsed_[c]);
        d_.held_++;
        inbox.push_back({now, std::move(f)});
    }

    void bind(fabric::LinkPeer *p) override { peer = p; }

    Dio3d &d_;
    const int index;
    fabric::LinkPeer *peer = nullptr;
    std::array<std::array<Fifo, kMaxSub>, kChannelCount> rx, pipe, tx;
    std::array<std::array<int, kMaxSub>, kChannelCount> used{}, returning{};
    std::deque<std::pair<Tick, LinkFlit>> inbox;
    // Output port chosen by the first flit of a multi-flit transaction.
    std::unordered_map<const fabric::Transaction *, int> sticky;
    // rx2pipe round robin over the inputs of this (output) port.
    std::array<std::array<int, kMaxSub>, kChannelCount> rrIn{};
    // MAXCREDIT tie break.
    std::array<int, kChannelCount> rrSel{};
};

Dio3d::Dio3d(std::string name, const Dio3dConfig &cfg, int srcPorts, int tgtPorts)
    : name_(std::move(name)), cfg_(cfg), srcPorts_(srcPorts), perf_(srcPorts + tgtPorts) {
    cfg_.validate(name_);
    if (srcPorts < 1 || tgtPorts < srcPorts)
        throw std::runtime_error("3DIO " + name_ + ": needs >= 1 src port and at least as many tgt ports (" +
                                 std::to_string(srcPorts) + " src, " + std::to_string(tgtPorts) + " tgt)");
    const int n = srcPorts + tgtPorts;
    for (int i = 0; i < n; i++) {
        ports_.push_back(std::make_unique<Port>(*this, i));
        sides_.push_back(side(i));
    }
    // Fixed (non-xbar) map: src s <-> tgt t with t % srcPorts == s.
    targets_.assign(n, {});
    inputs_.assign(n, {});
    for (int t = 0; t < tgtPorts; t++) {
        const int s = t % srcPorts, tp = srcPorts + t;
        targets_[s].push_back(tp);
        targets_[tp].push_back(s);
    }
    for (int i = 0; i < n; i++)
        for (int o : targets_[i]) inputs_[o].push_back(i);
    levels_.assign(n, {});
}

Dio3d::~Dio3d() = default;

fabric::LinkPort &Dio3d::port(int i) {
    ASSERT(i >= 0 && i < portCount(), "3DIO " << name_ << ": no port " << i);
    return *ports_[i];
}

void Dio3d::elaborate(fabric::SimKernel &k) {
    for (auto &p : ports_) ASSERT(p->peer, "3DIO " << name_ << " port " << p->index << " is not bound");
    kernel_ = &k;
    domain_ = k.addDomain("3dio_clk", cfg_.ghz);
    k.addClocked(domain_, this);
}

int Dio3d::occupancy(int port, Channel ch, int sub, Buf b) const {
    const Port &p = *ports_[port];
    const auto &q = b == RxBuf ? p.rx : (b == PipeBuf ? p.pipe : p.tx);
    return static_cast<int>(q[fabric::idx(ch)][sub].size());
}

void Dio3d::evaluate(fabric::Cycle cycle) {
    cycle_ = cycle;
    if (held_ || pendingCredits_) {
        recvChiFlit();
        sendChiFlit();
        sendChiCredit();
        if (cfg_.cbusyEn) getCbusyStatus();
        rx2pipe();
        pipe2tx();
    }
    periodicPerfPrint();
}

void Dio3d::recvChiFlit() {
    const Tick now = kernel_->now();
    const fabric::Cycle cyc = cycle_;
    for (auto &pp : ports_) {
        Port &p = *pp;
        while (!p.inbox.empty() && p.inbox.front().first < now) {
            LinkFlit f = std::move(p.inbox.front().second);
            p.inbox.pop_front();
            const Channel ch = f.txn->channel;
            const int c = fabric::idx(ch), sub = f.txn->subChannel;
            Fifo &q = p.rx[c][sub];
            ASSERT(static_cast<int>(q.size()) < cfg_.rxBuf[side(p.index)][c],
                   "3DIO " << name_ << " port " << p.index << " " << fabric::channelName(ch) << " sub " << sub
                           << ": rx buffer full, check the credit");
            const int out = portSelect(p.index, f);
            ASSERT(out != p.index && out >= 0 && out < portCount(), "3DIO " << name_ << ": bad target port " << out);
            if (dfwParams_.enabled && side(p.index) == Top && ch == Channel::REQ &&
                f.txn->opcode == endpoints::ReadNoSnp) {
                std::uint32_t bytes = f.txn->sizeBytes;
                if (auto *info = static_cast<const endpoints::ReqInfo *>(f.txn->payload.get())) bytes = info->size;
                const std::uint32_t beats = std::max<std::uint32_t>(1, (bytes + 63) / 64);
                dfwMon_.on_read_req(dfwParams_, beats);
                dfwOwedMax_ = std::max(dfwOwedMax_, dfwMon_.owed_beats());
            }
            q.push_back({std::move(f), cyc + cfg_.rxTransLatency[c], cyc, out});
            if (auto *ct = fabric::CalibTrace::active(); ct && q.back().f.seq == 0 && q.back().f.txn) {
                const auto &tx = *q.back().f.txn;
                const auto &cocPort = (ch == Channel::REQ || ch == Channel::SNP) ? tx.src : tx.dst;
                const std::uint64_t globTx =
                    (static_cast<std::uint64_t>(cocPort.die) << 48) |
                    (static_cast<std::uint64_t>(cocPort.port & 0xFFFFu) << 32) |
                    static_cast<std::uint32_t>(tx.tag);
                ct->record(now, "DIO3D_RX", tx.src.die, static_cast<std::uint32_t>(p.index),
                           globTx, static_cast<std::uint64_t>(tx.id), ch, tx.opcode, tx.addr,
                           tx.sizeBytes, static_cast<std::int64_t>(side(p.index)));
            }
            perf_.onRecv(p.index, ch);
            perf_.peak(p.index, ch, RxBuf, static_cast<int>(q.size()));
        }
    }
}

void Dio3d::sendChiFlit() {
    const Tick now = kernel_->now();
    for (auto &pp : ports_) {
        Port &p = *pp;
        for (int c = 0; c < kChannelCount; c++) {
            const Channel ch = static_cast<Channel>(c);
            for (int sub = 0; sub < cfg_.subChannels[c]; sub++) {
                Fifo &q = p.tx[c][sub];
                if (q.empty()) continue;
                if (p.peer->credits(ch, sub) <= 0) {
                    perf_.onTxBlocked();
                    continue;
                }
                Entry e = std::move(q.front());
                q.pop_front();
                poolUsed_[c]--;
                held_--;
                if (dfwParams_.enabled && side(p.index) == Top && ch == Channel::DAT &&
                    e.f.txn->opcode == endpoints::CompData) {
                    const std::uint32_t beats = std::max<std::uint32_t>(1, (e.f.bytes + 63) / 64);
                    std::uint32_t maxLv = 0;
                    for (std::uint32_t b = 0; b < beats; ++b) {
                        const std::uint32_t lv = dfwMon_.level(dfwParams_);
                        if (lv > maxLv) maxLv = lv;
                        dfwLvHist_[std::min<std::uint32_t>(lv, 3)]++;
                        dfwMon_.on_read_dat();
                    }
                    e.f.dfwLevel = static_cast<std::uint8_t>(std::max<std::uint32_t>(e.f.dfwLevel, maxLv));
                }
                perf_.onSend(p.index, ch, e.f.bytes, cycle_ - e.recv);
                if (auto *ct = fabric::CalibTrace::active(); ct && e.f.seq == 0 && e.f.txn) {
                    const auto &tx = *e.f.txn;
                    const auto &cocPort = (ch == Channel::REQ || ch == Channel::SNP) ? tx.src : tx.dst;
                    const std::uint64_t globTx =
                        (static_cast<std::uint64_t>(cocPort.die) << 48) |
                        (static_cast<std::uint64_t>(cocPort.port & 0xFFFFu) << 32) |
                        static_cast<std::uint32_t>(tx.tag);
                    ct->record(now, "DIO3D_TX", tx.dst.die, static_cast<std::uint32_t>(p.index),
                               globTx, static_cast<std::uint64_t>(tx.id), ch, tx.opcode, tx.addr,
                               tx.sizeBytes, static_cast<std::int64_t>(cycle_ - e.recv));
                }
                p.peer->accept(std::move(e.f), now);
            }
        }
    }
}

void Dio3d::sendChiCredit() {
    for (auto &pp : ports_)
        for (int c = 0; c < kChannelCount; c++)
            for (int sub = 0; sub < kMaxSub; sub++) {
                pp->used[c][sub] -= pp->returning[c][sub];
                pendingCredits_ -= pp->returning[c][sub];
                pp->returning[c][sub] = 0;
            }
}

void Dio3d::getCbusyStatus() {
    auto maxSub = [&](const Port &p, Channel ch, bool withPipe) {
        const int c = fabric::idx(ch);
        int m = 0;
        for (int sub = 0; sub < cfg_.subChannels[c]; sub++) {
            int o = static_cast<int>(withPipe ? p.pipe[c][sub].size() + p.tx[c][sub].size() : p.rx[c][sub].size());
            m = std::max(m, o);
        }
        return m;
    };
    for (auto &pp : ports_) {
        Levels &l = levels_[pp->index];
        l.rxRsp = Dio3dConfig::level(cfg_.cbusyRxThd, maxSub(*pp, Channel::RSP, false));
        l.rxDat = Dio3dConfig::level(cfg_.cbusyRxThd, maxSub(*pp, Channel::DAT, false));
        l.txReq = Dio3dConfig::level(cfg_.cbusyTxThd, maxSub(*pp, Channel::REQ, true));
        l.txDat = Dio3dConfig::level(cfg_.cbusyTxThd, maxSub(*pp, Channel::DAT, true));
    }
}

// Level stamped on an RSP / DAT flit that leaves the rx buffer of port `in`.
// RX: occupancy of the rx buffers it leaves; TX: pipe + tx towards the NoC
// of the same port, i.e. the reverse direction the requests travel.
int Dio3d::cbusyFor(int in, Channel ch) const {
    const Levels &l = levels_[in];
    if (ch == Channel::RSP) return std::max({l.rxRsp, l.txReq, l.txDat});
    if (ch == Channel::DAT) return std::max(cfg_.cbusyDatRxBufToDat ? l.rxDat : 0, l.txReq);
    return 0;
}

void Dio3d::rx2pipe() {
    std::vector<std::array<std::array<bool, kMaxSub>, kChannelCount>> moved(ports_.size());
    for (auto &po : ports_) {
        Port &o = *po;
        const std::vector<int> &ins = inputs_[o.index];
        const int n = static_cast<int>(ins.size());
        // TOP-side outputs collect from the BOTTOM rx buffers.
        const bool rr = side(o.index) == Bottom || cfg_.botRxBufRR;
        for (int c = 0; c < kChannelCount; c++) {
            const Channel ch = static_cast<Channel>(c);
            for (int sub = 0; sub < cfg_.subChannels[c]; sub++) {
                Fifo &pq = o.pipe[c][sub];
                if (static_cast<int>(pq.size()) >= cfg_.pipeSize[c]) continue;
                const int start = rr ? o.rrIn[c][sub] % n : 0;
                for (int k = 0; k < n; k++) {
                    const int i = ins[(start + k) % n];
                    Fifo &q = ports_[i]->rx[c][sub];
                    if (moved[i][c][sub] || q.empty() || q.front().ready > cycle_ || q.front().out != o.index)
                        continue;
                    Entry e = std::move(q.front());
                    q.pop_front();
                    moved[i][c][sub] = true;
                    if (cfg_.cbusyEn) {
                        const int lvl = cbusyFor(i, ch);
                        if (lvl > 0) {
                            perf_.onCbusy(lvl);
                            e.f.cbusy = static_cast<std::uint8_t>(std::max<int>(e.f.cbusy, lvl));
                        }
                    }
                    e.ready = cycle_ + cfg_.transLatency[c];
                    pq.push_back(std::move(e));
                    perf_.peak(o.index, ch, PipeBuf, static_cast<int>(pq.size()));
                    ports_[i]->returning[c][sub]++;
                    pendingCredits_++;
                    if (rr) o.rrIn[c][sub] = (start + k + 1) % n;
                    break;
                }
            }
        }
    }
}

void Dio3d::pipe2tx() {
    for (auto &po : ports_) {
        Port &o = *po;
        for (int c = 0; c < kChannelCount; c++)
            for (int sub = 0; sub < cfg_.subChannels[c]; sub++) {
                Fifo &pq = o.pipe[c][sub];
                Fifo &tq = o.tx[c][sub];
                if (pq.empty() || pq.front().ready > cycle_ ||
                    static_cast<int>(tq.size()) >= cfg_.txBuf[side(o.index)][c])
                    continue;
                tq.push_back(std::move(pq.front()));
                pq.pop_front();
                perf_.peak(o.index, static_cast<Channel>(c), TxBuf, static_cast<int>(tq.size()));
            }
    }
}

void Dio3d::periodicPerfPrint() {
    if (!cfg_.perfLogEnable || (cycle_ + 1) % cfg_.perfInterval != 0) return;
    for (int p = 0; p < portCount(); p++)
        for (int c = 0; c < kChannelCount; c++) {
            Dio3dPerfCnt::Occupancy occ{{0, 0, 0}};
            for (int sub = 0; sub < cfg_.subChannels[c]; sub++)
                for (int b = 0; b < 3; b++) occ[b] += occupancy(p, static_cast<Channel>(c), sub, static_cast<Buf>(b));
            perf_.sample(cycle_ + 1, p, static_cast<Channel>(c), occ);
        }
    perf_.closeInterval();
}

// Reference portSelect: a port with one target returns it; otherwise the
// strategy picks among the targets whose NoC peer can reach the destination.
// INTERLEAVE stands in for DAW getV2003dIoId(addr) with a fixed hash of the
// destination port. Later flits of a transaction follow the first one.
int Dio3d::portSelect(int in, const LinkFlit &f) {
    const std::vector<int> &t = targets_[in];
    if (t.size() == 1) return t[0];
    Port &p = *ports_[in];
    if (f.seq > 0) {
        auto it = p.sticky.find(f.txn.get());
        ASSERT(it != p.sticky.end(), "3DIO " << name_ << ": flit " << f.seq << " of an unknown transaction");
        const int o = it->second;
        if (f.seq + 1 >= f.total) p.sticky.erase(it);
        return o;
    }
    const Channel ch = f.txn->channel;
    const fabric::GlobalPortId &dst = f.txn->dst;
    std::vector<int> cand;
    for (int o : t)
        if (ports_[o]->peer->costTo(dst, ch) >= 0) cand.push_back(o);
    ASSERT(!cand.empty(), "3DIO " << name_ << ": no port reaches " << dst.str());
    const int n = static_cast<int>(cand.size());
    int pick = cand[0];
    if (cfg_.tgtPortSelect == PortSelect::Interleave) {
        bool selected = false;
        if (side(in) == Top && bottomPortSelect_) {
            const int idx = bottomPortSelect_(*f.txn, static_cast<int>(t.size()));
            if (idx >= 0 && idx < static_cast<int>(t.size())) {
                const int o = t[static_cast<std::size_t>(idx)];
                if (ports_[o]->peer->costTo(dst, ch) >= 0) {
                    pick = o;
                    selected = true;
                }
            }
        }
        if (!selected) {
            // Prefer the bottom-die port with the fewest ring-bridge hops (cost tier
            // = floor(cost / 500): 0-hop VRing < 1-hop HRing < 2-hop VRing), falling
            // back to deterministic interleaving across equal-tier candidates.
            int bestTier = std::numeric_limits<int>::max();
            std::vector<int> bestCand;
            for (int o : cand) {
                const double cst = ports_[o]->peer->costTo(dst, ch);
                const int tier = static_cast<int>(cst / 500.0);
                if (tier < bestTier) {
                    bestTier = tier;
                    bestCand.clear();
                    bestCand.push_back(o);
                } else if (tier == bestTier) {
                    bestCand.push_back(o);
                }
            }
            const std::vector<int> &pool = bestCand.empty() ? cand : bestCand;
            pick = pool[(dst.port + 7u * static_cast<std::uint32_t>(dst.die)) %
                        static_cast<std::uint32_t>(pool.size())];
        }
    } else {
        int &rr = p.rrSel[fabric::idx(ch)];
        int best = -1, bestK = 0;
        for (int k = 0; k < n; k++) {
            const int o = cand[(rr + k) % n];
            const int cr = ports_[o]->peer->credits(ch, f.txn->subChannel);
            if (cr > best) {
                best = cr;
                bestK = k;
            }
        }
        pick = cand[(rr + bestK) % n];
        rr = (rr + bestK + 1) % n;
    }
    if (f.total > 1) p.sticky[f.txn.get()] = pick;
    return pick;
}

void Dio3d::collectStats(fabric::Stats &s) const {
    perf_.collect(s, sides_);
    if (dfwParams_.enabled) {
        s.add("dfwOwedBeatsEnd", static_cast<double>(dfwMon_.owed_beats()));
        const double prevMax = s.has("dfwOwedBeatsMax") ? s.get("dfwOwedBeatsMax") : 0.0;
        s.set("dfwOwedBeatsMax", std::max(prevMax, static_cast<double>(dfwOwedMax_)));
        for (std::size_t lv = 0; lv < 4; ++lv)
            s.add("dfwLvHist" + std::to_string(lv), static_cast<double>(dfwLvHist_[lv]));
    }
}

void Dio3d::writeDetail(std::ostream &out) const {
    std::vector<std::array<Dio3dPerfCnt::Occupancy, kChannelCount>> now(ports_.size());
    for (int p = 0; p < portCount(); p++)
        for (int c = 0; c < kChannelCount; c++) {
            now[p][c] = {{0, 0, 0}};
            for (int sub = 0; sub < cfg_.subChannels[c]; sub++)
                for (int b = 0; b < 3; b++)
                    now[p][c][b] += occupancy(p, static_cast<Channel>(c), sub, static_cast<Buf>(b));
        }
    perf_.write(out, name_, sides_, kernel_ ? kernel_->cycles(domain_) : 0, now);
}

} // namespace dio3d
