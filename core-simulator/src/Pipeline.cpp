#include "coresim/Pipeline.h"
#include <algorithm>
#include <cmath>

namespace coresim {

void splitBursts(std::uint64_t addr, std::uint64_t len, const std::vector<std::uint32_t> &bursts, MemOp::Kind kind,
                 std::uint32_t owner, std::vector<MemOp> &out) {
    const std::uint64_t smallest = bursts.back();
    while (len > 0) {
        MemOp op;
        op.kind = kind;
        op.addr = addr;
        op.owner = owner;
        std::uint64_t take = 0;
        for (std::uint32_t b : bursts)
            if (addr % b == 0 && b <= len) {
                take = b;
                break;
            }
        if (take == 0) {
            take = std::min<std::uint64_t>(len, smallest - addr % smallest);
            op.partial = true;
        }
        op.size = static_cast<std::uint32_t>(take);
        out.push_back(op);
        addr += take;
        len -= take;
    }
}

void splitRows(std::uint64_t base, std::uint64_t rows, std::uint64_t rowBytes, std::uint64_t strideBytes,
               const std::vector<std::uint32_t> &bursts, MemOp::Kind kind, std::uint32_t owner,
               std::vector<MemOp> &out) {
    if (rows == 0 || rowBytes == 0) return;
    if (strideBytes == rowBytes) {
        splitBursts(base, rows * rowBytes, bursts, kind, owner, out);
        return;
    }
    for (std::uint64_t r = 0; r < rows; r++) splitBursts(base + r * strideBytes, rowBytes, bursts, kind, owner, out);
}

namespace {

std::int64_t cyclesFor(double amount, double perCycle) {
    return std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil(amount / perCycle)));
}

std::uint32_t clip(std::uint64_t start, std::uint64_t tile, std::uint64_t total) {
    return static_cast<std::uint32_t>(std::min(tile, total - start));
}

} // namespace

BlockPlan planBlock(const TaskDesc &t, std::uint32_t blockId, const CoreConfig &cfg) {
    BlockPlan p;
    p.task = &t;
    const std::uint64_t eb = dtypeBytes(t.dtype);
    const std::uint64_t f = cfg.frac;
    for (std::uint64_t idx = blockId; idx < t.outTiles(); idx += t.blockDim) {
        OutTile o;
        o.m0 = (idx / t.nTiles()) * t.tm;
        o.n0 = (idx % t.nTiles()) * t.tn;
        o.tm = clip(o.m0, t.tm, t.M);
        o.tn = clip(o.n0, t.tn, t.N);
        o.storeBytes = static_cast<std::uint64_t>(o.tm) * o.tn * t.outBytes();
        o.vecCycles = t.vecEpilogue ? cyclesFor(static_cast<double>(o.tm) * o.tn, cfg.vecElemsPerCycle) : 0;
        o.mte3Cycles = cyclesFor(static_cast<double>(o.storeBytes), cfg.mte3BytesPerCycle);
        const auto tileIdx = static_cast<std::uint32_t>(p.tiles.size());
        for (std::uint64_t k0 = 0; k0 < t.K; k0 += t.tk) {
            KStep s;
            s.tile = tileIdx;
            s.k0 = k0;
            s.tk = clip(k0, t.tk, t.K);
            s.firstK = k0 == 0;
            s.lastK = k0 + t.tk >= t.K;
            s.loadBytes = (static_cast<std::uint64_t>(o.tm) * s.tk + static_cast<std::uint64_t>(s.tk) * o.tn) * eb;
            s.mte1Cycles = cyclesFor(static_cast<double>(s.loadBytes), cfg.mte1BytesPerCycle);
            const std::uint64_t mf = (o.tm + f - 1) / f, kf = (s.tk + f - 1) / f, nf = (o.tn + f - 1) / f;
            s.cubeCycles = static_cast<std::int64_t>(mf * kf * nf * cfg.cycleRatio);
            p.readBytes += s.loadBytes;
            p.ksteps.push_back(s);
        }
        p.writeBytes += o.storeBytes;
        p.tiles.push_back(o);
    }
    return p;
}

std::vector<MemOp> BlockPlan::loads(std::size_t k, const CoreConfig &cfg) const {
    const TaskDesc &t = *task;
    const KStep &s = ksteps[k];
    const OutTile &o = tiles[s.tile];
    const std::uint64_t eb = dtypeBytes(t.dtype);
    const auto owner = static_cast<std::uint32_t>(k);
    std::vector<MemOp> out;
    // A[m0.., k0..]: tm rows of tk elements, lda apart
    splitRows(t.a + (o.m0 * t.lda + s.k0) * eb, o.tm, s.tk * eb, t.lda * eb, cfg.rdBursts, MemOp::Kind::Read, owner,
              out);
    // B[k0.., n0..]: tk rows of tn elements, ldb apart
    splitRows(t.b + (s.k0 * t.ldb + o.n0) * eb, s.tk, o.tn * eb, t.ldb * eb, cfg.rdBursts, MemOp::Kind::Read, owner,
              out);
    return out;
}

std::vector<MemOp> BlockPlan::stores(std::size_t tile, const CoreConfig &cfg) const {
    const TaskDesc &t = *task;
    const OutTile &o = tiles[tile];
    const std::uint64_t ob = t.outBytes();
    MemOp::Kind kind = t.out == OutMode::Write       ? MemOp::Kind::Write
                       : t.out == OutMode::AtomicF32 ? MemOp::Kind::AtomicStore
                                                     : MemOp::Kind::AtomicLoad;
    std::vector<MemOp> out;
    splitRows(t.c + (o.m0 * t.ldc + o.n0) * ob, o.tm, o.tn * ob, t.ldc * ob, cfg.wrBursts, kind,
              static_cast<std::uint32_t>(tile), out);
    return out;
}

} // namespace coresim
