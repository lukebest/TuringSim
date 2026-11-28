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

BlockPlan planMicroBench(const TaskDesc &t, std::uint32_t blockId, const CoreConfig &cfg) {
    BlockPlan p;
    p.task = &t;
    const std::uint64_t bid = blockId;

    if (t.mbKernel == MbKernel::Nz) {
        const std::uint64_t numTiles = t.rdPerBlock > 0 ? (t.rdPerBlock / t.rdTileSize) : (t.wrPerBlock / t.wrTileSize);
        const std::uint32_t rdBursts = t.rdPerBlock > 0 ? static_cast<std::uint32_t>(t.rdTileSize / t.reqSize) : 0;
        const std::uint32_t wrBursts = t.wrPerBlock > 0 ? static_cast<std::uint32_t>(t.wrTileSize / t.reqSize) : 0;
        const std::uint64_t rdSpan = t.blockOffsetEn && t.rdPerBlock > 0 ? (t.rdPerBlock / t.reqSize) * t.reqStride : 0;
        const std::uint64_t wrSpan = t.blockOffsetEn && t.wrPerBlock > 0 ? (t.wrPerBlock / t.reqSize) * t.reqStride : 0;
        const std::uint64_t aBase = t.a + bid * rdSpan;
        const std::uint64_t cBase = t.c + bid * wrSpan;
        const std::uint32_t madIters = std::max<std::uint32_t>(1, 8 / std::max<std::uint32_t>(1, t.computeDivision));
        const std::int64_t cubeCyc = static_cast<std::int64_t>(madIters * cfg.cycleRatio);
        for (std::uint32_t rep = 0; rep < t.repeats; rep++) {
            for (std::uint64_t ti = 0; ti < numTiles; ti++) {
                const auto tileIdx = static_cast<std::uint32_t>(p.tiles.size());
                OutTile o;
                o.storeBytes = static_cast<std::uint64_t>(wrBursts) * t.reqSize;
                o.mte3Cycles = o.storeBytes > 0 ? cyclesFor(static_cast<double>(o.storeBytes), cfg.mte3BytesPerCycle) : 0;
                o.mbAddr = cBase + ti * wrBursts * t.reqStride;
                o.mbStride = t.reqStride;
                o.mbBursts = wrBursts;
                o.mbSize = t.reqSize;
                p.writeBytes += o.storeBytes;
                p.tiles.push_back(o);
                if (rdBursts > 0) {
                    KStep s;
                    s.tile = tileIdx;
                    s.firstK = true;
                    s.lastK = true;
                    s.loadBytes = static_cast<std::uint64_t>(rdBursts) * t.reqSize;
                    s.mte1Cycles = o.storeBytes > 0 ? cyclesFor(static_cast<double>(s.loadBytes), cfg.mte1BytesPerCycle) : 0;
                    s.cubeCycles = o.storeBytes > 0 ? cubeCyc : 0;
                    s.mbAddr = aBase + ti * rdBursts * t.reqStride;
                    s.mbStride = t.reqStride;
                    s.mbBursts = rdBursts;
                    s.mbSize = t.reqSize;
                    p.readBytes += s.loadBytes;
                    p.ksteps.push_back(s);
                }
            }
        }
        return p;
    }

    if (t.mbKernel == MbKernel::AicAccess) {
        // Generator B: test_aic_access_v310_self (docs/external_impl/tc_spec.md 0.10.4)
        const bool isRead = t.rdPerBlock > 0;
        const std::uint64_t totalPerBlock = isRead ? t.rdPerBlock : t.wrPerBlock;
        const std::uint64_t sizePerInstr = isRead ? t.rdTileSize : t.wrTileSize;
        const std::uint64_t nLoop = totalPerBlock / sizePerInstr;
        const auto nBurst = static_cast<std::uint32_t>(sizePerInstr / t.reqSize);
        const std::uint64_t ioff = t.instrOffset > 0 ? t.instrOffset : static_cast<std::uint64_t>(nBurst) * t.reqStride;
        const std::uint64_t sbUnit = t.strideBackwardUnit > 0 ? t.strideBackwardUnit : t.reqSize;
        std::uint64_t sbLoop = 1;
        std::uint64_t fwd = nLoop;
        if (t.strideBackwardEn && sbUnit > 0) {
            sbLoop = std::max<std::uint64_t>(1, std::min<std::uint64_t>(t.reqStride / sbUnit, nLoop));
            fwd = TaskDesc::ceilDiv(nLoop, sbLoop);
        }
        const std::uint64_t bEff = (bid + t.shiftBlock) % t.blockDim;
        const std::uint64_t footprint = fwd * ioff;
        const std::uint64_t baseAddr = isRead ? t.a : t.c;
        // block_offset_en is a no-op when block_per_group == 1 (tc_spec.md 0.10.4 & 3 #4).
        const std::uint64_t blockBase = baseAddr + bEff * footprint;
        for (std::uint32_t rep = 0; rep < t.repeats; rep++) {
            for (std::uint64_t lb = 0; lb < sbLoop; lb++) {
                for (std::uint64_t lf = 0; lf < fwd; lf++) {
                    const std::uint64_t instrAddr = blockBase + lb * sbUnit + lf * ioff;
                    const auto tileIdx = static_cast<std::uint32_t>(p.tiles.size());
                    OutTile o;
                    if (!isRead) {
                        o.storeBytes = sizePerInstr;
                        o.mte3Cycles = cyclesFor(static_cast<double>(sizePerInstr), cfg.mte3BytesPerCycle);
                        o.mbAddr = instrAddr;
                        o.mbStride = t.reqStride;
                        o.mbBursts = nBurst;
                        o.mbSize = t.reqSize;
                        p.writeBytes += o.storeBytes;
                    }
                    p.tiles.push_back(o);
                    if (isRead) {
                        KStep s;
                        s.tile = tileIdx;
                        s.firstK = true;
                        s.lastK = true;
                        s.loadBytes = sizePerInstr;
                        s.mte1Cycles = 0;
                        s.cubeCycles = 0;
                        s.mbAddr = instrAddr;
                        s.mbStride = t.reqStride;
                        s.mbBursts = nBurst;
                        s.mbSize = t.reqSize;
                        p.readBytes += s.loadBytes;
                        p.ksteps.push_back(s);
                    }
                }
            }
        }
        return p;
    }

    if (t.mbKernel == MbKernel::NzV2) {
        // Generator C: test_double_buffer_nz_v2_self (docs/external_impl/tc_spec.md 0.10.5)
        const auto nValue = static_cast<std::uint32_t>(t.rdTileSize / t.reqSize);
        const std::uint64_t nTile = t.rdPerBlock / t.rdTileSize;
        const std::uint64_t loopCol = t.srcD / t.reqSize;
        const std::uint64_t loopRow = TaskDesc::ceilDiv(nTile, loopCol);
        const std::uint64_t lastInner = nTile % loopCol;
        const std::uint64_t innerOff = t.reqSize;
        const std::uint64_t outerOff = static_cast<std::uint64_t>(nValue) * t.srcD;
        const std::uint64_t bpg = std::max<std::uint32_t>(1, t.blockPerGroup);
        const std::uint64_t prevTiles = (bid / bpg) * nTile;
        const std::uint64_t blkOff = t.cutType == 1
                                         ? (prevTiles / loopCol) * outerOff + (prevTiles % loopCol) * innerOff
                                         : (bid / bpg) * nTile * outerOff;
        const std::uint64_t base = t.a + blkOff;
        for (std::uint32_t rep = 0; rep < t.repeats; rep++) {
            for (std::uint64_t o = 0; o < loopRow; o++) {
                for (std::uint64_t i = 0; i < loopCol; i++) {
                    const auto tileIdx = static_cast<std::uint32_t>(p.tiles.size());
                    p.tiles.push_back(OutTile{});
                    KStep s;
                    s.tile = tileIdx;
                    s.firstK = true;
                    s.lastK = true;
                    s.loadBytes = t.rdTileSize;
                    s.mte1Cycles = 0;
                    s.cubeCycles = 0;
                    s.mbAddr = base + o * outerOff + i * innerOff;
                    s.mbStride = t.srcD;
                    s.mbBursts = nValue;
                    s.mbSize = t.reqSize;
                    p.readBytes += s.loadBytes;
                    p.ksteps.push_back(s);
                    if (o == loopRow - 1 && lastInner != 0 && i == lastInner - 1) break;
                }
            }
        }
        return p;
    }

    // Generator D: test_double_buffer_ndnz_v3_self (docs/external_impl/tc_spec.md 0.10.6)
    const auto nValue = static_cast<std::uint32_t>(t.rdTileSize / t.reqSize);
    const std::uint64_t nTile = t.rdPerBlock / t.rdTileSize;
    const std::uint64_t col = std::max<std::uint64_t>(t.reqSize, 64);
    const std::uint64_t kCut = std::max<std::uint32_t>(1, t.kCutSize);
    const std::uint64_t loopCol = std::max<std::uint64_t>(1, (t.srcD / kCut) / col);
    const std::uint64_t loopRow = TaskDesc::ceilDiv(nTile, loopCol);
    const std::uint64_t innerOff = col;
    const std::uint64_t outerOff = static_cast<std::uint64_t>(nValue) * t.srcD;
    const std::uint64_t bpg = std::max<std::uint32_t>(1, t.blockPerGroup);
    const std::uint64_t blkGroup = bid / bpg;
    const std::uint64_t blkOff = t.cutType == 1
                                     ? (blkGroup % kCut) * col + (blkGroup / kCut) * loopRow * outerOff
                                     : blkGroup * loopRow * outerOff;
    const std::uint64_t base = t.a + blkOff;
    for (std::uint32_t rep = 0; rep < t.repeats; rep++) {
        for (std::uint64_t ti = 0; ti < nTile; ti++) {
            const std::uint64_t o = ti / loopCol;
            const std::uint64_t i = ti % loopCol;
            const auto tileIdx = static_cast<std::uint32_t>(p.tiles.size());
            p.tiles.push_back(OutTile{});
            KStep s;
            s.tile = tileIdx;
            s.firstK = true;
            s.lastK = true;
            s.loadBytes = t.rdTileSize;
            s.mte1Cycles = 0;
            s.cubeCycles = 0;
            s.mbAddr = base + o * outerOff + i * innerOff;
            s.mbStride = t.srcD;
            s.mbBursts = nValue;
            s.mbSize = t.reqSize;
            p.readBytes += s.loadBytes;
            p.ksteps.push_back(s);
        }
    }
    return p;
}

} // namespace

BlockPlan planBlock(const TaskDesc &t, std::uint32_t blockId, const CoreConfig &cfg) {
    if (t.kind == TaskKind::MicroBench) return planMicroBench(t, blockId, cfg);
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
    const auto owner = static_cast<std::uint32_t>(k);
    if (t.kind == TaskKind::MicroBench) {
        std::vector<MemOp> out;
        out.reserve(s.mbBursts);
        for (std::uint32_t j = 0; j < s.mbBursts; j++) {
            MemOp op;
            op.kind = MemOp::Kind::Read;
            op.addr = s.mbAddr + static_cast<std::uint64_t>(j) * s.mbStride;
            op.size = s.mbSize;
            op.partial = (op.addr % s.mbSize) != 0;
            op.owner = owner;
            out.push_back(op);
        }
        return out;
    }
    const OutTile &o = tiles[s.tile];
    const std::uint64_t eb = dtypeBytes(t.dtype);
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
    MemOp::Kind kind = t.out == OutMode::Write       ? MemOp::Kind::Write
                       : t.out == OutMode::AtomicF32 ? MemOp::Kind::AtomicStore
                                                     : MemOp::Kind::AtomicLoad;
    if (t.kind == TaskKind::MicroBench) {
        std::vector<MemOp> out;
        out.reserve(o.mbBursts);
        for (std::uint32_t j = 0; j < o.mbBursts; j++) {
            MemOp op;
            op.kind = kind;
            op.addr = o.mbAddr + static_cast<std::uint64_t>(j) * o.mbStride;
            op.size = o.mbSize;
            op.partial = (op.addr % o.mbSize) != 0;
            op.owner = static_cast<std::uint32_t>(tile);
            out.push_back(op);
        }
        return out;
    }
    const std::uint64_t ob = t.outBytes();
    std::vector<MemOp> out;
    splitRows(t.c + (o.m0 * t.ldc + o.n0) * ob, o.tm, o.tn * ob, t.ldc * ob, cfg.wrBursts, kind,
              static_cast<std::uint32_t>(tile), out);
    return out;
}

} // namespace coresim
