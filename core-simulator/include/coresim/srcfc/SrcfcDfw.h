#pragma once
// srcfc_dfw (v2 + v3 L1.5 classifier): source-side flow control for data-flow workloads
// over shared die-to-die links.
//   DioMonitor : one per 3DIO link, at the requester (top-die) end. Owed read beats -> 2-bit level
//                stamped on every read DAT beat's dfwLevel (independent of fabric cbusy).
//   DfwCore    : one per requester core (in the AIC or its NI). Every count is in 64 B beats.
//                3DIO reads : private window P per link + shared pool S per core; borrowing above P
//                             only while the link's hold counter is 0 (srcfc_pcb, counted in beats).
//                writes     : private window per link; above it a write may borrow only while the core's
//                             unsent write-data beats <= wbusy and its writes on all links <= wtot.
//                L1.5 reads : window lwin per link group + shared pool lpool per core; a read weighs
//                             max(beats, lfloor).
//                             v2: mark[G] resets to 3DIO; refreshed by COC's L1.5-hit source code.
//                             v3: mark[G] resets to L1.5 (lpred=2), confirmed[G] bit set only by
//                             COC-marked DAT, stale-mark timer (ltmo_cycles / ltmode), and size gate
//                             (lsize: unconfirmed group admits only beats < lsize to L1.5 window).
//   TxnTable   : requester side, txn id -> (link, class, weight, DAT beats still expected).
// No simulator dependency.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <unordered_map>

namespace srcfc_dfw {

// Source code the COC writes on every read DAT beat it serves from L1.5 (dfwSrc field).
inline constexpr uint32_t kSrcCocL15 = 3;

struct Params {
    bool enabled = false;        // master switch; false => integration hooks must do nothing
    // 3DIO reads (beats)
    uint32_t priv = 24;          // P: private read beats per (core, link)
    uint32_t pool = 192;         // S: shared borrow beats per core
    uint32_t gate = 1;           // borrowing blocked once a latched level >= gate
    uint32_t hold = 4;           // a busy beat loads hold[L] = hold; 0 => gate on the latched level
    uint32_t hold_div = 48;      // strobe period in requester cycles (= round(32 ns * f_GHz))
    // link monitor
    uint32_t t1 = 40;            // level thresholds in units of level_unit owed beats
    uint32_t t2 = 64;
    uint32_t t3 = 128;
    uint32_t level_unit = 8;     // 8 => the level is (cnt >> 3) compared with t1/t2/t3
    uint32_t cnt_max = 4095;     // saturating owed-beat counter (12 bit)
    // writes (beats)
    uint32_t wwin = 32;          // private write beats per (core, link); 0 => writes unwindowed
    uint32_t wtot = 384;         // a borrow keeps the core's write beats on all links <= wtot; 0 => no borrow
    uint32_t wbusy = 64;         // no borrow while unsent write-data beats > wbusy; 0 => no such test
    bool wq_at_dbid = false;     // true: a write's beats count as unsent from its DBID, not from its REQ
    // L1.5 reads (beats)
    uint32_t lwin = 32;          // window per link group; 0 => no L1.5 class, every read is a 3DIO read
    uint32_t lfloor = 3;         // an L1.5 read weighs max(beats, lfloor)
    uint32_t lpool = 36;         // shared beats above lwin per core; 0 => no borrow
    bool mark_reset_l15 = false; // reset value of the group marks (v2: false "3DIO", v3 lpred=2: true "L1.5")
    uint32_t lookahead = 16;     // issue-queue lookahead depth (used by the integration, not here)
    // v3 L1.5 classifier extensions (all 0 => exact v2 semantics)
    uint32_t ltmo_cycles = 0;    // stale-mark timeout in requester cycles (= round(ltmo_ns * f_GHz)); 0 => off
    uint32_t ltmode = 0;         // 1 => only arm timer while group is unconfirmed; 0 => always arm
    uint32_t lsize = 0;          // >0 => reads with beats >= lsize on an unconfirmed group use 3DIO window
    uint32_t l15_open = 0;       // >0: a confirmed L1.5 group admits reads of at most this many beats
                                 // past lwin/lpool; larger reads stay windowed. 0: everything windowed
    uint32_t lat_target = 0;     // >0: the shared read pool starts at pool_max and shrinks one pool_step
                                 // per pool_int completions while those stay at least as fast as the best seen.
                                 // The first slower interval reopens the last step and holds. 0: the pool stays
                                 // at pool
    uint32_t pool_max = 0;       // where the pool starts, and its ceiling. 0: it stays at pool
    uint32_t pool_floor = 0;     // the probe stops here instead of at pool. 0: it can fall to pool
    uint32_t pool_grow = 0;      // beats restored per interval once the rate is lost. 0: same as pool_step
    uint32_t pool_step = 16;     // beats added or removed per control interval
    uint32_t pool_int = 256;     // control interval, in completed reads or writes
    uint32_t wlat_target = 0;    // >0: steer the shared write ceiling the same way, from completed writes,
                                 // clamped to [wtot, wtot_max]. 0: writes stay at wtot
    uint32_t wtot_max = 0;       // where that ceiling starts. 0: writes stay at wtot
};

inline uint32_t level_of(const Params& p, uint32_t owed_beats) {
    const uint64_t u = p.level_unit ? p.level_unit : 1;
    const uint64_t o = owed_beats;
    if (o >= uint64_t(p.t3) * u) return 3;
    if (o >= uint64_t(p.t2) * u) return 2;
    if (o >= uint64_t(p.t1) * u) return 1;
    return 0;
}

// ---------------------------------------------------------------- link side
class DioMonitor {
   public:
    void reset() { cnt_ = 0; }
    // E1: a read REQ that will return `beats` DAT beats was accepted down the link.
    void on_read_req(const Params& p, uint32_t beats) {
        const uint64_t n = uint64_t(cnt_) + beats;
        cnt_ = static_cast<uint32_t>(std::min<uint64_t>(p.cnt_max, n));
    }
    // E2 step 1: level for the read DAT beat leaving towards the requester (before the decrement).
    uint32_t level(const Params& p) const { return level_of(p, cnt_); }
    // E2 step 2: that beat was accepted by the requester-side network. Call ONLY on acceptance.
    void on_read_dat() {
        if (cnt_) --cnt_;
    }
    uint32_t owed_beats() const { return cnt_; }

   private:
    uint32_t cnt_ = 0;
};

// ---------------------------------------------------------------- requester side
enum class Kind : uint8_t { DioRead = 0, L15Read = 1, Write = 2 };

struct Latch {
    uint32_t loads = 0;  // links whose hold was (re)loaded this cycle
    bool busy = false;   // some link latched level >= gate this cycle
};

template <uint32_t kLinks = 8>
class DfwCore {
   public:
    DfwCore() { cb_new_.fill(-1); }
    void reset(const Params& p) {
        *this = DfwCore();
        p_ = p;
        mark_.fill(p.mark_reset_l15);
        pool_cap_ = p.lat_target && p.pool_max > p.pool ? p.pool_max : p.pool;
        pool_floor_ = p.pool_floor > p.pool && p.pool_floor < pool_cap_ ? p.pool_floor : p.pool;
        wtot_cap_ = p.wlat_target && p.wtot_max > p.wtot ? p.wtot_max : p.wtot;
    }
    const Params& params() const { return p_; }

    // ① BEGIN of a requester cycle (before any issue). Returns true if the strobe fired.
    bool begin_cycle() {
        const bool fire = p_.hold && p_.hold_div && (prescaler_ % p_.hold_div == p_.hold_div - 1);
        if (fire)
            for (auto& h : hold_)
                if (h) --h;
        ++prescaler_;
        return fire;
    }

    // Window a new read on `link` returning `beats` DAT beats goes to, decided at issue time.
    // v3: on an unconfirmed group, reads with beats >= lsize go to 3DIO window.
    Kind read_kind(uint32_t link, uint32_t beats = 1) const {
        if (!p_.lwin || !mark_[link]) return Kind::DioRead;
        const uint32_t b = std::max<uint32_t>(1, beats);
        if (p_.lsize && b >= p_.lsize && !confirmed_[link]) return Kind::DioRead;
        return Kind::L15Read;
    }
    // Beats a txn of `kind` with `beats` DAT beats holds in its window.
    uint32_t weight(Kind kind, uint32_t beats) const {
        const uint32_t b = std::max<uint32_t>(1, beats);
        return kind == Kind::L15Read ? std::max(b, p_.lfloor) : b;
    }
    bool gate_open(uint32_t link) const { return p_.hold ? hold_[link] == 0 : cb_lv_[link] < p_.gate; }

    // v3 per-group stale-mark timer helpers.
    bool arm_timer(uint32_t link, uint64_t deadline) {
        if (link >= kLinks || armed_[link]) return false;
        armed_[link] = true;
        deadline_[link] = deadline;
        return true;
    }
    void disarm_timer(uint32_t link) {
        if (link < kLinks) armed_[link] = false;
    }
    bool expire_link(uint32_t link, uint64_t now) {
        if (link >= kLinks || !armed_[link] || now < deadline_[link]) return false;
        armed_[link] = false;
        if (!mark_[link]) return false;
        mark_[link] = false;
        confirmed_[link] = false;
        return true;
    }
    // Expire all armed per-group timers whose deadline <= now. Returns number of L1.5 -> 3DIO flips.
    uint32_t expire_timers(uint64_t now) {
        if (!p_.ltmo_cycles) return 0;
        uint32_t n = 0;
        for (uint32_t g = 0; g < kLinks; ++g)
            if (expire_link(g, now)) ++n;
        return n;
    }
    uint32_t expire_timers() { return expire_timers(prescaler_); }

    // ② admission test for one read to `link` returning `beats` DAT beats. No side effect.
    bool can_issue_read(uint32_t link, uint32_t beats) const {
        const Kind k = read_kind(link, beats);
        const uint32_t w = weight(k, beats);
        if (k == Kind::L15Read) {
            // A confirmed group is served by the COC, so it never reaches the 3DIO
            // whose occupancy this window exists to protect. Leave it to the core's
            // own outstanding limit. Unconfirmed groups stay windowed.
            if (p_.l15_open && confirmed_[link] && beats <= p_.l15_open) return true;
            const uint32_t n = l15_[link];
            return n < p_.lwin || (p_.lpool && l15_pool_ + w <= p_.lpool);
        }
        const uint32_t n = rd_[link];
        const uint32_t take = excess(n + w, p_.priv) - excess(n, p_.priv);
        return n + w <= p_.priv || (rd_pool_ + take <= pool_cap_ && gate_open(link));
    }
    // ② the read really left the requester. Returns the window it entered; store it with the txn.
    Kind on_issue_read(uint32_t link, uint32_t beats) {
        const Kind k = read_kind(link, beats);
        const uint32_t w = weight(k, beats);
        if (k == Kind::L15Read) {
            if (p_.ltmo_cycles && !(p_.ltmode == 1 && confirmed_[link]))
                arm_timer(link, prescaler_ + p_.ltmo_cycles);
            l15_pool_ += excess(l15_[link] + w, p_.lwin) - excess(l15_[link], p_.lwin);
            l15_[link] += w;
        } else {
            rd_pool_ += excess(rd_[link] + w, p_.priv) - excess(rd_[link], p_.priv);
            rd_[link] += w;
        }
        return k;
    }
    // ③ one read DAT beat of a read on `link`, carrying dfwLevel `level` and dfwSrc `src`.
    // Every beat refreshes the group mark and disarms any pending timer; only beats not served
    // by the COC feed the 3DIO gate. Returns true if the group mark flipped.
    bool on_read_beat(uint32_t link, uint32_t level, uint32_t src) {
        const bool coc = src == kSrcCocL15;
        if (!coc) {
            const int8_t lv = static_cast<int8_t>(std::min<uint32_t>(level, 3));
            if (lv > cb_new_[link]) cb_new_[link] = lv;
        }
        if (p_.ltmo_cycles) disarm_timer(link);
        if (coc) confirmed_[link] = true;
        if (mark_[link] == coc) return false;
        mark_[link] = coc;
        if (!coc) confirmed_[link] = false;
        return true;
    }
    // ③ last DAT beat of a read: leave the window recorded at issue (the mark may have flipped since).
    void on_read_done(uint32_t link, Kind kind, uint32_t beats) {
        const uint32_t w = weight(kind, beats);
        if (kind == Kind::L15Read) {
            l15_pool_ -= std::min(l15_pool_, excess(l15_[link], p_.lwin) - excess(sub(l15_[link], w), p_.lwin));
            l15_[link] = sub(l15_[link], w);
        } else {
            rd_pool_ -= std::min(rd_pool_, excess(rd_[link], p_.priv) - excess(sub(rd_[link], w), p_.priv));
            rd_[link] = sub(rd_[link], w);
        }
    }

    // ② admission test for one write to `link` carrying `beats` data beats. No side effect.
    bool can_issue_write(uint32_t link, uint32_t beats) const {
        if (!p_.wwin || wr_[link] < p_.wwin) return true;
        // The unsent-data limit only earns its place on a core that is writing and nothing else.
        // While reads are in flight the same limit cuts a mixed burst short: g02's writes alternate
        // over all 8 links, so every one of them is borrowing by the middle of the burst, and holding
        // them turns the slowest block over.
        uint32_t reads = 0;
        for (uint32_t l = 0; l < kLinks; ++l) reads += rd_[l] + l15_[l];
        if (p_.wbusy && wq_ > p_.wbusy && reads == 0) return false;
        return wtot_cap_ && wsum_ + weight(Kind::Write, beats) <= wtot_cap_;
    }
    // ② the write REQ really left; unless wq_at_dbid, its `beats` data beats are now waiting to be sent.
    void on_issue_write(uint32_t link, uint32_t beats) {
        const uint32_t w = weight(Kind::Write, beats);
        wr_[link] += w;
        wsum_ += w;
        if (!p_.wq_at_dbid) wq_ += beats;
    }
    // The write's DBID arrived (targets whose write data waits for it); its data may now be sent.
    void on_write_dbid(uint32_t beats) {
        if (p_.wq_at_dbid) wq_ += beats;
    }
    // One write-data beat of this core was accepted by its port.
    void on_write_beat_sent() {
        if (wq_) --wq_;
    }
    // The write's completion response (Comp) arrived.
    void on_write_done(uint32_t link, uint32_t beats) {
        const uint32_t w = weight(Kind::Write, beats);
        wsum_ = sub(wsum_, std::min(wr_[link], w));
        wr_[link] = sub(wr_[link], w);
    }

    // ④ END of the requester cycle: registered latch of this cycle's levels.
    Latch end_cycle() {
        Latch r;
        for (uint32_t l = 0; l < kLinks; ++l) {
            if (cb_new_[l] < 0) continue;
            cb_lv_[l] = static_cast<uint8_t>(cb_new_[l]);
            if (cb_lv_[l] >= p_.gate) {
                r.busy = true;
                if (p_.hold) {
                    hold_[l] = static_cast<uint8_t>(std::min<uint32_t>(p_.hold, 255));
                    ++r.loads;
                }
            }
            cb_new_[l] = -1;
        }
        return r;
    }

    // Invariants: each pool counter equals the sum of its windows' excess; wsum is the write sum.
    bool invariant_ok() const {
        uint32_t rp = 0, lp = 0, ws = 0;
        for (uint32_t l = 0; l < kLinks; ++l) {
            rp += excess(rd_[l], p_.priv);
            lp += excess(l15_[l], p_.lwin);
            ws += wr_[l];
        }
        // The pool may pass its ceiling: the ceiling only limits new borrows, and beats already
        // borrowed stay counted until they complete after the ceiling steps back down.
        return rp == rd_pool_ && lp == l15_pool_ && ws == wsum_;
    }

    uint64_t total_residual() const {
        uint64_t r = uint64_t(rd_pool_) + l15_pool_ + wsum_ + wq_;
        for (uint32_t l = 0; l < kLinks; ++l) r += uint64_t(rd_[l]) + l15_[l] + wr_[l];
        return r;
    }

    uint32_t rd_inflight(uint32_t link) const { return rd_[link]; }
    uint32_t rd_pool_used() const { return rd_pool_; }
    uint32_t l15_inflight(uint32_t link) const { return l15_[link]; }
    uint32_t l15_pool_used() const { return l15_pool_; }
    uint32_t wr_inflight(uint32_t link) const { return wr_[link]; }
    uint32_t wr_total() const { return wsum_; }
    uint32_t wr_unsent() const { return wq_; }
    bool mark(uint32_t link) const { return mark_[link]; }
    bool confirmed(uint32_t link) const { return link < kLinks && confirmed_[link]; }
    bool armed(uint32_t link) const { return link < kLinks && armed_[link]; }
    uint64_t prescaler() const { return prescaler_; }
    uint32_t level(uint32_t link) const { return cb_lv_[link]; }
    uint32_t hold(uint32_t link) const { return hold_[link]; }
    uint32_t pool_cap() const { return pool_cap_; }
    uint32_t wtot_cap() const { return wtot_cap_; }
    // One completed write, with the requester cycles it took. The ceiling starts open and probes
    // downward: it keeps a step only while completions stay at least as fast, and the first step that
    // slows them reopens it and holds it there. A link whose window the core is actually using is
    // therefore left alone; one whose window was only adding queue is pulled back.
    void on_write_latency(uint32_t core_cycles) {
        if (!p_.wlat_target || !p_.wtot_max || p_.wtot_max <= p_.wtot) return;
        steer(core_cycles, wlat_sum_, wlat_n_, wlat_prev_, wlat_primed_, wlat_hold_, wtot_cap_, p_.wtot, p_.wtot_max, p_.wlat_target, false);
    }



    // One completed read, with the requester cycles it took. See on_write_latency.
    void on_read_latency(uint32_t core_cycles) {
        if (!p_.lat_target || !p_.pool_max || p_.pool_max <= p_.pool) return;
        steer(core_cycles, lat_sum_, lat_n_, lat_prev_, lat_primed_, lat_hold_, pool_cap_, pool_floor_, p_.pool_max, p_.lat_target, true);
    }

   private:
    void recompute_rd_pool() {
        uint32_t rp = 0;
        for (uint32_t l = 0; l < kLinks; ++l) rp += excess(rd_[l], p_.priv);
        rd_pool_ = rp;
    }

    // Move one shared ceiling by the completion rate of the last interval. The ceiling only ever
    // shrinks while that rate holds, so the search stops at the smallest window that still
    // completes as fast. lat_target is how many intervals the ceiling stays put after a step that
    // lost rate, long enough for the requests already in flight to drain before it tries again.
    // ceilingRef: judge against the fastest interval observed while the ceiling was fully open,
    // and only refresh that reference while it stays open. A reference that follows the previous
    // interval tracks a slowdown the ceiling itself is causing and so never pulls back.
    void steer(uint32_t core_cycles, uint64_t &sum, uint32_t &n, uint64_t &prev, bool &primed, uint32_t &hold,
               uint32_t &cap, uint32_t floor, uint32_t ceiling, uint32_t holdFor, bool ceilingRef) {
        // The makespan is the slowest block, so the interval is judged by its slowest completion.
        // Judging by the sum keeps a window that speeds the average while stretching that tail.
        if (core_cycles > sum) sum = core_cycles;
        if (++n < p_.pool_int) return;
        const uint32_t step = p_.pool_step ? p_.pool_step : 1;
        if (!primed) {
            prev = std::max<uint64_t>(1, sum);
            primed = true;
        } else if (hold) {
            --hold;
            prev = std::max<uint64_t>(1, sum);
        } else if (sum <= prev) {
            prev = std::max<uint64_t>(1, sum);
            cap = cap > floor + step ? cap - step : floor;
        } else {
            cap = cap + step <= ceiling ? cap + step : ceiling;
            hold = holdFor;
            prev = 0;
        }
        sum = 0;
        n = 0;
    }
   public:

   private:
    static uint32_t excess(uint32_t n, uint32_t win) { return n > win ? n - win : 0; }
    static uint32_t sub(uint32_t a, uint32_t b) { return a > b ? a - b : 0; }

    Params p_{};
    uint64_t prescaler_ = 0;
    uint32_t rd_pool_ = 0, l15_pool_ = 0, wsum_ = 0, wq_ = 0;
    uint32_t pool_cap_ = 0;
    uint32_t pool_floor_ = 0;
    uint32_t lat_n_ = 0;
    uint64_t lat_sum_ = 0;
    uint64_t lat_prev_ = 0;
    bool lat_primed_ = false;
    uint32_t lat_hold_ = 0;
    uint32_t wtot_cap_ = 0;
    uint32_t wlat_n_ = 0;
    uint64_t wlat_sum_ = 0;
    uint64_t wlat_prev_ = 0;
    bool wlat_primed_ = false;
    uint32_t wlat_hold_ = 0;
    std::array<uint32_t, kLinks> rd_{}, l15_{}, wr_{};
    std::array<bool, kLinks> mark_{};
    std::array<bool, kLinks> confirmed_{};
    std::array<bool, kLinks> armed_{};
    std::array<uint64_t, kLinks> deadline_{};
    std::array<uint8_t, kLinks> cb_lv_{}, hold_{};
    std::array<int8_t, kLinks> cb_new_{};  // -1 = no beat this cycle
};

// Requester side: per outstanding txn, its link, the window it entered and the DAT beats still expected.
class TxnTable {
   public:
    struct Entry {
        uint32_t link = 0;
        Kind kind = Kind::DioRead;
        uint32_t beats = 0;  // beats the txn was issued with (its window weight derives from this)
        uint32_t left = 0;   // read DAT beats still expected
    };
    struct Beat {
        bool tracked = false;  // false: not a dfw read (unknown id, write, untracked op)
        bool last = false;     // this beat completes the read
        Entry e{};
    };
    void clear() { m_.clear(); }
    void add(uint64_t txn_id, uint32_t link, Kind kind, uint32_t beats) {
        m_[txn_id] = {link, kind, beats, beats ? beats : 1};
    }
    Beat on_read_beat(uint64_t txn_id) {
        Beat b;
        auto it = m_.find(txn_id);
        if (it == m_.end() || it->second.kind == Kind::Write) return b;
        b.tracked = true;
        if (it->second.left) --it->second.left;
        b.e = it->second;
        if (it->second.left == 0) {
            b.last = true;
            m_.erase(it);
        }
        return b;
    }
    // Write completion response. Returns false for an unknown id or a read.
    bool on_write_comp(uint64_t txn_id, Entry& out) {
        auto it = m_.find(txn_id);
        if (it == m_.end() || it->second.kind != Kind::Write) return false;
        out = it->second;
        m_.erase(it);
        return true;
    }
    size_t size() const { return m_.size(); }

   private:
    std::unordered_map<uint64_t, Entry> m_;
};

}  // namespace srcfc_dfw
