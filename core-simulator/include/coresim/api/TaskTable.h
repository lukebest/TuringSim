#ifndef CORESIM_API_TASK_TABLE_H
#define CORESIM_API_TASK_TABLE_H

#include "coresim/api/CoreNodeIf.h"
#include <string>
#include <vector>

namespace coresim {

// Workload file: one task per line, `#` starts a comment.
//   task M=.. N=.. K=.. a=.. b=.. c=.. [id=..] [tm=128] [tn=128] [tk=64]
//        [lda=K] [ldb=N] [ldc=N] [dtype=fp16] [cdtype=dtype]
//        [out=write|atomic_f32|atomic_load] [vec=0|1] [block_dim=1]
//        [warmup=0|1] [barrier=0|1]
//   microbench kernel=nz|aic_access|nz_v2|ndnz_v3 a=.. [c=..] req=..
//        [stride=..] [src_d=..] [rd_tile=..] [wr_tile=..] [rd=0] [wr=0]
//        [instr_offset=0] [loop=1] [block_dim=120] [block_offset=0|1]
//        [stride_backward=0|1] [stride_backward_unit=0] [cut_type=0|1]
//        [k_cut=1] [compute_div=8] [block_per_group=1] [shift_block=0]
//        [out=write|atomic_f32|atomic_load] [id=..] [warmup=0|1] [barrier=0|1]
// dtype/cdtype: int8 | fp16 | bf16 | fp32. Addresses accept 0x hex.
// Any malformed line throws std::runtime_error.
struct TaskTable {
    std::vector<TaskDesc> tasks;

    static TaskTable load(const std::string &path);
    static TaskTable parse(const std::string &text, const std::string &who = "workload");
    bool hasWarmup() const;
    std::uint64_t totalBlocks() const;
    std::uint64_t measuredBlocks() const;
    std::uint64_t readBytes() const;
    std::uint64_t writeBytes() const;
    std::uint64_t measuredReadBytes() const;
    std::uint64_t measuredWriteBytes() const;
};

} // namespace coresim

#endif
