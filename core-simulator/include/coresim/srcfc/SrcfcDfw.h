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
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <unordered_map>

namespace srcfc_dfw {

// Source code the COC writes on every read DAT beat it serves from L1.5 (dfwSrc field).
inline constexpr uint32_t kSrcCocL15 = 3;

// Shared across the cores of one simulation for phases that must be coordinated
// (currently the global read-phase barrier before deferred writes are released).
struct Global {
    Global() : reads(0) {
        for (auto &p : progress) p.store(UINT64_MAX);
        for (auto &c : cellLoad) c.store(0);
    }
    std::atomic<int> reads{0};
    // Per-core count of issued reads, for progress-balanced source admission.
    std::array<std::atomic<std::uint64_t>, 128> progress;
    std::array<std::atomic<int>, 128 * 32> cellLoad;
};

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
    // ---- source-side contiguous read combining (BIU-level; 0 => off) ----
    uint32_t merge_max = 0;      // largest merged request in bytes (multiple of 64); 0 => off
    uint32_t merge_wait = 0;     // hold an unpaired head read while fewer than this many reads are queued
    uint32_t merge_tmo = 0;      // requester cycles an unpaired read may wait before it goes anyway
    uint32_t balance = 0;        // >0: compare this many queued reads and issue the least-loaded link group
    uint32_t rd_rot = 0;         // >0: rotate each core's read phase by coreId over this many address slots
    uint32_t rd_shift = 12;      // address shift selecting the rotation slot (default 4 KiB pages)
    uint32_t wr_rot = 0;         // >0: rotate each core's write phase by coreId over this many address slots
    uint32_t wr_shift = 12;      // address shift selecting the write rotation slot
    // ---- lock credits (v4): the COC lock table counted in requests, not beats ----
    // The COC stamps its lock-table occupancy level on every response it sends up
    // (lockLevel, separate from the 3DIO dfwLevel). A lock entry is held by one request from
    // the moment the COC grants it until its data has gone down, so what overflows the
    // table is a count of requests, whatever their size.
    uint32_t lcred = 0;          // C: read requests in flight per (core, link group); 0 => off
    uint32_t lborrow = 0;        // extra requests per core, borrowed while the group's level < lgate
    uint32_t lgate = 2;          // level at which borrowing stops
    bool l15_free = true;        // a group confirmed as L1.5-hit is not lock-credited
    uint32_t wcnt = 0;           // write requests in flight per (core, link group); 0 => off
    uint32_t wlow = 0;           // when the lock level is high, still allow this many per group
    uint32_t wgate = 2;          // writes to a group wait while its latched level >= wgate
    uint32_t wgate_tmo = 600;    // requester cycles a write may wait on the level before it goes anyway
    uint32_t wq_cap = 0;         // hard cap on per-core outstanding write data beats (wsum + wq); 0 => off
    uint32_t read_ahead = 0;     // >0: when the queue head is blocked by its link window, look this many
                                 // entries ahead for a read whose link still has room; 0 => strict FIFO
    bool wr_off_with_reads = false; // disable the fixed write window once the core has issued a read
    uint32_t write_skip = 0;     // 0: write lookahead stays on the head link; 1: pass a blocked write on
                                 // a read-free core with a write on another link; 2: always allow it
    uint32_t wr_defer_reads = 0; // N>0: hold writes while the core has queued reads or >= N reads in
                                 // flight, so the read half of a mixed block drains before its writes
    bool wr_first = false;       // admit queued writes before the same step's reads
    uint32_t fair_slack = 0;     // >0: hold an ahead core's reads to fair_window once ahead of the slowest by this many
    uint32_t fair_window = 128;  // outstanding-read cap for a core that is ahead of the slowest
    bool warm_only = false;      // apply the read scheduling phase only before the warmup reset
    bool post_warm = false;      // apply the read scheduling phase only after the warmup reset
    uint32_t cell_cred = 0;      // shared in-flight requests per (die, COC link, local pipe lane); 0 off
    bool auto_mode = false;      // uniform load-adaptive source flow control (no workload fingerprint)
    // Mixed read/write phases get natural backpressure from both directions;
    // leave their 3DIO read window open while still honouring the L1.5
    // classifier window (which protects the COC from mispredicted local hits).
    bool mixed_open_dio = false;
    // Hardware request budget of the owning core.  With auto_mode set, the source
    // windows/credits only engage when that budget is larger than the source's
    // own total bound; a core that already limits itself to the normal envelope
    // cannot be overloaded by the source window and is left unobstructed.
    uint32_t core_read_budget = 0;  // core read_ostd limit, in 64 B beats
    uint32_t core_write_budget = 0; // core store-buffer depth, in write requests
    bool lock_sensor = false;    // ask the COC to stamp its lock-table level
    // ---- source-side contiguous write combining (BIU-level; 0 => off) ----
    uint32_t wmerge_max = 0;     // largest merged write request in bytes (multiple of 64); 0 => off
    uint32_t wmerge_wait = 0;    // hold an unpaired head write while fewer than this many writes are queued
    uint32_t wmerge_tmo = 0;     // requester cycles an unpaired write may wait before it goes anyway
    // ---- home-grouped write burst scheduling (BIU-level; 0 => off) ----
    uint32_t wgroup = 0;         // window in writes: hold the queue until this many writes are buffered,
                                 // then drain them grouped by target HA port (bursts per DRAM channel)
    bool wgroup_mixed = false;   // allow home-grouped write bursts on cores that also issue reads
    uint32_t wgroup_tmo = 0;     // requester cycles before a held queue is released anyway; 0 => only block end
    // ---- per-core launch phase spread (BIU-level; 0 => off) ----
    uint32_t stagger_mod = 0;    // spread cores over this many distinct phase slots by coreId
    uint32_t stagger_cycles = 0; // requester cycles between adjacent slots
    uint32_t rd_serial = 0;      // >0: do not issue a later k-step's reads until the oldest in-flight one finishes
    uint32_t rate_steer = 0;     // >0: steer the read pool by completion interval time instead of per-read latency
    uint32_t wr_defer_global = 0; // >0: hold writes until ALL cores' reads have drained (global barrier)
    uint32_t no_alloc = 0;       // source streaming hint: 1 always, 2 after the warmup phase reset
    std::shared_ptr<Global> global;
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
    DfwCore() { cb_new_.fill(-1); lk_new_.fill(-1); }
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

    // With load-adaptive auto, a core whose own outstanding budget sits inside
    // the source's total window never exercises the window; pass traffic through.
    bool read_window_bypass() const {
        return p_.auto_mode && p_.core_read_budget &&
               uint64_t(p_.core_read_budget) <= uint64_t(kLinks) * p_.priv + p_.pool;
    }
    bool write_gate_bypass() const {
        return p_.auto_mode && p_.core_write_budget &&
               uint64_t(p_.core_write_budget) <= uint64_t(kLinks) * p_.wcnt;
    }
    // ② admission test for one read to `link` returning `beats` DAT beats. No side effect.
    bool can_issue_read(uint32_t link, uint32_t beats) const {
        if (read_window_bypass()) return true;
        const Kind k = read_kind(link, beats);
        const uint32_t w = weight(k, beats);
        if (p_.mixed_open_dio && k != Kind::L15Read) return lock_ok(link);
        if (k == Kind::L15Read) {
            // A confirmed group is served by the COC, so it never reaches the 3DIO
            // whose occupancy this window exists to protect. Leave it to the core's
            // own outstanding limit. Unconfirmed groups stay windowed.
            if (p_.l15_open && confirmed_[link] && beats <= p_.l15_open) return true;
            const uint32_t n = l15_[link];
            if (!(n < p_.lwin || (p_.lpool && l15_pool_ + w <= p_.lpool))) return false;
            // Predicted L1.5 but not yet confirmed: it may still miss and take a lock entry.
            return lock_ok(link);
        }
        const uint32_t n = rd_[link];
        const uint32_t take = excess(n + w, p_.priv) - excess(n, p_.priv);
        if (!(n + w <= p_.priv || (rd_pool_ + take <= pool_cap_ && gate_open(link)))) return false;
        return lock_ok(link);
    }
    // Lock-credit test alone: a read of the 3DIO class on `link` may leave while the
    // group holds fewer than lcred requests, or more only by borrowing from lborrow
    // while the group's last latched COC lock level is below lgate.
    bool lock_ok(uint32_t link) const {
        if (read_window_bypass()) return true;
        if (!p_.lcred) return true;
        if (p_.l15_free && confirmed_[link]) return true;
        return rdc_[link] < p_.lcred || (rdc_[link] < p_.lcred + p_.lborrow && lock_lv_[link] < p_.lgate);
    }
    // A response carried the group's COC lock-table occupancy level.
    void on_lock_level(uint32_t link, uint32_t level) {
        if (link >= kLinks) return;
        const int8_t lv = static_cast<int8_t>(std::min<uint32_t>(level, 3));
        if (lv > lk_new_[link]) lk_new_[link] = lv;
    }
    void on_write_level(uint32_t link, uint32_t level) { on_lock_level(link, level); }
    // ② the read really left the requester. Returns the window it entered; store it with the txn.
    Kind on_issue_read(uint32_t link, uint32_t beats) {
        read_issued_ = true;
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
        if (link < kLinks) ++rdc_[link];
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
        if (link < kLinks) rdc_[link] = sub(rdc_[link], 1);
    }

    // ② admission test for one write to `link` carrying `beats` data beats. No side effect.
    bool can_issue_write(uint32_t link, uint32_t beats) const {
        if (write_gate_bypass()) return true;
        const uint32_t w = weight(Kind::Write, beats);
        // Hard data-backlog cap: counts a write from REQ issue until its data has been
        // accepted by the port, including data already promised by DBID.
        if (p_.wq_cap && wsum_ + wq_ + w > p_.wq_cap) return false;
        const bool wwin_on = p_.wwin && !(p_.wr_off_with_reads && read_issued_);
        if (!wwin_on || wr_[link] < p_.wwin) return true;
        // The unsent-data limit only earns its place on a core that is writing and nothing else.
        // While reads are in flight the same limit cuts a mixed burst short: g02's writes alternate
        // over all 8 links, so every one of them is borrowing by the middle of the burst, and holding
        // them turns the slowest block over.
        uint32_t reads = 0;
        for (uint32_t l = 0; l < kLinks; ++l) reads += rd_[l] + l15_[l];
        if (p_.wbusy && wq_ > p_.wbusy && reads == 0) return false;
        return wtot_cap_ && wsum_ + weight(Kind::Write, beats) <= wtot_cap_;
    }
    // Lock-credit test for a write on `link`: its CompDBIDResp comes back from the COC
    // long before the HA has taken the data, so a window that closes on that response
    // measures nothing. What says whether the COC and the HA behind it are loaded is the
    // lock level the COC stamped on the last response of the group.
    bool lock_ok_write(uint32_t link) {
        if (link >= kLinks) return true;
        if (write_gate_bypass()) return true;
        if (p_.wcnt && wrc_[link] >= p_.wcnt) return false;
        if (lock_lv_[link] < p_.wgate) {
            wblock_since_[link] = 0;
            return true;
        }
        if (p_.wlow) return wrc_[link] < p_.wlow;
        // A full lock table answers nothing, so a closed gate could stay closed for
        // good. A write that has waited wgate_tmo cycles goes regardless: that is the
        // anti-starvation floor, and one request is all the table needs to answer.
        if (p_.wgate_tmo && wblock_since_[link] && prescaler_ - wblock_since_[link] >= p_.wgate_tmo) return true;
        if (!wblock_since_[link]) wblock_since_[link] = prescaler_ ? prescaler_ : 1;
        return false;
    }
    // ② the write REQ really left; unless wq_at_dbid, its `beats` data beats are now waiting to be sent.
    void on_issue_write(uint32_t link, uint32_t beats) {
        const uint32_t w = weight(Kind::Write, beats);
        wr_[link] += w;
        wsum_ += w;
        if (link < kLinks) {
            ++wrc_[link];
            wblock_since_[link] = 0;
        }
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
        if (link < kLinks) wrc_[link] = sub(wrc_[link], 1);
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
        for (uint32_t l = 0; l < kLinks; ++l) {
            if (lk_new_[l] >= 0) {
                lock_lv_[l] = static_cast<uint8_t>(lk_new_[l]);
                lk_new_[l] = -1;
            }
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
    uint32_t rd_count(uint32_t link) const { return link < kLinks ? rdc_[link] : 0; }
    uint32_t wr_count(uint32_t link) const { return link < kLinks ? wrc_[link] : 0; }
    bool mark(uint32_t link) const { return mark_[link]; }
    bool confirmed(uint32_t link) const { return link < kLinks && confirmed_[link]; }
    bool armed(uint32_t link) const { return link < kLinks && armed_[link]; }
    uint64_t prescaler() const { return prescaler_; }
    uint32_t level(uint32_t link) const { return cb_lv_[link]; }
    uint32_t lock_level(uint32_t link) const { return link < kLinks ? lock_lv_[link] : 0; }
    bool read_issued() const { return read_issued_; }
    bool write_skip_other() const {
        return p_.write_skip == 2 || (p_.write_skip == 1 && !read_issued_);
    }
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
    // Completion interval time (requester cycles for pool_int completions). Same probe policy,
    // directly judging throughput rather than the per-request latency.
    void on_read_rate_interval(uint64_t cycles) {
        if (!p_.lat_target || !p_.pool_max || p_.pool_max <= p_.pool) return;
        const uint32_t step = p_.pool_step ? p_.pool_step : 1;
        const uint64_t v = std::max<uint64_t>(1, cycles);
        if (!lat_primed_) {
            lat_prev_ = v;
            lat_primed_ = true;
        } else if (lat_hold_) {
            --lat_hold_;
            lat_prev_ = v;
        } else if (v <= lat_prev_) {
            lat_prev_ = v;
            pool_cap_ = pool_cap_ > pool_floor_ + step ? pool_cap_ - step : pool_floor_;
        } else {
            pool_cap_ = pool_cap_ + step <= p_.pool_max ? pool_cap_ + step : p_.pool_max;
            lat_hold_ = p_.lat_target;
            lat_prev_ = 0;
        }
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
    std::array<uint32_t, kLinks> rdc_{}, wrc_{}; // requests in flight per group (lock credits)
    std::array<std::uint64_t, kLinks> wblock_since_{}; // prescaler value when the write gate closed
    std::array<bool, kLinks> mark_{};
    std::array<bool, kLinks> confirmed_{};
    std::array<bool, kLinks> armed_{};
    std::array<uint64_t, kLinks> deadline_{};
    std::array<uint8_t, kLinks> cb_lv_{}, hold_{};
    std::array<int8_t, kLinks> cb_new_{};  // -1 = no beat this cycle
    std::array<uint8_t, kLinks> lock_lv_{}; // latched COC lock-table level per group
    std::array<int8_t, kLinks> lk_new_{};   // -1 = no response this cycle
    bool read_issued_ = false;             // core has issued at least one read
};

// Requester side: per outstanding txn, its link, the window it entered and the DAT beats still expected.
class TxnTable {
   public:
    struct Entry {
        uint32_t link = 0;
        Kind kind = Kind::DioRead;
        uint32_t beats = 0;  // beats the txn was issued with (its window weight derives from this)
        uint32_t left = 0;   // read DAT beats still expected
        uint32_t cell = 0;   // shared per-lane cell key for cell_cred accounting
    };
    struct Beat {
        bool tracked = false;  // false: not a dfw read (unknown id, write, untracked op)
        bool last = false;     // this beat completes the read
        Entry e{};
    };
    void clear() { m_.clear(); }
    void add(uint64_t txn_id, uint32_t link, Kind kind, uint32_t beats, uint32_t cell = 0) {
        m_[txn_id] = {link, kind, beats, beats ? beats : 1, cell};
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
    // The entry of a write that is still waiting for its completion, without removing it.
    bool peek_write(uint64_t txn_id, Entry& out) const {
        auto it = m_.find(txn_id);
        if (it == m_.end() || it->second.kind != Kind::Write) return false;
        out = it->second;
        return true;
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
