// Unit and closed-loop integration tests for the 17 DV200 microbench cases
// specified in docs/external_impl/tc_spec.md (0.10 & Appendix C) on 12top_2bot.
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

std::shared_ptr<const ring::MultiDieTopology> dv20012TopTopo() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    return t;
}

CoreRunResult runDv20012Top(const std::string &extraSpec, const std::string &workloadText) {
    const std::string mem = MEMSIM_DATA_DIR;
    const std::string core = CORESIM_DATA_DIR;
    const std::string specStr = "workload=inline corecfg=" + core +
                                "/dv200_12top_aicore.cfg mem=ha haExclude=0x254,0x255 haProxy=off hacfg=" + mem +
                                "/dv200_12top_hha.cfg l2cfg=" + mem + "/dv200_12top_l2buffer.cfg hbmcfg=" + mem +
                                "/dv200_12top_hbm.cfg coc=on coccfg=" + mem + "/dv200_12top_coc.cfg intlv=daw dawcfg=" +
                                mem + "/dv200_12top_daw.cfg " + extraSpec;
    auto spec = CoreWorkloadSpec::parse(specStr);
    ring::MultiRingFabric fab(dv20012TopTopo(), ring::Mechanisms());
    return runCoreWorkload(fab, spec, coresim::TaskTable::parse(workloadText), spec.coreParams(), "", "mb12top");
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
    CHECK_THROWS(TaskTable::parse(
        "microbench kernel=nz a=0x90c0000000 c=0x90d0000000 req=256 stride=512 rd_tile=512 wr_tile=512 rd=512 wr=512 "
        "block_per_group=0"));
    // Warmup must precede measured tasks
    CHECK_THROWS(TaskTable::parse(
        "microbench id=0 warmup=0 kernel=nz a=0x90c0000000 c=0x90d0000000 req=256 stride=512 rd_tile=512 wr_tile=512 "
        "rd=512 wr=512\n"
        "microbench id=1 warmup=1 kernel=nz a=0x90c0000000 c=0x90d0000000 req=256 stride=512 rd_tile=512 wr_tile=512 "
        "rd=512 wr=512\n"));
}

TEST(microbench_daw_msd_window_base) {
    // Legacy single-window DAW with msd_window_base override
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

    // 12top_2bot 3-window DAW with 188 active HHAs covers all microbench tensor ranges [0x90c0000000, 0x92a0000000)
    const auto p12 = memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg");
    const memsim::Interleaver intlv12(p12, 188);
    for (std::uint64_t pa :
         {0x90c0000000ULL, 0x90cffd4780ULL, 0x90d9d70000ULL, 0x9137ffff00ULL, 0x91b0000000ULL, 0x929fffff00ULL}) {
        const auto d = intlv12.daw(pa);
        CHECK(d.haId >= 0 && d.haId < 188);
    }
}

TEST(microbench_all_17_stimuli_match_spec) {
    // Appendix C.1 (17 self tasks) & C.2 (11 warmup tasks) exact verification.
    struct Expect {
        const char *name;
        bool hasWarmup;
        std::uint32_t reqSize;
        std::uint64_t rdReqsPerBlkRound;
        std::uint64_t wrReqsPerBlkRound;
        std::uint32_t repeats;
        std::uint64_t selfRdBytes;
        std::uint64_t selfWrBytes;
        std::uint64_t b1Offset;      // expected (block 1 first addr - block 0 first addr)
        std::uint64_t warmRdBytes;   // 0 if no warmup or write-only warmup
        std::uint64_t warmWrBytes;   // 0 if no warmup or read-only warmup
        bool warmSameAddrSet;        // true if warmup and self touch identical addresses
    };
    const std::vector<Expect> cases = {
        {"af01", false, 256, 3528, 3528, 1, 108380160ULL, 108380160ULL, 1806336ULL, 0, 0, false},
        {"af02", false, 128, 6944, 6944, 1, 106659840ULL, 106659840ULL, 3555328ULL, 0, 0, false},
        {"af03", false, 64, 13888, 13888, 1, 106659840ULL, 106659840ULL, 7110656ULL, 0, 0, false},
        {"g01", true, 256, 2016, 2016, 4, 247726080ULL, 247726080ULL, 1032192ULL, 61931520ULL, 61931520ULL, true},
        {"g02", true, 128, 3968, 3968, 4, 243793920ULL, 243793920ULL, 2031616ULL, 60948480ULL, 60948480ULL, true},
        {"bl00", true, 512, 384, 0, 10, 235929600ULL, 0, 262144ULL, 23592960ULL, 0, true},
        {"bl01", true, 256, 768, 0, 10, 235929600ULL, 0, 196608ULL, 23592960ULL, 0, true},
        {"bl04", true, 64, 3072, 0, 10, 235929600ULL, 0, 2097152ULL, 23592960ULL, 0, true},
        {"b02", true, 256, 768, 0, 10, 235929600ULL, 0, 524288ULL, 23592960ULL, 0, true},
        {"b03", true, 128, 1536, 0, 10, 235929600ULL, 0, 1048576ULL, 23592960ULL, 0, true},
        {"o05", true, 256, 3072, 0, 4, 377487360ULL, 0, 786432ULL, 94371840ULL, 0, true},
        {"m11", true, 128, 2048, 0, 8, 251658240ULL, 0, 256ULL, 31457280ULL, 0, true},
        {"ll17", false, 128, 14336, 0, 1, 220200960ULL, 0, 1792ULL, 0, 0, false},
        {"d07", false, 256, 0, 6144, 1, 0, 188743680ULL, 1572864ULL, 0, 0, false},
        {"d08", false, 256, 0, 6144, 1, 0, 188743680ULL, 1572864ULL, 0, 0, false},
        {"e06", true, 256, 0, 4096, 1, 0, 125829120ULL, 16777216ULL, 0, 251658240ULL, false},
        {"e07", true, 128, 0, 4096, 1, 0, 62914560ULL, 16777216ULL, 0, 125829120ULL, false},
    };

    const auto coreCfg =
        coresim::CoreConfig::from(coresim::CoreParams::load(std::string(CORESIM_DATA_DIR) + "/dv200_12top_aicore.cfg"));
    const auto dawParams = memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg");
    const memsim::Interleaver intlv(dawParams, 188);

    const std::string dir = std::string(CORESIM_DATA_DIR) + "/workloads/microbench/";
    for (const Expect &ex : cases) {
        const auto table = coresim::TaskTable::load(dir + ex.name + ".cfg");
        CHECK_EQ(table.hasWarmup(), ex.hasWarmup);
        CHECK_EQ(table.tasks.size(), ex.hasWarmup ? std::size_t(2) : std::size_t(1));
        CHECK_EQ(table.measuredReadBytes(), ex.selfRdBytes);
        CHECK_EQ(table.measuredWriteBytes(), ex.selfWrBytes);

        const coresim::TaskDesc &self = table.tasks.back();
        CHECK(!self.warmup);
        CHECK_EQ(self.blockDim, 120u);
        CHECK_EQ(self.repeats, ex.repeats);

        std::uint64_t totalRdOps = 0, totalWrOps = 0;
        std::uint64_t totalRdBytes = 0, totalWrBytes = 0;
        std::uint64_t b0First = 0, b1First = 0;
        std::uint64_t minAddr = std::numeric_limits<std::uint64_t>::max();
        std::uint64_t maxEnd = 0;

        for (std::uint32_t b = 0; b < self.blockDim; b++) {
            const auto plan = coresim::planBlock(self, b, coreCfg);
            totalRdBytes += plan.readBytes;
            totalWrBytes += plan.writeBytes;

            const std::uint64_t firstAddr =
                !plan.ksteps.empty() ? plan.ksteps.front().mbAddr : plan.tiles.front().mbAddr;
            if (b == 0) b0First = firstAddr;
            if (b == 1) b1First = firstAddr;

            // Verify repeats invariance on block 0: every repeat emits the exact same tile start addresses.
            if (b == 0 && self.repeats > 1) {
                if (!plan.ksteps.empty()) {
                    const std::size_t perRound = plan.ksteps.size() / self.repeats;
                    CHECK_EQ(plan.ksteps.size(), perRound * self.repeats);
                    for (std::uint32_t r = 1; r < self.repeats; r++) {
                        for (std::size_t i = 0; i < perRound; i++) {
                            CHECK_EQ(plan.ksteps[r * perRound + i].mbAddr, plan.ksteps[i].mbAddr);
                        }
                    }
                } else {
                    const std::size_t perRound = plan.tiles.size() / self.repeats;
                    CHECK_EQ(plan.tiles.size(), perRound * self.repeats);
                    for (std::uint32_t r = 1; r < self.repeats; r++) {
                        for (std::size_t i = 0; i < perRound; i++) {
                            CHECK_EQ(plan.tiles[r * perRound + i].mbAddr, plan.tiles[i].mbAddr);
                        }
                    }
                }
            }

            std::uint64_t blkRdOps = 0, blkWrOps = 0;
            const bool inspectOps = (b == 0 || b == 1 || b == 59 || b == 119);
            for (std::size_t k = 0; k < plan.ksteps.size(); k++) {
                const auto &ks = plan.ksteps[k];
                blkRdOps += ks.mbBursts;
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
                blkWrOps += ot.mbBursts;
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
            CHECK_EQ(blkRdOps, ex.rdReqsPerBlkRound * ex.repeats);
            CHECK_EQ(blkWrOps, ex.wrReqsPerBlkRound * ex.repeats);
            totalRdOps += blkRdOps;
            totalWrOps += blkWrOps;
        }
        CHECK_EQ(b1First - b0First, ex.b1Offset);
        CHECK_EQ(totalRdBytes, ex.selfRdBytes);
        CHECK_EQ(totalWrBytes, ex.selfWrBytes);
        CHECK_EQ(totalRdOps, ex.selfRdBytes / ex.reqSize);
        CHECK_EQ(totalWrOps, ex.selfWrBytes / ex.reqSize);
        CHECK(minAddr >= 0x90c0000000ULL);
        (void)intlv.daw(minAddr);
        (void)intlv.daw(maxEnd - ex.reqSize);

        // Check warmup task if present (Appendix C.2)
        if (ex.hasWarmup) {
            const coresim::TaskDesc &warm = table.tasks.front();
            CHECK(warm.warmup);
            CHECK_EQ(warm.readBytes(), ex.warmRdBytes);
            CHECK_EQ(warm.writeBytes(), ex.warmWrBytes);
            for (std::uint32_t b : {0u, 1u, 59u, 119u}) {
                const auto wp = coresim::planBlock(warm, b, coreCfg);
                const auto sp = coresim::planBlock(self, b, coreCfg);
                if (ex.warmSameAddrSet) {
                    if (!wp.ksteps.empty()) {
                        for (std::size_t k = 0; k < wp.ksteps.size(); k++)
                            CHECK_EQ(wp.ksteps[k].mbAddr, sp.ksteps[k].mbAddr);
                    }
                    for (std::size_t t = 0; t < wp.tiles.size(); t++) {
                        if (wp.tiles[t].mbBursts > 0) CHECK_EQ(wp.tiles[t].mbAddr, sp.tiles[t].mbAddr);
                    }
                } else {
                    // e06/e07 warmup writes at 0x91b0000000, disjoint from self at 0x90c0000000
                    CHECK(wp.tiles.front().mbAddr >= 0x91b0000000ULL);
                    (void)intlv.daw(wp.tiles.front().mbAddr);
                    const auto &last = wp.tiles.back();
                    (void)intlv.daw(last.mbAddr + static_cast<std::uint64_t>(last.mbBursts - 1) * last.mbStride);
                }
            }
        }
    }

    // Exact per-generator address-layout assertions from tc_spec.md 0.10.4 - 0.10.6:
    // 1. d08 (v310): lb outer (0..15, step 256), lf inner (0..11, step 0x20000), blk_off = 1572864
    {
        const auto d08 = coresim::TaskTable::load(dir + "d08.cfg").tasks.back();
        const auto p0 = coresim::planBlock(d08, 0, coreCfg);
        CHECK_EQ(p0.tiles.size(), std::size_t(192));
        for (std::size_t lb = 0; lb < 16; lb++) {
            for (std::size_t lf = 0; lf < 12; lf++) {
                CHECK_EQ(p0.tiles[lb * 12 + lf].mbAddr, 0x90c0000000ULL + lb * 256ULL + lf * 0x20000ULL);
            }
        }
        const auto p119 = coresim::planBlock(d08, 119, coreCfg);
        CHECK_EQ(p119.tiles.front().mbAddr, 0x90c0000000ULL + 119ULL * 1572864ULL);
    }

    // 2. e06 / e07 warmup (v310): block_offset_en is a no-op with block_per_group=1;
    //    footprint = fwd * ioff = 32 MiB/block, 120 blocks span [0x91b0000000, 0x92a0000000).
    for (const char *name : {"e06", "e07"}) {
        const auto warm = coresim::TaskTable::load(dir + name + ".cfg").tasks.front();
        const std::uint64_t expectedFootprint = 33554432ULL; // 32 MiB
        for (std::uint32_t b : {0u, 1u, 59u, 119u}) {
            const auto plan = coresim::planBlock(warm, b, coreCfg);
            CHECK_EQ(plan.tiles.front().mbAddr, 0x91b0000000ULL + static_cast<std::uint64_t>(b) * expectedFootprint);
        }
        const auto lastPlan = coresim::planBlock(warm, 119, coreCfg);
        const auto &lastTile = lastPlan.tiles.back();
        const std::uint64_t hi =
            lastTile.mbAddr + static_cast<std::uint64_t>(lastTile.mbBursts - 1) * lastTile.mbStride + lastTile.mbSize;
        CHECK(hi <= 0x92a0000000ULL);
        CHECK(hi > 0x92a0000000ULL - 4096ULL);
    }

    // 3. m11 (nz_v2): b=0,1 share [0, 524288) (blk_off = 0, 256); b=2,3 share [524288, 1048576);
    //    all 120 blocks span exact 30 MiB [0x90c0000000, 0x90c1e00000).
    {
        const auto m11 = coresim::TaskTable::load(dir + "m11.cfg").tasks.back();
        const auto p0 = coresim::planBlock(m11, 0, coreCfg);
        const auto p1 = coresim::planBlock(m11, 1, coreCfg);
        const auto p2 = coresim::planBlock(m11, 2, coreCfg);
        const auto p119 = coresim::planBlock(m11, 119, coreCfg);
        CHECK_EQ(p0.ksteps[0].mbAddr, 0x90c0000000ULL);
        CHECK_EQ(p0.ksteps[1].mbAddr, 0x90c0000000ULL + 128ULL);
        CHECK_EQ(p1.ksteps[0].mbAddr, 0x90c0000000ULL + 256ULL);
        CHECK_EQ(p1.ksteps[1].mbAddr, 0x90c0000000ULL + 384ULL);
        CHECK_EQ(p2.ksteps[0].mbAddr, 0x90c0000000ULL + 524288ULL);
        CHECK_EQ(p119.ksteps[0].mbAddr, 0x90c0000000ULL + 59ULL * 524288ULL + 256ULL);
        const auto &ks = p119.ksteps[1];
        CHECK_EQ(ks.mbAddr + static_cast<std::uint64_t>(ks.mbBursts - 1) * ks.mbStride + ks.mbSize, 0x90c1e00000ULL);
    }

    // 4. ll17 (nz_v2): blk_off = 1792*b, 14 tiles x 1024 bursts stride 262144;
    //    all 120 blocks overlap in a single 256 MiB window [0x90c0000000, 0x90d0000000).
    {
        const auto ll17 = coresim::TaskTable::load(dir + "ll17.cfg").tasks.back();
        const auto p0 = coresim::planBlock(ll17, 0, coreCfg);
        const auto p1 = coresim::planBlock(ll17, 1, coreCfg);
        const auto p119 = coresim::planBlock(ll17, 119, coreCfg);
        CHECK_EQ(p0.ksteps.size(), std::size_t(14));
        CHECK_EQ(p0.ksteps[0].mbAddr, 0x90c0000000ULL);
        CHECK_EQ(p0.ksteps[13].mbAddr, 0x90c0000000ULL + 13ULL * 128ULL);
        CHECK_EQ(p1.ksteps[0].mbAddr, 0x90c0000000ULL + 1792ULL);
        CHECK_EQ(p119.ksteps[0].mbAddr, 0x90c0000000ULL + 119ULL * 1792ULL);
        const auto &ks = p119.ksteps[13];
        const std::uint64_t hi = ks.mbAddr + static_cast<std::uint64_t>(ks.mbBursts - 1) * ks.mbStride + ks.mbSize;
        CHECK_EQ(hi, 0x90c0000000ULL + 119ULL * 1792ULL + 13ULL * 128ULL + 1023ULL * 262144ULL + 128ULL);
        CHECK(hi < 0x90d0000000ULL);
    }

    // 5. o05 (ndnz_v3): blk_off = b * 786432, 24 tiles (12 row-groups x 2 col-halves of 256B in 512B rows);
    //    120 contiguous blocks cover exact 90 MiB [0x90c0000000, 0x90c5a00000).
    {
        const auto o05 = coresim::TaskTable::load(dir + "o05.cfg").tasks.back();
        const auto p0 = coresim::planBlock(o05, 0, coreCfg);
        const auto p1 = coresim::planBlock(o05, 1, coreCfg);
        const auto p119 = coresim::planBlock(o05, 119, coreCfg);
        CHECK_EQ(p0.ksteps[0].mbAddr, 0x90c0000000ULL);
        CHECK_EQ(p0.ksteps[1].mbAddr, 0x90c0000000ULL + 256ULL);
        CHECK_EQ(p0.ksteps[2].mbAddr, 0x90c0000000ULL + 65536ULL);
        CHECK_EQ(p0.ksteps[3].mbAddr, 0x90c0000000ULL + 65536ULL + 256ULL);
        CHECK_EQ(p1.ksteps[0].mbAddr, 0x90c0000000ULL + 786432ULL);
        const auto &ks = p119.ksteps[23];
        CHECK_EQ(ks.mbAddr + static_cast<std::uint64_t>(ks.mbBursts - 1) * ks.mbStride + ks.mbSize, 0x90c5a00000ULL);
    }
}

TEST(microbench_coc_l15_always_hit) {
    // p_tag_enable=1 alone must still fail; with p_tag_always_hit=1 it succeeds.
    CHECK_THROWS(memsim::CocConfig::from(memsim::MemParams::parse("p_tag_enable=1")));
    const auto cfg = memsim::CocConfig::from(memsim::MemParams::parse("p_tag_enable=1 p_tag_always_hit=1 p_cache_rd_lat=9"));
    CHECK(cfg.tagEnable);
    CHECK(cfg.tagAlwaysHit);
    CHECK_EQ(cfg.cacheRdLat, 9);

    const std::string wl =
        "microbench id=0 warmup=1 kernel=aic_access a=0x90c0000000 c=0x90c1e00000 req=512 stride=4096 "
        "rd_tile=4096 rd=8192 wr=0 instr_offset=0x8000 loop=1 block_dim=120 block_offset=0 "
        "stride_backward=1 stride_backward_unit=512\n"
        "microbench id=1 warmup=0 kernel=aic_access a=0x90c0000000 c=0x90c1e00000 req=512 stride=4096 "
        "rd_tile=4096 rd=8192 wr=0 instr_offset=0x8000 loop=2 block_dim=120 block_offset=0 "
        "stride_backward=1 stride_backward_unit=512\n";

    auto hit = runDv20012Top("cores=120 coc.p_tag_enable=1 coc.p_tag_always_hit=1 coc.p_cache_rd_lat=9", wl);
    auto off = runDv20012Top("cores=120", wl);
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
    std::cout << "   12top COC L1.5 always-hit: " << hit.stats.get("simulatedNs") << " ns vs L2-hit: "
              << off.stats.get("simulatedNs") << " ns" << std::endl;
}

TEST(microbench_closed_loop_all_families_and_warmup) {
    // All 4 microbench families executed closed-loop on full 12top_2bot (120 AIC cores, 96 COC, 188 HHA, 28 SLLC).
    // 1. Family 1 (nz): cold af01-shaped vs warmup+self g01-shaped
    const std::string nzCold =
        "microbench id=0 kernel=nz a=0x90c0000000 c=0x90d9d70000 req=256 stride=512 rd_tile=2048 wr_tile=2048 "
        "rd=4096 wr=4096 loop=1 block_dim=120 block_offset=1 compute_div=8\n";
    const std::string nzWarm =
        "microbench id=0 warmup=1 kernel=nz a=0x90c0000000 c=0x90cec40000 req=256 stride=512 rd_tile=2048 wr_tile=2048 "
        "rd=4096 wr=4096 loop=1 block_dim=120 block_offset=1 compute_div=8\n"
        "microbench id=1 warmup=0 kernel=nz a=0x90c0000000 c=0x90cec40000 req=256 stride=512 rd_tile=2048 wr_tile=2048 "
        "rd=4096 wr=4096 loop=2 block_dim=120 block_offset=1 compute_div=8\n";
    auto rNzCold = runDv20012Top("cores=120", nzCold);
    auto rNzWarm = runDv20012Top("cores=120", nzWarm);
    CHECK(rNzCold.drained);
    CHECK(rNzWarm.drained);
    CHECK_EQ(rNzCold.stats.get("bytesRead"), rNzCold.stats.get("bytesReadExpected"));
    CHECK_EQ(rNzCold.stats.get("bytesWritten"), rNzCold.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rNzWarm.stats.get("bytesRead"), rNzWarm.stats.get("bytesReadExpected"));
    CHECK_EQ(rNzWarm.stats.get("bytesWritten"), rNzWarm.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rNzWarm.stats.get("blocksCompleted"), 120.0); // only measured blocks counted
    CHECK(rNzWarm.stats.get("warmupNs") > 0.0);
    CHECK_EQ(rNzCold.stats.get("haTagHit"), 0.0);
    CHECK(rNzWarm.stats.get("haTagHit") > 0.0);
    CHECK_EQ(rNzWarm.stats.get("haTagMiss"), 0.0);
    CHECK(rNzCold.stats.get("sllcTransactions") > 0.0); // cross-bottom-die traffic active on 12top_2bot

    // 2. Family 2 write-only (d08-shaped stride_backward & e06-shaped warmup+self)
    const std::string d08Small =
        "microbench id=0 kernel=aic_access a=0x90c0000000 c=0x90c0000000 req=256 stride=4096 wr_tile=1024 rd=0 wr=4096 "
        "instr_offset=0x4000 loop=1 block_dim=120 block_offset=0 stride_backward=1 stride_backward_unit=256\n";
    const std::string e06Small =
        "microbench id=0 warmup=1 kernel=aic_access a=0x90c0000000 c=0x91b0000000 req=256 stride=4096 wr_tile=1024 "
        "rd=0 wr=4096 instr_offset=0x4000 loop=1 block_dim=120 block_offset=1 stride_backward=0 stride_backward_unit=256\n"
        "microbench id=1 warmup=0 kernel=aic_access a=0x90c0000000 c=0x90c0000000 req=256 stride=4096 wr_tile=1024 "
        "rd=0 wr=2048 instr_offset=0x4000 loop=1 block_dim=120 block_offset=0 stride_backward=0 stride_backward_unit=256\n";
    auto rD08 = runDv20012Top("cores=120", d08Small);
    auto rE06 = runDv20012Top("cores=120", e06Small);
    CHECK(rD08.drained);
    CHECK(rE06.drained);
    CHECK_EQ(rD08.stats.get("bytesRead"), 0.0);
    CHECK_EQ(rD08.stats.get("bytesWritten"), rD08.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rE06.stats.get("bytesRead"), 0.0);
    CHECK_EQ(rE06.stats.get("bytesWritten"), rE06.stats.get("bytesWrittenExpected"));
    CHECK_EQ(rE06.stats.get("blocksCompleted"), 120.0);
    CHECK(rE06.stats.get("warmupNs") > 0.0);

    // 3. Family 3 (nz_v2: m11-shaped warmup+self L2 hit & ll17-shaped cold giant-stride)
    const std::string m11Small =
        "microbench id=0 warmup=1 kernel=nz_v2 a=0x90c0000000 c=0x90c7800000 req=128 src_d=512 rd_tile=2048 rd=4096 "
        "wr=0 cut_type=1 loop=1 block_dim=120\n"
        "microbench id=1 warmup=0 kernel=nz_v2 a=0x90c0000000 c=0x90c7800000 req=128 src_d=512 rd_tile=2048 rd=4096 "
        "wr=0 cut_type=1 loop=2 block_dim=120\n";
    const std::string ll17Small =
        "microbench id=0 kernel=nz_v2 a=0x90c0000000 c=0x90f4800000 req=128 src_d=262144 rd_tile=2048 rd=4096 "
        "wr=0 cut_type=1 loop=1 block_dim=120\n";
    auto rM11 = runDv20012Top("cores=120", m11Small);
    auto rLl17 = runDv20012Top("cores=120", ll17Small);
    CHECK(rM11.drained);
    CHECK(rLl17.drained);
    CHECK_EQ(rM11.stats.get("bytesRead"), rM11.stats.get("bytesReadExpected"));
    CHECK_EQ(rM11.stats.get("bytesWritten"), 0.0);
    CHECK(rM11.stats.get("haTagHit") > 0.0);
    CHECK_EQ(rM11.stats.get("haTagMiss"), 0.0);
    CHECK_EQ(rLl17.stats.get("bytesRead"), rLl17.stats.get("bytesReadExpected"));
    CHECK(rLl17.stats.get("haTagMiss") > 0.0);
    CHECK(rLl17.stats.get("haHbmRdBytes") > 0.0);

    // 4. Family 4 (ndnz_v3: o05-shaped warmup+self L2 hit)
    const std::string o05Small =
        "microbench id=0 warmup=1 kernel=ndnz_v3 a=0x90c0000000 c=0x90c5a00000 req=256 src_d=512 rd_tile=2048 rd=4096 "
        "wr=0 cut_type=1 k_cut=1 loop=1 block_dim=120\n"
        "microbench id=1 warmup=0 kernel=ndnz_v3 a=0x90c0000000 c=0x90c5a00000 req=256 src_d=512 rd_tile=2048 rd=4096 "
        "wr=0 cut_type=1 k_cut=1 loop=2 block_dim=120\n";
    auto rO05 = runDv20012Top("cores=120", o05Small);
    CHECK(rO05.drained);
    CHECK_EQ(rO05.stats.get("bytesRead"), rO05.stats.get("bytesReadExpected"));
    CHECK_EQ(rO05.stats.get("bytesWritten"), 0.0);
    CHECK(rO05.stats.get("haTagHit") > 0.0);
    CHECK_EQ(rO05.stats.get("haTagMiss"), 0.0);
    CHECK_EQ(rO05.stats.get("inFlightAtEnd"), 0.0);
    CHECK_EQ(rO05.stats.get("leakedFlits"), 0.0);
}
