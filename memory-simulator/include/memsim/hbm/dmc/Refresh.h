#ifndef MEMSIM_HBM_DMC_REFRESH_H
#define MEMSIM_HBM_DMC_REFRESH_H

#include "fabric/Time.h"
#include "memsim/api/HbmIf.h"
#include "memsim/hbm/HbmConfig.h"
#include "memsim/hbm/dmc/BankState.h"

namespace memsim {
namespace hbm {

// AREF_EN / PBR_EN. Per-bank refresh: every tREFI / banks DFI cycles the next
// bank (round robin) is closed and refreshed for tRFCpb. All-bank refresh:
// every tREFI all banks are closed and refreshed for tRFC. A bank waiting
// for its refresh takes no new ACT; refresh commands win the command bus.
// While the channel is idle refreshes are assumed done in the background
// (the next due time is pulled forward without blocking anything).
class Refresh {
  public:
    Refresh(const HbmConfig &cfg, HbmCounters &ctr);

    // True if bank b must not be activated (refresh pending on it).
    bool blocks(int b) const { return pending_ && (all_ || b == bank_); }
    // Advances to cycle c; may use the command bus (returns true if it did).
    bool step(fabric::Cycle c, BankState &banks, bool idle);

  private:
    const HbmConfig &cfg_;
    HbmCounters &ctr_;
    bool en_, all_;
    fabric::Cycle interval_, nextDue_;
    bool pending_ = false;
    int bank_ = 0;
};

} // namespace hbm
} // namespace memsim

#endif
