#ifndef MEMSIM_HBM_DMC_BANK_STATE_H
#define MEMSIM_HBM_DMC_BANK_STATE_H

#include "fabric/Time.h"
#include "memsim/api/HbmIf.h"
#include "memsim/hbm/HbmConfig.h"
#include <array>
#include <cstdint>
#include <vector>

namespace memsim {
namespace hbm {

// DRAM command timing of one channel, in DFI cycles (hbm3_9600M.ini):
//   ACT : bank closed and tRPpb / refresh done; tRRD_S (any bank), tRRD_L
//         (same bank group), at most 4 ACT per tFAW window
//   RD  : row open and tRCD done; tCCD_S (any) / tCCD_L (same BG);
//         tWTR_S / tWTR_L after write data; data burst on the bus at +RL
//   WR  : as RD with tRTW after a read; data burst at +WL
//   PRE : tRAS after ACT, tRTP after RD, tWR after write data
// One BL8 burst occupies the data bus for one DFI cycle. With PERFECT_DMC_EN
// only the data bus and tCCD_S remain.
class BankState {
  public:
    struct Bank {
        bool open = false;
        std::uint64_t row = 0;
        fabric::Cycle nextAct = 0, nextPre = 0, nextCas = 0;
        int casSinceAct = 0;        // column commands to the open row
        bool conflictPre = false;   // last PRE closed a row for another one
        bool actAfterConflict = false;
    };

    BankState(const HbmConfig &cfg, HbmCounters &ctr);

    const Bank &bank(int b) const { return banks_[static_cast<std::size_t>(b)]; }
    int banks() const { return static_cast<int>(banks_.size()); }
    // Consecutive banks rotate over the bank groups (bank % groups), so a
    // stream that walks the banks alternates groups and runs at tCCD_S.
    int bgOf(int b) const { return b % groups_; }

    bool canAct(int b, fabric::Cycle c) const;
    void act(int b, std::uint64_t row, fabric::Cycle c);
    bool canPre(int b, fabric::Cycle c) const;
    // `conflict`: the row is closed because a burst needs another row (not refresh).
    void pre(int b, fabric::Cycle c, bool conflict = false);
    bool canRead(int b, fabric::Cycle c) const;
    // Returns the cycle after the data burst (end of the transfer).
    fabric::Cycle read(int b, fabric::Cycle c, bool autoPre = false);
    bool canWrite(int b, fabric::Cycle c) const;
    void write(int b, fabric::Cycle c, bool autoPre = false);
    // Bank (or all banks) unavailable until `until` (refresh).
    void block(int b, fabric::Cycle until);

  private:
    const HbmConfig &cfg_;
    HbmCounters &ctr_;
    int groups_;
    std::vector<Bank> banks_;
    std::vector<fabric::Cycle> bgLastAct_, bgLastCas_, bgWrEnd_;
    fabric::Cycle lastAct_, lastCas_, lastRdCas_, wrEnd_;
    std::array<fabric::Cycle, 4> faw_; // last 4 ACT cycles (ring)
    int fawIdx_ = 0;
    std::array<fabric::Cycle, 256> bus_; // data bus cycles in use (ring of cycle stamps)

    bool busFree(fabric::Cycle at) const { return bus_[static_cast<std::size_t>(at) % bus_.size()] != at; }
    void useBus(fabric::Cycle at) { bus_[static_cast<std::size_t>(at) % bus_.size()] = at; }
    bool casCommon(int b, fabric::Cycle c) const;
    // Row hit / miss / conflict of the burst whose column command issues now:
    // first command after an ACT is a miss (bank was closed) or a conflict
    // (its ACT followed a row-change PRE), later ones are hits.
    void classify(Bank &k);
};

} // namespace hbm
} // namespace memsim

#endif
