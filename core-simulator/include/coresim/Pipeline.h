#ifndef CORESIM_PIPELINE_H
#define CORESIM_PIPELINE_H

#include "coresim/CoreConfig.h"
#include "coresim/api/CoreNodeIf.h"
#include <cstdint>
#include <vector>

namespace coresim {

// One bus request as produced by MTE2 (reads) or MTE3 (writes).
struct MemOp {
    enum class Kind : std::uint8_t { Read, Write, AtomicStore, AtomicLoad };
    Kind kind = Kind::Read;
    std::uint64_t addr = 0;
    std::uint32_t size = 0;
    bool partial = false;
    int chan = -1;          // -1: pick by address; 0/1: force the core's lo/hi port
    std::uint32_t owner = 0; // k-step index (reads) or output-tile index (writes)
    std::uint32_t stimTag = 0xffffffffu; // pinned stimulus transaction id (0xffffffff = auto)
};

// Splits [addr, addr+len) into bus requests. At each position the largest
// burst that is aligned there and fits is used; otherwise a partial request
// runs up to the next boundary of the smallest burst (DV200: sizes in the
// burst list that are aligned are full, everything else is partial).
void splitBursts(std::uint64_t addr, std::uint64_t len, const std::vector<std::uint32_t> &bursts, MemOp::Kind kind,
                 std::uint32_t owner, std::vector<MemOp> &out);

// `rows` row segments of `rowBytes` each, `strideBytes` apart; rows that
// touch are merged before splitting.
void splitRows(std::uint64_t base, std::uint64_t rows, std::uint64_t rowBytes, std::uint64_t strideBytes,
               const std::vector<std::uint32_t> &bursts, MemOp::Kind kind, std::uint32_t owner,
               std::vector<MemOp> &out);

// One (output tile, k slice): MTE2 loads A[tm,tk] + B[tk,tn] into an L1
// slot, MTE1 moves it to L0A/L0B, the cube accumulates into L0C.
struct KStep {
    std::uint32_t tile = 0;
    std::uint64_t k0 = 0;
    std::uint32_t tk = 0;
    bool firstK = false, lastK = false;
    std::uint64_t loadBytes = 0;
    std::int64_t mte1Cycles = 0, cubeCycles = 0;
    // MicroBench explicit burst descriptor (used when task->kind == MicroBench).
    std::uint64_t mbAddr = 0, mbStride = 0;
    std::uint32_t mbBursts = 0, mbSize = 0;
};

// One output tile: optional vector epilogue, MTE3 drains L0C to GM.
struct OutTile {
    std::uint64_t m0 = 0, n0 = 0;
    std::uint32_t tm = 0, tn = 0;
    std::uint64_t storeBytes = 0;
    std::int64_t vecCycles = 0, mte3Cycles = 0;
    // MicroBench explicit burst descriptor (used when task->kind == MicroBench).
    std::uint64_t mbAddr = 0, mbStride = 0;
    std::uint32_t mbBursts = 0, mbSize = 0;
};

// What the scalar unit expands one block into (k-steps in execution order).
struct BlockPlan {
    const TaskDesc *task = nullptr;
    std::vector<OutTile> tiles;
    std::vector<KStep> ksteps;
    std::uint64_t readBytes = 0, writeBytes = 0;

    std::vector<MemOp> loads(std::size_t kstep, const CoreConfig &cfg) const;
    std::vector<MemOp> stores(std::size_t tile, const CoreConfig &cfg) const;
};

BlockPlan planBlock(const TaskDesc &task, std::uint32_t blockId, const CoreConfig &cfg);

} // namespace coresim

#endif
