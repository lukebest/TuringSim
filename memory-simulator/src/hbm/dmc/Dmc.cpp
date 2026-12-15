#include "memsim/hbm/dmc/Dmc.h"
#include <algorithm>
#include <cmath>

namespace memsim {
namespace hbm {

using fabric::Cycle;
using fabric::Tick;

namespace {
// DMC-cycle thresholds of hbmsystem.ini in DFI cycles.
Cycle dfiCycles(int dmcCycles, const HbmConfig &c) {
    return static_cast<Cycle>(std::ceil(dmcCycles / c.dmcGhz / c.tDfiNs));
}
} // namespace

Dmc::Dmc(const HbmConfig &cfg, fabric::SimKernel &k, HbmCounters &ctr, BurstCb readData, BurstCb writeTaken)
    : cfg_(cfg), k_(k), ctr_(ctr), readData_(std::move(readData)), writeTaken_(std::move(writeTaken)),
      period_(fabric::nsToTicks(cfg.tDfiNs)), timeoutRd_(dfiCycles(cfg.timeoutRd, cfg)),
      timeoutWr_(dfiCycles(cfg.timeoutWr, cfg)), map_(cfg.banks, cfg.banksPerBg, cfg.intlvLog, cfg.rowBytes, cfg.deintlvWays),
      banks_(cfg, ctr), refresh_(cfg, ctr) {
    for (auto &u : rowUsers_) u.resize(static_cast<std::size_t>(cfg.banks));
}

bool Dmc::busy() const { return !ar_.empty() || !aw_.empty() || work() || inFlight_ > 0; }

void Dmc::submit(const DmcReqPtr &r, Tick at) {
    (r->read ? ar_ : aw_).push_back({at, r});
    wake(cycleOf(std::max(at, k_.now())));
}

void Dmc::wake(Cycle c) {
    c = std::max(c, last_ + 1);
    if (wakeAt_ >= 0 && wakeAt_ <= c) return;
    wakeAt_ = c;
    k_.scheduleAt(c * period_, [this, c] {
        if (wakeAt_ != c) return;
        wakeAt_ = -1;
        tick(c);
    });
}

// ------------------------------------------------------------- queues

void Dmc::enqueue(std::vector<Burst> &q, const DmcReqPtr &r, Cycle c) {
    const std::uint64_t bb = cfg_.burstBytes();
    for (std::uint64_t a = r->addr / bb * bb; a < r->addr + std::max<std::uint32_t>(r->bytes, 1); a += bb) {
        Burst b;
        b.req = r;
        b.addr = a;
        b.dram = map_.of(a);
        b.enq = c;
        r->left++;
        if (r->read) {
            auto fw = wrAddrs_.find(a);
            if (fw != wrAddrs_.end()) {
                // Data still in the write queue: forwarded, no DRAM access.
                ctr_.wrForward++;
                inFlight_++;
                const Tick at = (c + 1) * period_;
                k_.scheduleAt(at, [this, r, at] {
                    inFlight_--;
                    readData_(r, at);
                });
                continue;
            }
        } else {
            wrAddrs_[a]++;
        }
        rowUsers_[r->read ? 0 : 1][static_cast<std::size_t>(b.dram.bank)][b.dram.row]++;
        q.push_back(b);
    }
}

void Dmc::admit(Cycle c) {
    const Tick now = c * period_;
    const std::uint32_t bb = cfg_.burstBytes();
    auto burstsOf = [bb](const DmcReq &r) {
        return static_cast<int>((r.addr + std::max<std::uint32_t>(r.bytes, 1) + bb - 1) / bb - r.addr / bb);
    };
    bool stalled = false;
    while (!ar_.empty() && ar_.front().at <= now) {
        const DmcReqPtr r = ar_.front().req;
        if (!rdQ_.empty() && static_cast<int>(rdQ_.size()) + burstsOf(*r) > cfg_.rdQueue) {
            stalled = true;
            break;
        }
        ar_.pop_front();
        enqueue(rdQ_, r, c);
    }
    while (!aw_.empty() && aw_.front().at <= now) {
        const DmcReqPtr r = aw_.front().req;
        if (!wrQ_.empty() && static_cast<int>(wrQ_.size()) + burstsOf(*r) > cfg_.wrQueue) {
            stalled = true;
            break;
        }
        aw_.pop_front();
        enqueue(wrQ_, r, c);
        writeTaken_(r, now);
    }
    if (stalled) ctr_.axiStallCycles++;
    ctr_.rdQueuePeak = std::max<std::int64_t>(ctr_.rdQueuePeak, static_cast<std::int64_t>(rdQ_.size()));
    ctr_.wrQueuePeak = std::max<std::int64_t>(ctr_.wrQueuePeak, static_cast<std::int64_t>(wrQ_.size()));
}

void Dmc::remove(std::vector<Burst> &q, int i) {
    Burst &b = q[static_cast<std::size_t>(i)];
    auto &users = rowUsers_[b.req->read ? 0 : 1][static_cast<std::size_t>(b.dram.bank)];
    auto it = users.find(b.dram.row);
    if (--it->second == 0) users.erase(it);
    if (!b.req->read) {
        auto w = wrAddrs_.find(b.addr);
        if (--w->second == 0) wrAddrs_.erase(w);
    }
    q.erase(q.begin() + i);
}

// ------------------------------------------------------------- scheduling

int Dmc::pickColumn(std::vector<Burst> &q, bool read, Cycle c, const DmcReq *only, int hold) {
    for (std::size_t i = 0; i < q.size(); i++) {
        Burst &b = q[i];
        if (only && b.req.get() != only) continue;
        if (b.dram.bank == hold) continue;
        const BankState::Bank &k = banks_.bank(b.dram.bank);
        const bool rowOk = cfg_.perfectDmc || (k.open && k.row == b.dram.row);
        if (rowOk && (read ? banks_.canRead(b.dram.bank, c) : banks_.canWrite(b.dram.bank, c)))
            return static_cast<int>(i);
        if (!cfg_.zhuque) break; // FCFS: only the oldest burst
    }
    return -1;
}

bool Dmc::rowCommand(std::vector<Burst> &q, Cycle c, const DmcReq *only) {
    if (cfg_.perfectDmc) return false;
    for (Burst &b : q) {
        if (only && b.req.get() != only) continue;
        const int bank = b.dram.bank;
        const BankState::Bank &k = banks_.bank(bank);
        if (!(k.open && k.row == b.dram.row) && !refresh_.blocks(bank)) {
            if (!k.open) {
                if (banks_.canAct(bank, c)) {
                    banks_.act(bank, b.dram.row, c);
                    return true;
                }
            } else {
                // Row conflict: close the row once no burst of this queue still
                // hits it (FR-FCFS), at once for FCFS or a timed-out request.
                const auto &users = rowUsers_[b.req->read ? 0 : 1][static_cast<std::size_t>(bank)];
                const bool keep = cfg_.zhuque && !only && users.count(k.row) > 0;
                if (!keep && banks_.canPre(bank, c)) {
                    banks_.pre(bank, c, true);
                    return true;
                }
            }
        }
        if (!cfg_.zhuque) break;
    }
    return false;
}

void Dmc::tick(Cycle c) {
    last_ = c;
    admit(c);
    const bool rowBusy = refresh_.step(c, banks_, !work());
    if (work()) {
        ctr_.activeCycles++;
        // Write drain (posted writes): high / low watermarks, or no read waits.
        if (draining_ && static_cast<int>(wrQ_.size()) <= cfg_.wrDrainLow) draining_ = false;
        if (!draining_ && static_cast<int>(wrQ_.size()) >= cfg_.wrDrainHigh) {
            draining_ = true;
            ctr_.wrDrains++;
        }
        const bool writes = !wrQ_.empty() && (draining_ || rdQ_.empty());
        std::vector<Burst> &q = writes ? wrQ_ : rdQ_;
        const Cycle timeout = writes ? timeoutWr_ : timeoutRd_;
        // TIMEOUT_PRI_*: the oldest request, once timed out, goes first (it may
        // close a row others still hit); when it cannot issue this cycle the
        // normal FR-FCFS order applies, so a blocked bank never stalls the rest.
        const DmcReq *only = c - q.front().enq > timeout ? q.front().req.get() : nullptr;
        int i = only ? pickColumn(q, !writes, c, only) : -1;
        if (i < 0) {
            // A timed-out request waiting on a row conflict holds its bank: row
            // hits of other requests would keep pushing its PRE out (tRTP / tWR).
            int hold = -1;
            if (only && !cfg_.perfectDmc)
                for (const Burst &b : q)
                    if (b.req.get() == only) {
                        const BankState::Bank &k = banks_.bank(b.dram.bank);
                        if (k.open && k.row != b.dram.row) hold = b.dram.bank;
                        break;
                    }
            i = pickColumn(q, !writes, c, nullptr, hold);
        }
        if (i >= 0) {
            Burst &b = q[static_cast<std::size_t>(i)];
            const auto &users = rowUsers_[writes ? 1 : 0][static_cast<std::size_t>(b.dram.bank)];
            auto uit = users.find(b.dram.row);
            const bool lastOnRow = (uit != users.end() && uit->second <= 1);
            const bool autoPre = cfg_.closePageAp && !cfg_.perfectDmc && lastOnRow;
            if (writes) {
                banks_.write(b.dram.bank, c, autoPre);
            } else {
                const Tick at = (banks_.read(b.dram.bank, c, autoPre) + cfg_.tCmdPhy + cfg_.tDatPhy) * period_;
                const DmcReqPtr r = b.req;
                inFlight_++;
                k_.scheduleAt(at, [this, r, at] {
                    inFlight_--;
                    readData_(r, at);
                });
            }
            remove(q, i);
        }
        if (!rowBusy && !q.empty() && !(only && rowCommand(q, c, only))) rowCommand(q, c, nullptr);
    }
    if (work() || (!ar_.empty() && ar_.front().at <= (c + 1) * period_) ||
        (!aw_.empty() && aw_.front().at <= (c + 1) * period_)) {
        wake(c + 1);
    } else {
        Tick next = -1;
        if (!ar_.empty()) next = ar_.front().at;
        if (!aw_.empty() && (next < 0 || aw_.front().at < next)) next = aw_.front().at;
        if (next >= 0) wake(cycleOf(next));
    }
}

} // namespace hbm
} // namespace memsim
