#ifndef MEMSIM_COC_COALESCE_PIPE_LANES_H
#define MEMSIM_COC_COALESCE_PIPE_LANES_H

#include "fabric/Time.h"
#include "memsim/api/Interleave.h"
#include <memory>
#include <stdexcept>
#include <cstdint>
#include <vector>

namespace memsim {

// p_local_pipeline_cnt pipe lanes of PIPE_STAGE_1..4. A lane takes one request
// per cycle and hands it out kStages cycles later (PIPE_DONE). The lane is
// the DAW's cobLocalPipeId (p_pipe_interleave_mode 0, doc 08 3.9) when the
// shared Interleaver is given, else the address bits above the granule.
class PipeLanes {
  public:
    static constexpr int kStages = 4;

    PipeLanes(int lanes, std::uint32_t interleaveBytes, std::shared_ptr<const Interleaver> intlv = nullptr,
              int topDie = -1)
        : next_(static_cast<std::size_t>(lanes), 0), intlv_(std::move(intlv)), topDie_(topDie) {
        while ((1u << shift_) < interleaveBytes) shift_++;
        // doc 08 3.9: DAW cobLocalPipeId must stay below p_local_pipeline_cnt
        // (to be confirmed for io_port_idx >= 2); fail loudly, never truncate.
        if (intlv_ && intlv_->maxCobLocalPipeId() >= lanes)
            throw std::runtime_error("coc: DAW cobLocalPipeId reaches " + std::to_string(intlv_->maxCobLocalPipeId()) +
                                     " but p_local_pipeline_cnt is " + std::to_string(lanes));
    }
    int laneOf(std::uint64_t addr) const {
        if (intlv_) {
            const int pipe = topDie_ >= 0 ? intlv_->daw(addr, topDie_).cobLocalPipeId
                                          : intlv_->daw(addr).cobLocalPipeId;
            return pipe;
        }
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
    std::shared_ptr<const Interleaver> intlv_;
    int topDie_ = -1;
};

} // namespace memsim

#endif
