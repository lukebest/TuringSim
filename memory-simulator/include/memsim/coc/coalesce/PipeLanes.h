#ifndef MEMSIM_COC_COALESCE_PIPE_LANES_H
#define MEMSIM_COC_COALESCE_PIPE_LANES_H

#include "fabric/Time.h"
#include <cstdint>
#include <vector>

namespace memsim {

// p_local_pipeline_cnt pipe lanes of PIPE_STAGE_1..4. A lane takes one request
// per cycle and hands it out kStages cycles later (PIPE_DONE). The lane is
// picked from the address bits above the interleave granule (stands in for
// getV200CobLocalPipeId, which is not documented).
class PipeLanes {
  public:
    static constexpr int kStages = 4;

    PipeLanes(int lanes, std::uint32_t interleaveBytes) : next_(static_cast<std::size_t>(lanes), 0) {
        while ((1u << shift_) < interleaveBytes) shift_++;
    }
    int laneOf(std::uint64_t addr) const {
        return static_cast<int>((addr >> shift_) & static_cast<std::uint64_t>(next_.size() - 1));
    }
    // Enter `lane` in cycle `c`; false if the lane already took a request then.
    bool tryEnter(int lane, fabric::Cycle c) {
        if (next_[static_cast<std::size_t>(lane)] > c) return false;
        next_[static_cast<std::size_t>(lane)] = c + 1;
        return true;
    }

  private:
    std::vector<fabric::Cycle> next_; // first cycle each lane is free again
    unsigned shift_ = 0;
};

} // namespace memsim

#endif
