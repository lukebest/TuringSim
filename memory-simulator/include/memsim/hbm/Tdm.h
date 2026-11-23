#ifndef MEMSIM_HBM_TDM_H
#define MEMSIM_HBM_TDM_H

#include "fabric/Time.h"
#include "memsim/api/HbmIf.h"
#include "memsim/hbm/HbmConfig.h"
#include <vector>

namespace memsim {
namespace hbm {

// Channel-group TDM of LPSystemTop (updateTDM / chgrt_ctrl, pi_tdm.ini), in
// DMC cycles. A channel with nothing outstanding for TDM_IDLE_TH cycles goes
// IDLE (low power). A request to an IDLE channel waits until the channel's
// wake-up slot in the TDM frame of TDM_TH + 1 cycles (IDLE2BUSY): CH0 at 0,
// CHk at TDM_IDEL2BUSY_CHk_TH, so channels of a group never wake up in the
// same cycle. TDM_BYP turns it off. (Interpretation of the doc's state
// machine; to be confirmed.)
class Tdm {
  public:
    Tdm(const HbmConfig &cfg, HbmCounters &ctr, int channels);

    // Time at which channel `ch` takes a request arriving at `t`.
    fabric::Tick admit(int ch, fabric::Tick t);
    void outstanding(int ch, int delta, fabric::Tick t);

  private:
    const HbmConfig &cfg_;
    HbmCounters &ctr_;
    fabric::Tick period_;
    std::vector<int> busy_;              // outstanding requests per channel
    std::vector<fabric::Tick> idleSince_; // last time the channel became empty
};

} // namespace hbm
} // namespace memsim

#endif
