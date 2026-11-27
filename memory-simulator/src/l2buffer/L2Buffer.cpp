// TLM L2Buffer: one tick per L2 cycle while busy. Order inside a cycle
// follows TL2Bufless::work_phase (doc 4.3, answers 二.5): receive (SNP, DAT),
// send (DAT, write responses), then the internal queues, bank dispatch /
// schdSram and the pipes.
#include "memsim/l2buffer/L2Buffer.h"
#include "Utils.h"
#include <algorithm>

namespace memsim {

using fabric::Cycle;
using fabric::Tick;
using l2b::BankId;
using l2b::Txn;

L2Buffer::L2Buffer(const L2BufferConfig &cfg, fabric::SimKernel &k, L2BufferCounters &ctr)
    : cfg_(cfg), k_(k), ctr_(ctr), period_(fabric::periodFromGHz(cfg.ghz)),
      map_(cfg.bankGroups, cfg.banksPerGroup, cfg.bankLog, cfg.bankHash, cfg.l2BufNum, cfg.intlvLog),
      sched_(cfg.bankGroups, cfg.banksPerGroup, cfg.bankBusyCycles, cfg.bankConflict, cfg.bankStrategy),
      txns_(cfg.mixQueue), merge_(cfg.mergeBuffer),
      pipes_(static_cast<std::size_t>(cfg.bankGroups), l2b::ReadPipe(cfg.pipeDepth * cfg.rdLinkCnt, cfg.corrBuf)) {}

// ------------------------------------------------------------- HHA side

void L2Buffer::split(std::uint64_t addr, std::uint32_t bytes, bool read, Tick now, Done done) {
    bytes = std::max<std::uint32_t>(bytes, 1);
    auto join = std::make_shared<l2b::Join>();
    join->called = now;
    join->read = read;
    join->done = std::move(done);
    const std::uint64_t line = cfg_.maxReqBytes;
    const Cycle from = cycleOf(std::max(now, k_.now()));
    for (std::uint64_t a = addr, end = addr + bytes; a < end;) {
        const std::uint64_t next = std::min(end, (a / line + 1) * line);
        Chunk ch;
        ch.addr = a;
        ch.bytes = static_cast<std::uint32_t>(next - a);
        ch.join = join;
        ch.from = from;
        ch.flits = static_cast<int>((ch.bytes + cfg_.busBytes() - 1) / cfg_.busBytes());
        join->left++;
        (read ? hhaSnp_ : hhaDat_).push_back(ch);
        a = next;
    }
    if (read) {
        ctr_.rdBytes += bytes;
    } else {
        ctr_.wrBytes += bytes;
    }
    wake(from);
}

void L2Buffer::read(std::uint64_t addr, std::uint32_t bytes, Tick now, Done done) {
    split(addr, bytes, true, now, std::move(done));
}

void L2Buffer::write(std::uint64_t addr, std::uint32_t bytes, Tick now, Done done) {
    split(addr, bytes, false, now, std::move(done));
}

bool L2Buffer::work() const {
    return !hhaSnp_.empty() || !hhaDat_.empty() || !rxSnp_.empty() || !snpFifo_.empty() || !rxDat_.empty() ||
           !txns_.empty() || !txDat_.empty() || !txRsp_.empty() || !wrDone_.empty();
}

bool L2Buffer::busy() const { return work(); }

void L2Buffer::wake(Cycle c) {
    c = std::max(c, last_ + 1);
    if (wakeAt_ >= 0 && wakeAt_ <= c) return;
    wakeAt_ = c;
    k_.scheduleAt(c * period_, [this, c] {
        if (wakeAt_ != c) return; // superseded by an earlier wake-up
        wakeAt_ = -1;
        tick(c);
    });
}

void L2Buffer::tick(Cycle c) {
    last_ = c;
    rxSnoops(c);
    rxData(c);
    txData(c);
    txResponse(c);
    bankWritesDone(c);
    writesToMerge(c);
    snoopsToTxns(c);
    schedule(c);
    pipesToTx(c);
    ctr_.txnPeak = std::max<std::int64_t>(ctr_.txnPeak, txns_.peak());
    ctr_.mergePeak = std::max<std::int64_t>(ctr_.mergePeak, merge_.peak());
    for (const auto &p : pipes_) ctr_.pipePeak = std::max<std::int64_t>(ctr_.pipePeak, p.occupancy());
    if (work()) wake(c + 1);
}

// ------------------------------------------------------------- tx

void L2Buffer::txData(Cycle c) {
    // Up to txDatFlitsPerCycle() bus_width flits per cycle towards the HHA
    // (1 by default; rd_link_cnt * sub_port_cnt_list[DAT] when dat_sub_port_en=1).
    int budget = cfg_.txDatFlitsPerCycle();
    while (budget > 0 && !txDat_.empty() && txDat_.front().from <= c) {
        TxData &d = txDat_.front();
        ctr_.txDatFlits++;
        txDatFlits_--;
        budget--;
        if (--d.flits > 0) continue;
        const std::uint64_t id = d.txn;
        txDat_.pop_front();
        Txn &t = txns_.at(id);
        if (--t.unitsLeft == 0) complete(id, (c + 1) * period_);
    }
}

void L2Buffer::txResponse(Cycle c) {
    if (txRsp_.empty() || txRsp_.front().first > c) return;
    const std::uint64_t id = txRsp_.front().second;
    txRsp_.pop_front();
    ctr_.txWrRsp++;
    merge_.remove(id);
    complete(id, (c + 1) * period_);
}

void L2Buffer::complete(std::uint64_t id, Tick at) {
    Txn &t = txns_.at(id);
    for (const l2b::JoinPtr &j : t.joins) {
        j->last = std::max(j->last, at);
        if (--j->left > 0) continue;
        (j->read ? ctr_.readLatencyNs : ctr_.writeLatencyNs).add(fabric::ticksToNs(j->last - j->called));
        if (j->done) j->done(j->last);
    }
    txns_.erase(id);
}

// ------------------------------------------------------------- rx

void L2Buffer::rxSnoops(Cycle c) {
    // rx stage -> SNP FIFO; a full FIFO keeps the seat (no credit back).
    while (!rxSnp_.empty() && rxSnp_.front().first <= c) {
        if (static_cast<int>(snpFifo_.size()) >= cfg_.snpFifo) {
            ctr_.snpFifoFull++;
            break;
        }
        snpFifo_.push_back(rxSnp_.front().second);
        rxSnp_.pop_front();
    }
    // The HHA sends up to rd_link_cnt SNPs per cycle when it holds credits.
    for (int link = 0; link < cfg_.rdLinkCnt; link++) {
        if (hhaSnp_.empty() || hhaSnp_.front().from > c) break;
        if (static_cast<int>(rxSnp_.size()) >= cfg_.snpDatCredits()) {
            ctr_.snpNoCreditCycles++;
            break;
        }
        ctr_.rxSnp++;
        rxSnp_.push_back({c + 1 + cfg_.rxAsyncLat, hhaSnp_.front()});
        hhaSnp_.pop_front();
    }
}

void L2Buffer::rxData(Cycle c) {
    // rx stage -> rx DAT buffer.
    while (!datArrivals_.empty() && datArrivals_.front().first <= c) {
        if (rxDatFlits_ >= cfg_.rxDatBuf) {
            ctr_.rxDatBufFull++;
            break;
        }
        rxDatFlits_++;
        datSeats_--;
        ctr_.rxDatPeak = std::max<std::int64_t>(ctr_.rxDatPeak, rxDatFlits_);
        datArrivals_.pop_front();
        // The oldest incomplete chunk receives the flit.
        for (Chunk &ch : rxDat_)
            if (ch.flits > 0) {
                ch.flits--;
                break;
            }
    }
    // The HHA sends up to wr_link_cnt write data flits per cycle when it holds credits.
    for (int link = 0; link < cfg_.wrLinkCnt; link++) {
        if (hhaDat_.empty() || hhaDat_.front().from > c) break;
        if (datSeats_ >= cfg_.snpDatCredits()) {
            ctr_.datNoCreditCycles++;
            break;
        }
        Chunk &ch = hhaDat_.front();
        if (ch.flits == static_cast<int>((ch.bytes + cfg_.busBytes() - 1) / cfg_.busBytes())) rxDat_.push_back(ch);
        ctr_.rxDatFlits++;
        datSeats_++;
        datArrivals_.push_back({c + 1 + cfg_.rxAsyncLat, 1});
        if (--ch.flits == 0) hhaDat_.pop_front();
    }
}

// ------------------------------------------------------------- transactions

void L2Buffer::unitsFor(Txn &t, std::uint64_t addr, std::uint32_t bytes) {
    const std::uint64_t ub = cfg_.unitBytes();
    for (std::uint64_t a = addr, end = addr + bytes; a < end;) {
        const std::uint64_t unit = a / ub * ub, next = std::min(end, unit + ub);
        const auto part = static_cast<std::uint32_t>(next - a);
        auto same = std::find_if(t.pending.begin(), t.pending.end(), [&](const l2b::Unit &u) { return u.addr == unit; });
        if (same != t.pending.end()) {
            same->bytes = std::min<std::uint32_t>(static_cast<std::uint32_t>(ub), same->bytes + part);
        } else {
            l2b::Unit u;
            u.addr = unit;
            u.bytes = part;
            u.bank = map_.of(unit);
            txns_.addUnit(t, u);
        }
        a = next;
    }
}

void L2Buffer::writesToMerge(Cycle c) {
    // Complete write chunks leave the rx DAT buffer into the merge buffer.
    while (!rxDat_.empty() && rxDat_.front().flits == 0) {
        Chunk &ch = rxDat_.front();
        const std::uint64_t line = ch.addr / cfg_.maxReqBytes;
        std::uint64_t id = merge_.open(line);
        if (id && txns_.at(id).readyAt <= c) {
            merge_.close(line); // left the write buffer
            id = 0;
        }
        Txn *t = nullptr;
        if (id) {
            t = &txns_.at(id);
            ctr_.merges++;
        } else {
            if (merge_.full()) {
                ctr_.mergeFull++;
                break;
            }
            if (txns_.full()) {
                ctr_.txnFull++;
                break;
            }
            t = &txns_.create(false, line);
            t->readyAt = c + cfg_.wrBufLat;
            merge_.add(line, t->id);
        }
        if (std::find(t->joins.begin(), t->joins.end(), ch.join) == t->joins.end()) t->joins.push_back(ch.join);
        else ch.join->left--; // second chunk of one call merged into the same entry
        unitsFor(*t, ch.addr, ch.bytes);
        rxDatFlits_ -= static_cast<int>((ch.bytes + cfg_.busBytes() - 1) / cfg_.busBytes());
        rxDat_.pop_front();
    }
}

void L2Buffer::snoopsToTxns(Cycle c) {
    (void)c;
    // Up to rd_link_cnt SNPs per cycle from the SNP FIFO into transactions.
    for (int link = 0; link < cfg_.rdLinkCnt && !snpFifo_.empty(); link++) {
        if (txns_.full()) {
            ctr_.txnFull++;
            break;
        }
        Chunk ch = snpFifo_.front();
        snpFifo_.pop_front();
        const std::uint64_t line = ch.addr / cfg_.maxReqBytes;
        merge_.close(line); // later writes of the line must not merge past this read
        Txn &t = txns_.create(true, line);
        t.joins.push_back(ch.join);
        unitsFor(t, ch.addr, ch.bytes);
        rdWait_.push_back(t.id);
    }
    const std::size_t window = cfg_.rdBuf > 0 ? static_cast<std::size_t>(cfg_.rdBuf) : static_cast<std::size_t>(cfg_.mixQueue);
    while (!rdWait_.empty() && rdBuf_.size() < window) {
        rdBuf_.push_back(rdWait_.front());
        rdWait_.pop_front();
    }
}

// ------------------------------------------------------------- banks

void L2Buffer::schedule(Cycle c) {
    const int groups = cfg_.bankGroups;
    struct Cand {
        std::uint64_t txn;
        std::size_t unit;
    };
    std::vector<std::vector<BankId>> rdIds(static_cast<std::size_t>(groups)), wrIds(static_cast<std::size_t>(groups));
    std::vector<std::vector<Cand>> rd(static_cast<std::size_t>(groups)), wr(static_cast<std::size_t>(groups));

    // Reads in the rd_buf: correlate with an in-flight read of the unit, or
    // become a bank candidate. Only the oldest user of a unit may proceed. A
    // read leaves the rd_buf once all its units are dispatched (rdDispatch).
    for (std::uint64_t id : rdBuf_) {
        Txn &t = txns_.at(id);
        for (std::size_t i = 0; i < t.pending.size();) {
            const l2b::Unit &u = t.pending[i];
            if (!txns_.isOldest(id, u.addr)) {
                i++;
                continue;
            }
            l2b::ReadPipe &p = pipes_[static_cast<std::size_t>(u.bank.group)];
            if (p.correlate(u.addr, id, u.bytes)) {
                ctr_.corrHit++;
                txns_.popUnit(u.addr);
                t.pending.erase(t.pending.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            if (!p.full()) {
                rd[static_cast<std::size_t>(u.bank.group)].push_back({id, i});
                rdIds[static_cast<std::size_t>(u.bank.group)].push_back(u.bank);
            }
            i++;
        }
    }
    // Writes that left the write buffer (l2_wr_buf_latency), oldest entry first;
    // a full tx RSP buffer stops new writes.
    const bool rspRoom = static_cast<int>(txRsp_.size()) < cfg_.txRspBuf;
    if (!rspRoom && !merge_.entries().empty()) ctr_.txRspBufFull++;
    for (std::uint64_t id : merge_.entries()) {
        if (!rspRoom) break;
        Txn &t = txns_.at(id);
        if (t.readyAt > c) continue;
        merge_.close(t.line);
        for (std::size_t i = 0; i < t.pending.size(); i++) {
            const l2b::Unit &u = t.pending[i];
            if (!txns_.isOldest(id, u.addr)) continue;
            wr[static_cast<std::size_t>(u.bank.group)].push_back({id, i});
            wrIds[static_cast<std::size_t>(u.bank.group)].push_back(u.bank);
        }
    }

    // schdSram: per group up to rd_link_cnt reads and 1 write per cycle.
    struct Issued {
        std::uint64_t txn;
        std::uint64_t unit;
    };
    std::vector<Issued> rdIssued, wrIssued;
    for (int g = 0; g < groups; g++) {
        const auto gi = static_cast<std::size_t>(g);
        if (rd[gi].empty() && wr[gi].empty()) continue;
        for (int slot = 0; slot < cfg_.rdLinkCnt; slot++) {
            const bool doWrite = (slot == 0);
            if (rd[gi].empty() && (!doWrite || wr[gi].empty())) break;
            if (slot > 0 && pipes_[gi].full()) break;
            static const std::vector<BankId> kNoWrites;
            const l2b::BankScheduler::Pick pk = sched_.pick(g, c, rdIds[gi], doWrite ? wrIds[gi] : kNoWrites);
            if (slot == 0) {
                if (pk.readBankFail) ctr_.rdBankDispatchFail++;
                if (pk.writeBankFail) ctr_.wrBankDispatchFail++;
            }
            if (pk.read >= 0) {
                const auto ri = static_cast<std::size_t>(pk.read);
                const Cand cd = rd[gi][ri];
                Txn &t = txns_.at(cd.txn);
                const l2b::Unit u = t.pending[cd.unit];
                sched_.issue(u.bank, c);
                pipes_[gi].issue(u.addr, cd.txn, u.bytes, c + cfg_.pipeDepth);
                ctr_.rdBankSucc++;
                rdIssued.push_back({cd.txn, u.addr});
                rd[gi].erase(rd[gi].begin() + static_cast<std::ptrdiff_t>(ri));
                rdIds[gi].erase(rdIds[gi].begin() + static_cast<std::ptrdiff_t>(ri));
            }
            if (doWrite && pk.write >= 0) {
                const Cand &cd = wr[gi][static_cast<std::size_t>(pk.write)];
                Txn &t = txns_.at(cd.txn);
                const l2b::Unit u = t.pending[cd.unit];
                sched_.issue(u.bank, c);
                pipes_[gi].invalidate(u.addr);
                ctr_.wrBankSucc++;
                wrDone_.push_back({c + sched_.busyCycles(), cd.txn});
                wrIssued.push_back({cd.txn, u.addr});
            }
            if (pk.read < 0) break;
        }
    }
    // Remove the issued units (indices are stale after the first erase).
    auto drop = [this](const std::vector<Issued> &v) {
        for (const Issued &is : v) {
            Txn &t = txns_.at(is.txn);
            auto it = std::find_if(t.pending.begin(), t.pending.end(),
                                   [&](const l2b::Unit &u) { return u.addr == is.unit; });
            t.pending.erase(it);
            txns_.popUnit(is.unit);
        }
    };
    drop(rdIssued);
    drop(wrIssued);
    rdBuf_.erase(std::remove_if(rdBuf_.begin(), rdBuf_.end(), [this](std::uint64_t id) { return txns_.at(id).pending.empty(); }),
                 rdBuf_.end());
}

void L2Buffer::bankWritesDone(Cycle c) {
    while (!wrDone_.empty() && wrDone_.front().at <= c) {
        const std::uint64_t id = wrDone_.front().txn;
        wrDone_.pop_front();
        Txn &t = txns_.at(id);
        if (--t.unitsLeft == 0) txRsp_.push_back({c + cfg_.txRspLat, id});
    }
}

void L2Buffer::pipesToTx(Cycle c) {
    // Data leaving a pipe moves to the tx DAT buffer (up to rd_link_cnt entries
    // per group and cycle); a full buffer keeps it in the pipe, which stops new bank reads.
    for (l2b::ReadPipe &p : pipes_) {
        for (int slot = 0; slot < cfg_.rdLinkCnt; slot++) {
            l2b::ReadPipe::Entry *e = p.ready(c);
            if (!e) break;
            int flits = 0;
            for (const auto &tb : e->txns)
                flits += static_cast<int>((tb.second + cfg_.busBytes() - 1) / cfg_.busBytes());
            if (txDatFlits_ + flits > cfg_.txDatBuf && txDatFlits_ > 0) {
                ctr_.txDatBufFull++;
                break;
            }
            for (const auto &tb : e->txns) {
                TxData d;
                d.txn = tb.first;
                d.flits = static_cast<int>((tb.second + cfg_.busBytes() - 1) / cfg_.busBytes());
                d.from = c + cfg_.datLat;
                txDat_.push_back(d);
            }
            txDatFlits_ += flits;
            p.pop();
        }
    }
}

std::unique_ptr<IL2Buffer> makeL2Buffer(const L2BufferConfig &cfg, fabric::SimKernel &k, L2BufferCounters &ctr) {
    return std::make_unique<L2Buffer>(cfg, k, ctr);
}

} // namespace memsim
