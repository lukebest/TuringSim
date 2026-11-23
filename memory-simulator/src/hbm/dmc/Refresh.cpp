#include "memsim/hbm/dmc/Refresh.h"

namespace memsim {
namespace hbm {

Refresh::Refresh(const HbmConfig &cfg, HbmCounters &ctr)
    : cfg_(cfg), ctr_(ctr), en_(cfg.aref && !cfg.perfectDmc), all_(!cfg.pbr),
      interval_(cfg.pbr ? cfg.tREFI / cfg.banks : cfg.tREFI), nextDue_(interval_) {}

bool Refresh::step(fabric::Cycle c, BankState &banks, bool idle) {
    if (!en_) return false;
    if (!pending_) {
        if (c < nextDue_) return false;
        if (idle) {
            // Done in the background while nothing waits for the DRAM.
            const fabric::Cycle missed = (c - nextDue_) / interval_ + 1;
            nextDue_ += missed * interval_;
            if (!all_) bank_ = static_cast<int>((bank_ + missed) % banks.banks());
            return false;
        }
        pending_ = true;
    }
    // Close the bank(s) first, one PRE per cycle.
    const int first = all_ ? 0 : bank_, last = all_ ? banks.banks() - 1 : bank_;
    bool ready = true;
    for (int b = first; b <= last; b++) {
        const BankState::Bank &k = banks.bank(b);
        if (k.open) {
            if (banks.canPre(b, c)) {
                banks.pre(b, c);
                return true;
            }
            ready = false;
        } else if (c < k.nextAct) {
            ready = false;
        }
    }
    if (!ready) return false;
    for (int b = first; b <= last; b++) banks.block(b, c + (all_ ? cfg_.tRFC : cfg_.tRFCpb));
    ctr_.ref++;
    pending_ = false;
    nextDue_ += interval_;
    if (!all_) bank_ = (bank_ + 1) % banks.banks();
    return true;
}

} // namespace hbm
} // namespace memsim
