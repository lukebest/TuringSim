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
// dtype/cdtype: int8 | fp16 | bf16 | fp32. Addresses accept 0x hex.
// Any malformed line throws std::runtime_error.
struct TaskTable {
    std::vector<TaskDesc> tasks;

    static TaskTable load(const std::string &path);
    static TaskTable parse(const std::string &text, const std::string &who = "workload");
    std::uint64_t totalBlocks() const;
    std::uint64_t readBytes() const;
    std::uint64_t writeBytes() const;
};

} // namespace coresim

#endif
