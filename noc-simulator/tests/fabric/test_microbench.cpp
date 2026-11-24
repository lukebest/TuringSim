// Unit and closed-loop integration tests for the 17 DV200 microbench cases
// specified in docs/external_impl/tc_spec.md.
#include "CoreProtocol.h"
#include "coresim/CoreConfig.h"
#include "coresim/Pipeline.h"
#include "coresim/api/TaskTable.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/Interleave.h"
#include "memsim/coc/CocConfig.h"
#include "test_main.h"
#include "test_paths.h"
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace {

std::shared_ptr<const ring::MultiDieTopology> dv200Topo() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    return t;
}

CoreRunResult runDv200(const std::string &extraSpec, const std::string &workloadText) {
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;
    const std::string specStr = "workload=inline corecfg=" + core + "/dv200_aicore.cfg mem=ha hacfg=" + mem +
                                "/dv200_hha.cfg l2cfg=" + mem + "/dv200_l2buffer.cfg hbmcfg=" + mem +
                                "/dv200_hbm.cfg coc=on coccfg=" + mem + "/dv200_coc.cfg intlv=daw dawcfg=" + mem +
                                "/dv200_daw.cfg daw.msd_window_base=0x8000000000 " + extraSpec;
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(dv200Topo(), ring::Mechanisms::none());
    return runCoreWorkload(fab, spec, coresim::TaskTable::parse(workloadText), spec.coreParams(), "", "mb");
}

} // namespace

TEST(microbench_parse_validation) {
    using coresim::TaskTable;
    CHECK_THROWS(TaskTable::parse("microbench kernel=bogus a=0x90c0000000 req=256 rd_tile=256 rd=256"));
    CHECK_THROWS(TaskTable::parse("microbench kernel=nz a=0x90c0000000 req=256 rd=0 wr=0"));
    CHECK_THROWS(TaskTable::parse("microbench kernel=nz a=0x90c0000000 req=256 rd_tile=300 rd=600"));
    CHECK_THROWS(TaskTable::parse(
        "microbench kernel=aic_access a=0x90c0000000 c=0x90c0000000 req=256 rd_tile=256 wr_tile=256 rd=256 wr=256"));
    CHECK_THROWS(TaskTable::parse("microbench kernel=nz_v2 a=0x90c0000000 req=128 rd_tile=1024 rd=2048"));
    // Warmup must precede measured tasks
    CHECK_THROWS(TaskTable::parse(
        "microbench id=0 warmup=0 kernel=nz a=0x90c0000000 c=0x90d0000000 req=256 stride=512 rd_tile=512 wr_tile=512 "
        "rd=512 wr=512\n"
        "microbench id=1 warmup=1 kernel=nz a=0x90c0000000 c=0x90d0000000 req=256 stride=512 rd_tile=512 wr_tile=512 "
        "rd=512 wr=512\n"));
}

TEST(microbench_daw_msd_window_base) {
    auto p = memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_daw.cfg");
    p.set("msd_window_base", "0x8000000000");
    memsim::Interleaver withBase(p, 96);
    auto p0 = memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_daw.cfg");
    memsim::Interleaver noBase(p0, 96);

    for (std::uint64_t pa : {0x90c0000000ULL, 0x90d9d70000ULL, 0x9137ffff00ULL, 0x91b0000000ULL, 0x91beffff00ULL}) {
        const auto d1 = withBase.daw(pa);
        const auto d0 = noBase.daw(pa - 0x8000000000ULL);
        CHECK_EQ(d1.haId, d0.haId);
        CHECK_EQ(d1.haPipId, d0.haPipId);
        CHECK_EQ(d1.cobLocalPipeId, d0.cobLocalPipeId);
        CHECK_EQ(d1.cobLocalBankId, d0.cobLocalBankId);
        CHECK_EQ(withBase.hhaLocal(pa), noBase.hhaLocal(pa - 0x8000000000ULL));
    }
    CHECK_THROWS(withBase.daw(0x0ULL));
    CHECK_THROWS(withBase.daw(0x7fffffff00ULL));
    CHECK_THROWS(withBase.daw(0x8000000000ULL + (1ULL << 37)));
}

TEST(microbench_all_17_stimuli_match_spec) {
    struct Expect {
        const char *name;
        bool hasWarmup;
        std::uint32_t reqSize;
        std::uint64_t rdBytes;
        std::uint64_t wrBytes;
        std::uint64_t maxEndAddr; // upper bound (0 = skip strict bound check, still checks MSD window)
    };
    const std::vector<Expect> cases = {
        {"af01", false, 256, 120ULL * 903168, 120ULL * 903168, 0},
        {"af02", false, 128, 120ULL * 888832, 120ULL * 888832, 0},
        {"af03", false, 64, 120ULL * 888832, 120ULL * 888832, 0},
        {"g01", true, 256, 120ULL * 516096 * 4, 120ULL * 516096 * 4, 0},
        {"g02", true, 128, 120ULL * 507904 * 4, 120ULL * 507904 * 4, 0},
        {"bl00", true, 512, 120ULL * 196608 * 10, 0, 0x90c1e00000ULL},
        {"bl01", true, 256, 120ULL * 196608 * 10, 0, 0x90c1680000ULL},
        {"bl04", true, 64, 120ULL * 196608 * 10, 0, 0x90cf000000ULL},
        {"b02", true, 256, 120ULL * 196608 * 10, 0, 0x90c3c00000ULL},
        {"b03", true, 128, 120ULL * 196608 * 10, 0, 0x90c7800000ULL},
        {"o05", true, 256, 120ULL * 786432 * 4, 0, 0x90c5a00000ULL},
        {"m11", true, 128, 120ULL * 262144 * 8, 0, 0x90c1e00000ULL},
        {"ll17", false, 128, 120ULL * 1835008, 0, 0},
        {"d07", false, 256, 0, 120ULL * 1572864, 0x90cb400000ULL},
        {"d08", false, 256, 0, 120ULL * 1572864, 0x90cb400000ULL},
        {"e06", true, 256, 0, 120ULL * 1048576, 0x9138000000ULL},
        {"e07", true, 128, 0, 120ULL * 524288, 0x9138000000ULL},
    };

    const auto coreCfg =
        coresim::CoreConfig::from(coresim::CoreParams::load(std::string(CORESIM_DATA_DIR) + "/dv200_aicore.cfg"));
    auto dawParams = memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_daw.cfg");
    dawParams.set("msd_window_base", "0x8000000000");
    memsim::Interleaver intlv(dawParams, 96);

    const std::string dir = std::string(CORESIM_DATA_DIR) + "/workloads/microbench/";
    for (const Expect &ex : cases) {
        const auto table = coresim::TaskTable::load(dir + ex.name + ".cfg");
        CHECK_EQ(table.hasWarmup(), ex.hasWarmup);
        CHECK_EQ(table.tasks.size(), ex.hasWarmup ? std::size_t(2) : std::size_t(1));
        CHECK_EQ(table.measuredReadBytes(), ex.rdBytes);
        CHECK_EQ(table.measuredWriteBytes(), ex.wrBytes);

        const coresim::TaskDesc &self = table.tasks.back();
        CHECK(!self.warmup);
        CHECK_EQ(self.blockDim, 120u);

        std::uint64_t totalRdOps = 0, totalWrOps = 0;
        std::uint64_t totalRdBytes = 0, totalWrBytes = 0;
        std::uint64_t minAddr = std::numeric_limits<std::uint64_t>::max();
        std::uint64_t maxEnd = 0;

        for (std::uint32_t b = 0; b < self.blockDim; b++) {
            const auto plan = coresim::planBlock(self, b, coreCfg);
            totalRdBytes += plan.readBytes;
            totalWrBytes += plan.writeBytes;
            // Verify exact MemOp sizes, alignment, and MSD bounds on representative blocks (0, 1, 59, 119)
            // and check descriptor totals on every block.
            const bool inspectOps = (b == 0 || b == 1 || b == 59 || b == 119);
            for (std::size_t k = 0; k < plan.ksteps.size(); k++) {
                const auto &ks = plan.ksteps[k];
                totalRdOps += ks.mbBursts;
                if (ks.mbBursts > 0) {
                    const std::uint64_t first = ks.mbAddr;
                    const std::uint64_t lastEnd =
                        ks.mbAddr + static_cast<std::uint64_t>(ks.mbBursts - 1) * ks.mbStride + ks.mbSize;
                    minAddr = std::min(minAddr, first);
                    maxEnd = std::max(maxEnd, lastEnd);
                    if (inspectOps) {
                        const auto ops = plan.loads(k, coreCfg);
                        CHECK_EQ(ops.size(), std::size_t(ks.mbBursts));
                        CHECK_EQ(ops.front().size, ex.reqSize);
                        CHECK(!ops.front().partial);
                        CHECK_EQ(ops.back().size, ex.reqSize);
                        CHECK(!ops.back().partial);
                        (void)intlv.daw(ops.front().addr);
                        (void)intlv.daw(ops.back().addr);
                    }
                }
            }
            for (std::size_t t = 0; t < plan.tiles.size(); t++) {
                const auto &ot = plan.tiles[t];
                totalWrOps += ot.mbBursts;
                if (ot.mbBursts > 0) {
                    const std::uint64_t first = ot.mbAddr;
                    const std::uint64_t lastEnd =
                        ot.mbAddr + static_cast<std::uint64_t>(ot.mbBursts - 1) * ot.mbStride + ot.mbSize;
                    minAddr = std::min(minAddr, first);
                    maxEnd = std::max(maxEnd, lastEnd);
                    if (inspectOps) {
                        const auto ops = plan.stores(t, coreCfg);
                        CHECK_EQ(ops.size(), std::size_t(ot.mbBursts));
                        CHECK_EQ(ops.front().size, ex.reqSize);
                        CHECK(!ops.front().partial);
                        CHECK_EQ(ops.back().size, ex.reqSize);
                        CHECK(!ops.back().partial);
                        (void)intlv.daw(ops.front().addr);
                        (void)intlv.daw(ops.back().addr);
                    }
                }
            }
        }
        CHECK_EQ(totalRdBytes, ex.rdBytes);
        CHECK_EQ(totalWrBytes, ex.wrBytes);
        CHECK_EQ(totalRdOps, ex.rdBytes / ex.reqSize);
        CHECK_EQ(totalWrOps, ex.wrBytes / ex.reqSize);
        CHECK(minAddr >= 0x90c0000000ULL);
        (void)intlv.daw(minAddr);
        (void)intlv.daw(maxEnd - ex.reqSize);
        if (ex.maxEndAddr > 0) CHECK(maxEnd <= ex.maxEndAddr);
    }

    // Verify e06 and e07 warmup packing produces exact total written bytes (0xf000000 / 0x7800000)
    // across disjoint stride-packed groups at 0x91b0000000 (ceil(120/16)*32MB = 0x10000000, ceil(120/32)*32MB = 0x8000000).
    struct WarmCheck {
        const char *name;
        std::uint64_t bytes;
        std::uint64_t span;
    };
    for (const WarmCheck &wc : std::vector<WarmCheck>{{"e06", 0xf000000ULL, 0x10000000ULL},
                                                      {"e07", 0x7800000ULL, 0x8000000ULL}}) {
        const auto table = coresim::TaskTable::load(dir + wc.name + ".cfg");
        const coresim::TaskDesc &warm = table.tasks.front();
        CHECK(warm.warmup);
        CHECK_EQ(warm.writeBytes(), wc.bytes);
        std::uint64_t lo = std::numeric_limits<std::uint64_t>::max(), hi = 0;
        std::set<std::uint64_t> firstAddrs;
        for (std::uint32_t b = 0; b < warm.blockDim; b++) {
            const auto plan = coresim::planBlock(warm, b, coreCfg);
            firstAddrs.insert(plan.tiles.front().mbAddr);
            for (const auto &ot : plan.tiles) {
                lo = std::min(lo, ot.mbAddr);
                hi = std::max(hi, ot.mbAddr + static_cast<std::uint64_t>(ot.mbBursts - 1) * ot.mbStride + ot.mbSize);
            }
        }
        CHECK_EQ(firstAddrs.size(), std::size_t(120));
        CHECK_EQ(lo, 0x91b0000000ULL);
        CHECK(hi <= 0x91b0000000ULL + wc.span);
        CHECK(hi > 0x91b0000000ULL + wc.span - 0x1000ULL);
    }
}

TEST(microbench_coc_l15_always_hit) {
    // p_tag_enable=1 alone must still fail; with p_tag_always_hit=1 it succeeds.
    CHECK_THROWS(memsim::CocConfig::from(memsim::MemParams::parse("p_tag_enable=1")));
    const auto cfg = memsim::CocConfig::from(memsim::MemParams::parse("p_tag_enable=1 p_tag_always_hit=1"));
    CHECK(cfg.tagEnable);
    CHECK(cfg.tagAlwaysHit);

    const std::string wl =
        "microbench id=0 warmup=1 kernel=aic_access a=0x90c0000000 c=0x90c1e00000 req=512 stride=4096 "
        "rd_tile=4096 rd=8192 wr=0 instr_offset=0x8000 loop=1 block_dim=8 block_offset=0 "
        "stride_backward=1 stride_backward_unit=512\n"
        "microbench id=1 warmup=0 kernel=aic_access a=0x90c0000000 c=0x90c1e00000 req=512 stride=4096 "
        "rd_tile=4096 rd=8192 wr=0 instr_offset=0x8000 loop=4 block_dim=8 block_offset=0 "
        "stride_backward=1 stride_backward_unit=512\n";

    auto hit = runDv200("cores=4 coc.p_tag_enable=1 coc.p_tag_always_hit=1", wl);
    auto off = runDv200("cores=4", wl);
    CHECK(hit.drained);
    CHECK(off.drained);
    CHECK_EQ(hit.stats.get("bytesRead"), hit.stats.get("bytesReadExpected"));
    CHECK_EQ(off.stats.get("bytesRead"), off.stats.get("bytesReadExpected"));
    CHECK_EQ(hit.stats.get("bytesWritten"), 0.0);
    // Always-hit replies directly at COC: zero 3DIO / HA traffic during self
    CHECK_EQ(hit.stats.get("cocTagHit"), hit.stats.get("readsIssued"));
    CHECK_EQ(hit.stats.get("cocReadsOut"), 0.0);
    CHECK_EQ(hit.stats.get("haTagHit"), 0.0);
    CHECK_EQ(hit.stats.get("haTagMiss"), 0.0);
    CHECK_EQ(hit.stats.get("dio3dTransactions"), 0.0);
    // L1.5 off goes through 3DIO to HA/L2 (and hits L2 after warmup)
    CHECK_EQ(off.stats.get("cocTagHit"), 0.0);
    CHECK(off.stats.get("cocReadsOut") > 0.0);
    CHECK(off.stats.get("haTagHit") > 0.0);
    CHECK(off.stats.get("dio3dTransactions") > 0.0);
    CHECK(hit.stats.get("simulatedNs") < off.stats.get("simulatedNs"));
    std::cout << "   COC L1.5 always-hit: " << hit.stats.get("simulatedNs") << " ns vs L2-hit: "
              << off.stats.get("simulatedNs") << " ns" << std::endl;
}

TEST(microbench_closed_loop_all_families_and_warmup) {
    // 1. Family 1 (nz): cold af01-shaped vs warmup+self g01-shaped
    const std::string nzCold =
        "microbench id=0 kernel=nz a=0x90c0000000 c=0x90d9d70000 req=256 stride=512 rd_tile=4096 wr_tile=4096 "
        "rd=8192 wr=8192 loop=1 block_dim=8 block_offset=1 compute_div=8\n";
    const std::string nzWarm =
        "microbench id=0 warmup=1 kernel=nz a=0x90c0000000 c=0x90cec40000 req=256 stride=512 rd_tile=4096 wr_tile=4096 "
        "rd=8192 wr=8192 loop=1 block_dim=8 block_offset=1 compute_div=8\n"
        "microbench id=1 warmup=0 kernel=nz a=0x90c0000000 c=0x90cec40000 req=256 stride=512 rd_tile=4096 wr_tile=4096 "
        "rd=8192 wr=8192 loop=2 block_dim=8 block_offset=1 compute_div=8\n";
    auto rNzCold = runDv200("cores=4", nzCold);
    auto rNzWarm = runDv200("cores=4", nzWarm);
    CHECK(rNzCold.drained);
    CHECK(rNzWarm.drained);
    CHECK_EQ(rNzCold.stats.get("bytesRead"), rNzCold.stats.get("bytesReadExpected"));
    CHECK_EQ(rNzCold.stats.get("bytesWritten"), rNzCold.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rNzWarm.stats.get("bytesRead"), rNzWarm.stats.get("bytesReadExpected"));
    CHECK_EQ(rNzWarm.stats.get("bytesWritten"), rNzWarm.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rNzWarm.stats.get("blocksCompleted"), 8.0); // only measured blocks counted
    CHECK(rNzWarm.stats.get("warmupNs") > 0.0);
    CHECK_EQ(rNzCold.stats.get("haTagHit"), 0.0);
    CHECK(rNzWarm.stats.get("haTagHit") > 0.0);
    CHECK_EQ(rNzWarm.stats.get("haTagMiss"), 0.0);

    // 2. Family 2 write-only (d07-shaped dense & e06-shaped warmup+self)
    const std::string d07Small =
        "microbench id=0 kernel=aic_access a=0x90c0000000 c=0x90c0000000 req=256 stride=256 wr_tile=2048 rd=0 wr=8192 "
        "instr_offset=0x800 loop=1 block_dim=8 block_offset=0 stride_backward=1 stride_backward_unit=256\n";
    const std::string e06Valid =
        "microbench id=0 warmup=1 kernel=aic_access a=0x90c0000000 c=0x91b0000000 req=256 stride=4096 wr_tile=2048 "
        "rd=0 wr=8192 instr_offset=0x8000 loop=1 block_dim=8 block_offset=1 stride_backward=0 stride_backward_unit=256\n"
        "microbench id=1 warmup=0 kernel=aic_access a=0x90c0000000 c=0x90c0000000 req=256 stride=4096 wr_tile=2048 "
        "rd=0 wr=4096 instr_offset=0x8000 loop=1 block_dim=8 block_offset=0 stride_backward=0 stride_backward_unit=256\n";
    auto rD07 = runDv200("cores=4", d07Small);
    auto rE06 = runDv200("cores=4", e06Valid);
    CHECK(rD07.drained);
    CHECK(rE06.drained);
    CHECK_EQ(rD07.stats.get("bytesRead"), 0.0);
    CHECK_EQ(rD07.stats.get("bytesWritten"), rD07.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rE06.stats.get("bytesRead"), 0.0);
    CHECK_EQ(rE06.stats.get("bytesWritten"), rE06.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rE06.stats.get("blocksCompleted"), 8.0);
    CHECK(rE06.stats.get("warmupNs") > 0.0);

    // 3. Family 3 (nz_v2: m11-shaped warmup+self L2 hit & ll17-shaped cold giant-stride HBM)
    const std::string m11Small =
        "microbench id=0 warmup=1 kernel=nz_v2 a=0x90c0000000 c=0x90c7800000 req=128 src_d=512 rd_tile=4096 rd=8192 "
        "wr=0 cut_type=1 loop=1 block_dim=8\n"
        "microbench id=1 warmup=0 kernel=nz_v2 a=0x90c0000000 c=0x90c7800000 req=128 src_d=512 rd_tile=4096 rd=8192 "
        "wr=0 cut_type=1 loop=2 block_dim=8\n";
    const std::string ll17Small =
        "microbench id=0 kernel=nz_v2 a=0x90c0000000 c=0x90f4800000 req=128 src_d=262144 rd_tile=4096 rd=8192 "
        "wr=0 cut_type=1 loop=1 block_dim=8\n";
    auto rM11 = runDv200("cores=4", m11Small);
    auto rLl17 = runDv200("cores=4", ll17Small);
    CHECK(rM11.drained);
    CHECK(rLl17.drained);
    CHECK_EQ(rM11.stats.get("bytesRead"), rM11.stats.get("bytesReadExpected"));
    CHECK_EQ(rM11.stats.get("bytesWritten"), 0.0);
    CHECK(rM11.stats.get("haTagHit") > 0.0);
    CHECK_EQ(rM11.stats.get("haTagMiss"), 0.0);
    CHECK_EQ(rLl17.stats.get("bytesRead"), rLl17.stats.get("bytesReadExpected"));
    CHECK_EQ(rLl17.stats.get("haTagHit"), 0.0);
    CHECK(rLl17.stats.get("haTagMiss") > 0.0);
    CHECK(rLl17.stats.get("haHbmRdBytes") > 0.0);

    // 4. Family 4 (ndnz_v3: o05-shaped warmup+self L2 hit)
    const std::string o05Small =
        "microbench id=0 warmup=1 kernel=ndnz_v3 a=0x90c0000000 c=0x90c5a00000 req=256 src_d=512 rd_tile=4096 rd=8192 "
        "wr=0 cut_type=1 k_cut=1 loop=1 block_dim=8\n"
        "microbench id=1 warmup=0 kernel=ndnz_v3 a=0x90c0000000 c=0x90c5a00000 req=256 src_d=512 rd_tile=4096 rd=8192 "
        "wr=0 cut_type=1 k_cut=1 loop=2 block_dim=8\n";
    auto rO05 = runDv200("cores=4", o05Small);
    CHECK(rO05.drained);
    CHECK_EQ(rO05.stats.get("bytesRead"), rO05.stats.get("bytesReadExpected"));
    CHECK_EQ(rO05.stats.get("bytesWritten"), 0.0);
    CHECK(rO05.stats.get("haTagHit") > 0.0);
    CHECK_EQ(rO05.stats.get("haTagMiss"), 0.0);
    CHECK_EQ(rO05.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(rO05.stats.get("leakedFlits"), 0.0);
}
