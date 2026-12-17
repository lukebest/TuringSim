#ifndef CORESIM_API_CORE_NODE_IF_H
#define CORESIM_API_CORE_NODE_IF_H

// Contract between a core model and the NoC simulator.
//
// A core is any fabric::Endpoint (cycle-accurate or TLM) that also implements
// ICoreNode. The NoC side only uses the headers in coresim/api/, so another
// core model can replace this one by providing a CMake target `coresim` with
// the same api/ headers (see CORESIM_DIR in noc-simulator/CMakeLists.txt).
#include "coresim/api/AddressMap.h"
#include "coresim/api/CoreParams.h"
#include "coresim/srcfc/SrcfcDfw.h"
#include "fabric/Endpoint.h"
#include "fabric/Stats.h"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace coresim {

constexpr int kCoreIfVersion = 1;

enum class DType : std::uint8_t { Int8, Fp16, Bf16, Fp32 };
inline std::uint32_t dtypeBytes(DType d) {
    switch (d) {
    case DType::Int8: return 1;
    case DType::Fp16:
    case DType::Bf16: return 2;
    default: return 4;
    }
}

// How the output tile reaches global memory.
enum class OutMode : std::uint8_t { Write, AtomicF32, AtomicLoad };

enum class TaskKind : std::uint8_t { Gemm, MicroBench };

enum class MbKernel : std::uint8_t { Nz, AicAccess, NzV2, NdNzV3 };

// One matmul task C[M,N] = A[M,K] x B[K,N] (row-major, strides in elements),
// tiled tm x tn x tk, or one MicroBench stimulus task (docs/external_impl/tc_spec.md).
// The output tiles are spread over `blockDim` blocks round robin (tile t
// belongs to block t % blockDim).
struct TaskDesc {
    std::uint32_t id = 0;
    TaskKind kind = TaskKind::Gemm;
    bool warmup = false;
    bool barrier = false;

    // GEMM parameters (kind == TaskKind::Gemm)
    std::uint64_t M = 0, N = 0, K = 0;
    std::uint64_t tm = 128, tn = 128, tk = 64;
    std::uint64_t a = 0, b = 0, c = 0;
    std::uint64_t lda = 0, ldb = 0, ldc = 0;
    DType dtype = DType::Fp16;
    DType cdtype = DType::Fp16;
    OutMode out = OutMode::Write;
    bool vecEpilogue = false;
    std::uint32_t blockDim = 1;

    // MicroBench parameters (kind == TaskKind::MicroBench)
    MbKernel mbKernel = MbKernel::Nz;
    std::uint32_t reqSize = 256;
    std::uint64_t reqStride = 512;
    std::uint64_t rdTileSize = 0;
    std::uint64_t wrTileSize = 0;
    std::uint64_t rdPerBlock = 0;
    std::uint64_t wrPerBlock = 0;
    std::uint32_t repeats = 1;
    bool blockOffsetEn = true;
    std::uint64_t instrOffset = 0;
    bool strideBackwardEn = false;
    std::uint64_t strideBackwardUnit = 0;
    std::uint64_t srcD = 0;
    std::uint32_t cutType = 1;
    std::uint32_t kCutSize = 1;
    std::uint32_t computeDivision = 8;
    std::uint32_t blockPerGroup = 1;
    std::uint32_t shiftBlock = 0;

    static std::uint64_t ceilDiv(std::uint64_t x, std::uint64_t y) { return (x + y - 1) / y; }
    std::uint64_t mTiles() const { return ceilDiv(M, tm); }
    std::uint64_t nTiles() const { return ceilDiv(N, tn); }
    std::uint64_t kTiles() const { return ceilDiv(K, tk); }
    std::uint64_t outTiles() const { return mTiles() * nTiles(); }
    std::uint32_t outBytes() const { return out == OutMode::AtomicF32 ? 4 : dtypeBytes(cdtype); }
    // Bytes the whole task reads and writes.
    std::uint64_t readBytes() const {
        if (kind == TaskKind::MicroBench)
            return static_cast<std::uint64_t>(blockDim) * rdPerBlock * repeats;
        return (nTiles() * M * K + mTiles() * K * N) * dtypeBytes(dtype);
    }
    std::uint64_t writeBytes() const {
        if (kind == TaskKind::MicroBench)
            return static_cast<std::uint64_t>(blockDim) * wrPerBlock * repeats;
        return M * N * outBytes();
    }
};

struct BlockDispatch {
    std::uint32_t taskId = 0;
    std::uint32_t blockId = 0;
    std::uint32_t blockDim = 1;
    const TaskDesc *task = nullptr;
};

struct BlockEnd {
    std::uint32_t taskId = 0;
    std::uint32_t blockId = 0;
    std::uint32_t coreId = 0;
    fabric::Tick endTick = 0;
};

// Counters every core model reports. Summed over cores by the driver.
struct CoreCounters {
    std::int64_t blocksStarted = 0, blocksCompleted = 0, kSteps = 0, tilesCompleted = 0;
    std::int64_t readsIssued = 0, readsCompleted = 0, writesIssued = 0, writesCompleted = 0;
    std::int64_t atomicsIssued = 0, atomicsCompleted = 0, partialRequests = 0;
    std::int64_t bytesRead = 0, bytesWritten = 0;
    std::int64_t cubeBusyCycles = 0, mte1BusyCycles = 0, vecBusyCycles = 0, mte3BusyCycles = 0;
    std::int64_t throttleStalls = 0, cbusyWindowUpdates = 0;
    std::int64_t maxReadOstd64B = 0, maxStoreBuffer = 0;
    std::int64_t maxReadInFlight = 0, maxWriteInFlight = 0;
    std::int64_t requestsPort0 = 0, requestsPort1 = 0;
    fabric::Accum readLatencyNs, writeLatencyNs, blockCycles;
    std::map<std::int64_t, std::int64_t> cbusyHist;

    void merge(const CoreCounters &o) {
        auto acc = [](fabric::Accum &a, const fabric::Accum &b) {
            if (!b.n) return;
            a.n += b.n;
            a.sum += b.sum;
            if (b.min < a.min) a.min = b.min;
            if (b.max > a.max) a.max = b.max;
        };
        blocksStarted += o.blocksStarted;
        blocksCompleted += o.blocksCompleted;
        kSteps += o.kSteps;
        tilesCompleted += o.tilesCompleted;
        readsIssued += o.readsIssued;
        readsCompleted += o.readsCompleted;
        writesIssued += o.writesIssued;
        writesCompleted += o.writesCompleted;
        atomicsIssued += o.atomicsIssued;
        atomicsCompleted += o.atomicsCompleted;
        partialRequests += o.partialRequests;
        bytesRead += o.bytesRead;
        bytesWritten += o.bytesWritten;
        cubeBusyCycles += o.cubeBusyCycles;
        mte1BusyCycles += o.mte1BusyCycles;
        vecBusyCycles += o.vecBusyCycles;
        mte3BusyCycles += o.mte3BusyCycles;
        throttleStalls += o.throttleStalls;
        cbusyWindowUpdates += o.cbusyWindowUpdates;
        if (o.maxReadOstd64B > maxReadOstd64B) maxReadOstd64B = o.maxReadOstd64B;
        if (o.maxStoreBuffer > maxStoreBuffer) maxStoreBuffer = o.maxStoreBuffer;
        if (o.maxReadInFlight > maxReadInFlight) maxReadInFlight = o.maxReadInFlight;
        if (o.maxWriteInFlight > maxWriteInFlight) maxWriteInFlight = o.maxWriteInFlight;
        requestsPort0 += o.requestsPort0;
        requestsPort1 += o.requestsPort1;
        acc(readLatencyNs, o.readLatencyNs);
        acc(writeLatencyNs, o.writeLatencyNs);
        acc(blockCycles, o.blockCycles);
        for (const auto &kv : o.cbusyHist) cbusyHist[kv.first] += kv.second;
    }

    void write(fabric::Stats &s, const std::string &p) const {
        auto d = [](std::int64_t v) { return static_cast<double>(v); };
        s.set(p + "blocksStarted", d(blocksStarted));
        s.set(p + "blocksCompleted", d(blocksCompleted));
        s.set(p + "kSteps", d(kSteps));
        s.set(p + "tilesCompleted", d(tilesCompleted));
        s.set(p + "readsIssued", d(readsIssued));
        s.set(p + "readsCompleted", d(readsCompleted));
        s.set(p + "writesIssued", d(writesIssued));
        s.set(p + "writesCompleted", d(writesCompleted));
        s.set(p + "atomicsIssued", d(atomicsIssued));
        s.set(p + "atomicsCompleted", d(atomicsCompleted));
        s.set(p + "partialRequests", d(partialRequests));
        s.set(p + "bytesRead", d(bytesRead));
        s.set(p + "bytesWritten", d(bytesWritten));
        s.set(p + "cubeBusyCycles", d(cubeBusyCycles));
        s.set(p + "mte1BusyCycles", d(mte1BusyCycles));
        s.set(p + "vecBusyCycles", d(vecBusyCycles));
        s.set(p + "mte3BusyCycles", d(mte3BusyCycles));
        s.set(p + "throttleStalls", d(throttleStalls));
        s.set(p + "cbusyWindowUpdates", d(cbusyWindowUpdates));
        s.set(p + "maxReadOstd64B", d(maxReadOstd64B));
        s.set(p + "maxStoreBuffer", d(maxStoreBuffer));
        s.set(p + "maxReadInFlight", d(maxReadInFlight));
        s.set(p + "maxWriteInFlight", d(maxWriteInFlight));
        s.set(p + "requestsPort0", d(requestsPort0));
        s.set(p + "requestsPort1", d(requestsPort1));
        s.accum(p + "CoreReadLatencyNs", readLatencyNs);
        s.accum(p + "CoreWriteLatencyNs", writeLatencyNs);
        s.accum(p + "BlockCycles", blockCycles);
        s.histogram(p + "coreCbusyHistogram", cbusyHist);
    }
};

// Diagnostic statistics for srcfc_dfw (only written when dfw=on).
struct DfwCoreStats {
    std::uint64_t markFlips = 0;
    std::uint64_t l15Timeouts = 0;
    std::uint64_t mispredict = 0;
    std::uint64_t l15Issues = 0;
    std::uint64_t rdBorrowIssues = 0;
    std::uint64_t wrBorrowIssues = 0;
    std::uint64_t poolMismatch = 0;
    std::uint64_t txnResidual = 0;
    std::uint64_t closedLinkCycles = 0;
    std::uint64_t residual = 0;
    std::uint64_t wqMax = 0;
    double firstBusyNs = 0.0;
    // Gap, in requester cycles, between consecutive issues from this core. Buckets are
    // 0, 1, 2, 3, 4-7, 8-15, 16-31, 32 and up. Diagnostic only: it changes no decision.
    std::uint64_t issueGapHist[8] = {};
    // Consecutive issues of the same direction versus a turn from read to write or back.
    // Diagnostic: it changes no decision.
    std::uint64_t issueRun = 0, issueTurn = 0;
    // Lock credits (v4): times a read / a write was held by the lock-credit test.
    std::uint64_t lkRdBlocks = 0, lkWrBlocks = 0;

    void merge(const DfwCoreStats &o) {
        lkRdBlocks += o.lkRdBlocks;
        lkWrBlocks += o.lkWrBlocks;
        markFlips += o.markFlips;
        l15Timeouts += o.l15Timeouts;
        mispredict += o.mispredict;
        l15Issues += o.l15Issues;
        rdBorrowIssues += o.rdBorrowIssues;
        wrBorrowIssues += o.wrBorrowIssues;
        poolMismatch += o.poolMismatch;
        txnResidual += o.txnResidual;
        closedLinkCycles += o.closedLinkCycles;
        residual += o.residual;
        if (o.wqMax > wqMax) wqMax = o.wqMax;
        if (o.firstBusyNs > 0.0 && (firstBusyNs == 0.0 || o.firstBusyNs < firstBusyNs))
            firstBusyNs = o.firstBusyNs;
        for (int i = 0; i < 8; ++i) issueGapHist[i] += o.issueGapHist[i];
        issueRun += o.issueRun;
        issueTurn += o.issueTurn;
    }

    void write(fabric::Stats &s) const {
        auto d = [](std::uint64_t v) { return static_cast<double>(v); };
        s.set("dfwMarkFlips", d(markFlips));
        s.set("dfwL15Timeouts", d(l15Timeouts));
        s.set("dfwMispredict", d(mispredict));
        s.set("dfwL15Issues", d(l15Issues));
        s.set("dfwRdBorrowIssues", d(rdBorrowIssues));
        s.set("dfwWrBorrowIssues", d(wrBorrowIssues));
        s.set("dfwPoolMismatch", d(poolMismatch));
        s.set("dfwTxnResidual", d(txnResidual));
        s.set("dfwClosedLinkCycles", d(closedLinkCycles));
        s.set("dfwResidual", d(residual));
        s.set("dfwWqMax", d(wqMax));
        s.set("dfwFirstBusyNs", firstBusyNs);
        for (int i = 0; i < 8; ++i) s.set("dfwIssueGap" + std::to_string(i), d(issueGapHist[i]));
        s.set("dfwLkRdBlocks", d(lkRdBlocks));
        s.set("dfwLkWrBlocks", d(lkWrBlocks));
    }
};

class ICoreNode {
  public:
    using LinkGroupFn = std::function<std::uint32_t(std::uint64_t addr)>;
    virtual ~ICoreNode() = default;
    virtual std::uint32_t coreId() const = 0;
    // True while fewer than task_ostd_num blocks are queued or running.
    virtual bool canKickstart() const = 0;
    // Queue a block. Must not run it synchronously (callers may be inside a
    // fabric delivery or inside the block-end handler).
    virtual void kickstart(const BlockDispatch &b) = 0;
    // Called once per finished block, after its last write completed.
    virtual void setBlockEndHandler(std::function<void(const BlockEnd &)> h) = 0;
    virtual const CoreCounters &counters() const = 0;
    virtual void resetCounters() {}
    virtual void collectStats(fabric::Stats &s, const std::string &prefix) const { counters().write(s, prefix); }
    virtual void configureDfw(const srcfc_dfw::Params &, LinkGroupFn, std::uint32_t = 0, LinkGroupFn = {}) {}
    virtual DfwCoreStats dfwStats() const { return {}; }
};

// Creates core `coreId`. The returned endpoint must be bound to exactly the
// two NoC ports of that core before the simulation starts. `*out` receives
// the ICoreNode view of the same object. Throws std::runtime_error on invalid
// parameters.
std::unique_ptr<fabric::Endpoint> createCoreNode(const CoreParams &params, std::uint32_t coreId,
                                                 const AddressMap &addrMap, ICoreNode **out);

} // namespace coresim

#endif
