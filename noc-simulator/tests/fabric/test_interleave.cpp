// Tests of the shared address interleaver (memory-simulator/interleave,
// docs/external_impl/08_interleaving.md): configuration, hand-computed bit
// vectors of DAW mode 4 / 1, per-512B stability, ID distributions (IntlvPerf),
// the serial DAW -> HHA pipe -> L2 / DRAM bank chain, and the closed loop.
#include "CoreProtocol.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/Interleave.h"
#include "memsim/coc/coalesce/PipeLanes.h"
#include "memsim/hbm/dmc/AddressMap.h"
#include "memsim/interleave/DawModes.h"
#include "memsim/interleave/InterleaveConfig.h"
#include "memsim/l2buffer/l2b/BankMap.h"
#include "test_main.h"
#include "test_paths.h"
#include <random>
#include <set>
#include <sstream>

using memsim::DawResult;
using memsim::InterleaveConfig;
using memsim::Interleaver;
using memsim::IntlvCounters;
using memsim::MemParams;

namespace {

const std::vector<std::vector<int>> kDocRows = {
    {0, 8, 12, 13, 14, 18, 21, 23},          {1, 9, 13, 14, 15, 19, 22},
    {2, 8, 10, 12, 13, 15, 16, 18, 20, 21},  {3, 8, 9, 11, 12, 16, 17, 18, 19, 22, 23},
    {4, 8, 9, 10, 14, 17, 19, 20, 21},       {5, 9, 10, 11, 15, 18, 20, 21, 22},
    {6, 10, 11, 12, 16, 19, 21, 22, 23},     {7, 11, 12, 13, 17, 20, 22, 23},
};

Interleaver dv200(const std::string &extra = "", int hhaNum = 96) { return Interleaver(MemParams::parse(extra), hhaNum); }

std::shared_ptr<const ring::MultiDieTopology> topo() {
    static auto t = ring::MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    return t;
}

CoreRunResult runSpec(const std::string &spec, const std::string &workload) {
    auto s = CoreWorkloadSpec::parse("workload=inline " + spec);
    ring::MultiRingFabric fab(topo(), ring::Mechanisms::none());
    return runCoreWorkload(fab, s, coresim::TaskTable::parse(workload), coresim::CoreParams(), "", "t");
}

const char *kShared = "task M=256 N=256 K=256 tm=128 tn=128 tk=64 a=0 b=0x100000 c=0x200000 block_dim=4";

} // namespace

// ---------------------------------------------------------------- configuration

TEST(intlv_config_defaults_and_shipped_file) {
    const auto d = InterleaveConfig::from(MemParams::parse(""), 96);
    CHECK_EQ(d.mode, 4);
    CHECK_EQ(d.intlvLog, 9);
    CHECK(d.ipolyRows == kDocRows);
    // 96 = 3 x 2^5: nWays 3, 5 symmetric HA bits; sizeLsb = 34 - 2 + 1
    CHECK_EQ(d.nWays, 3);
    CHECK_EQ(d.localHaBits, 5);
    CHECK_EQ(d.dmcBits, 1);
    CHECK_EQ(d.baBits, 4);
    CHECK_EQ(d.sizeLsb, 33);
    const auto f = InterleaveConfig::from(MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_daw.cfg"), 96);
    CHECK(f.ipolyRows == kDocRows);
    CHECK_EQ(f.partitionNum, 16);
    CHECK(f.cobVhSeparate);
    // 188 HHAs of the reference: nWays 47, 2 symmetric bits. ceil(log2 47) = 6
    // window bits go to the mod, so the 8-row matrix (bit 23) needs
    // sizeLsb - 9 >= 24, i.e. msd_size_msb >= 38; 16GB (34) is rejected.
    CHECK_THROWS(InterleaveConfig::from(MemParams::parse(""), 188));
    const auto r = InterleaveConfig::from(MemParams::parse("msd_size_msb=38"), 188);
    CHECK_EQ(r.nWays, 47);
    CHECK_EQ(r.localHaBits, 2);
    CHECK_EQ(r.lowBits(), 24);
}

TEST(intlv_config_errors) {
    CHECK_THROWS(dv200("bogus=1"));
    CHECK_THROWS(dv200("hha_intlv_mode=2"));       // matrix not given by the doc
    CHECK_THROWS(dv200("hha_intlv_mode=1", 100));  // mode 1: 96 or 192 HHAs only
    CHECK_THROWS(dv200("msd_size_msb=20"));         // matrix bit 23 outside the window
    CHECK_THROWS(dv200("ipoly_bit_config_0=1,8"));  // a row starts with its own output bit
    CHECK_THROWS(dv200("ipoly_bit_config_0=0,8,8"));
    CHECK_THROWS(dv200("ipoly_bit_config_9=9,12")); // 10 rows
    CHECK_THROWS(dv200("dmc_per_hha=3"));
    CHECK_EQ(dv200("hha_intlv_hash_opt=43").mode(), 4); // parsed, unused (doc 3.2)
    CHECK_EQ(dv200("hha_intlv_mode=3").mode(), 3);
}

// ---------------------------------------------------------------- bit vectors

TEST(intlv_mode4_bit_vectors) {
    const Interleaver I = dv200();
    // A = 0 -> everything 0
    DawResult d = I.daw(0);
    CHECK_EQ(d.haId, 0);
    CHECK_EQ(d.haPipId, 0);
    // A = 1 (PA 512): only row 0 sees bit 0 -> P = 1, asym 1 % 3 = 1, haId 32 + 1
    d = I.daw(512);
    CHECK_EQ(d.asymId, 1);
    CHECK_EQ(d.haId, 33);
    // A = 1<<8 (PA 1<<17): rows 0, 2, 3, 4 list bit 8 -> P = 0x11D = 285
    //   asym 285 % 3 = 0, local 29, symIdDMC (P>>5)&1 = 0, symIdBA (P>>6)&15 = 4
    //   partition 29 % 16 = 13 -> io 1, cobLocalPipe 0 | 1<<1 = 2, cobLocalBank (4>>2)&1 = 1
    d = I.daw(std::uint64_t(1) << 17);
    CHECK_EQ(d.asymId, 0);
    CHECK_EQ(d.haId, 29);
    CHECK_EQ(d.symIdDMC, 0);
    CHECK_EQ(d.symIdBA, 4);
    CHECK_EQ(d.ioPortId, 1);
    CHECK_EQ(d.cobLocalPipeId, 2);
    CHECK_EQ(d.cobLocalBankId, 1);
    // A = 1<<24 (PA 1<<33): in no row, passes through; 2^24 % 3 = 1 -> haId 32
    d = I.daw(std::uint64_t(1) << 33);
    CHECK_EQ(d.haId, 32);
    // A = 1<<5 (PA 1<<14): no row lists bit 5 except row 5 (identity) -> P = 32
    //   symIdDMC = (32>>5)&1 = 1, local 0, asym 32 % 3 = 2 -> haId 64, haPipId 1
    d = I.daw(std::uint64_t(1) << 14);
    CHECK_EQ(d.haPipId, 1);
    CHECK_EQ(d.haId, 64);
    // Outside the MSD window
    bool threw = false;
    try {
        I.daw(std::uint64_t(1) << 34);
    } catch (const std::out_of_range &) {
        threw = true;
    }
    CHECK(threw);
}

TEST(intlv_mode1_bit_vectors) {
    const Interleaver I = dv200("hha_intlv_mode=1");
    // PA 1<<9: partition bit0 = a9 -> 1; multiWay 0 -> haId 1 * 96 / 32 = 3
    DawResult d = I.daw(std::uint64_t(1) << 9);
    CHECK_EQ(d.haId, 3);
    CHECK_EQ(d.ioPortId, 0);
    // PA 1<<14: partition bit0 = a14 -> 1; multiWay = a14 = 1 -> haId 1 + 3 = 4; 3DIO a14 -> 1
    d = I.daw(std::uint64_t(1) << 14);
    CHECK_EQ(d.haId, 4);
    CHECK_EQ(d.ioPortId, 1);
    // PA 1<<15: haPipId = a15; COC local pipe bit0 = a15
    d = I.daw(std::uint64_t(1) << 15);
    CHECK_EQ(d.haPipId, 1);
    CHECK_EQ(d.cobLocalPipeId & 1, 1);
    // cobLocalBankId = a28
    CHECK_EQ(I.daw(std::uint64_t(1) << 28).cobLocalBankId, 1);
}

TEST(intlv_same_block_same_ids) {
    // doc 5.3: every offset inside a 512B block gets the same IDs (all modes).
    for (const char *m : {"hha_intlv_mode=4", "hha_intlv_mode=1", "hha_intlv_mode=3"}) {
        const Interleaver I = dv200(m);
        std::mt19937_64 rng(7);
        for (int i = 0; i < 2000; i++) {
            const std::uint64_t base = (rng() & ((std::uint64_t(1) << 34) - 1)) & ~std::uint64_t(511);
            const DawResult a = I.daw(base), b = I.daw(base + (rng() % 512));
            CHECK_EQ(a.haId, b.haId);
            CHECK_EQ(a.haPipId, b.haPipId);
            CHECK_EQ(a.cobLocalPipeId, b.cobLocalPipeId);
            CHECK_EQ(a.cobLocalBankId, b.cobLocalBankId);
            CHECK_EQ(I.hhaPipe(base, 2), I.hhaPipe(base + 511, 2));
        }
    }
    // mode 3: reproducible for one seed, different for another
    const Interleaver r1 = dv200("hha_intlv_mode=3"), r2 = dv200("hha_intlv_mode=3"),
                      r3 = dv200("hha_intlv_mode=3 intlv_seed=9");
    int differ = 0;
    for (std::uint64_t a = 0; a < 512 * 1000; a += 512) {
        CHECK_EQ(r1.daw(a).haId, r2.daw(a).haId);
        differ += r1.daw(a).haId != r3.daw(a).haId;
    }
    CHECK(differ > 900);
}

// ---------------------------------------------------------------- distributions

TEST(intlv_distribution) {
    // doc 5.1: haId / haPipId / cobLocalBankId / cobLocalPipeId close to even.
    const Interleaver I = dv200();
    struct Pattern {
        const char *name;
        std::function<std::uint64_t(int)> addr;
    };
    std::mt19937_64 rng(1);
    const std::uint64_t window = std::uint64_t(1) << 34;
    const std::vector<Pattern> pats = {
        {"sequential 512B", [](int i) { return std::uint64_t(i) * 512; }},
        {"random", [&](int) { return rng() % window; }},
        {"stride 96 x 512B", [=](int i) { return (std::uint64_t(i) * 512 * 96) % window; }},
    };
    for (const Pattern &p : pats) {
        IntlvCounters c(I);
        std::vector<std::int64_t> modulo(96, 0);
        for (int i = 0; i < 1000000; i++) {
            const std::uint64_t a = p.addr(i);
            c.record(I.daw(a));
            modulo[(a / 512) % 96]++;
        }
        const auto h = IntlvCounters::balance(c.haId), m = IntlvCounters::balance(modulo);
        std::cout << "   " << p.name << ": DAW haId cv " << h.cv << " imbalance " << h.imbalance << " | modulo cv " << m.cv
                  << " imbalance " << m.imbalance << std::endl;
        CHECK(h.min > 0);
        CHECK(h.cv < 0.05);
        CHECK(IntlvCounters::balance(c.haPipId).cv < 0.05);
        CHECK(IntlvCounters::balance(c.cobLocalBankId).cv < 0.05);
        CHECK(IntlvCounters::balance(c.cobLocalPipeId).cv < 0.05);
        CHECK(IntlvCounters::balance(c.ioPortId).cv < 0.05);
    }
    // The 96-block stride is the case modulo cannot spread (every block on one HA).
    std::vector<std::int64_t> modulo(96, 0);
    for (int i = 0; i < 10000; i++) modulo[(std::uint64_t(i) * 512 * 96 / 512) % 96]++;
    CHECK(IntlvCounters::balance(modulo).cv > 1);
}

TEST(intlv_serial_levels) {
    // DAW then HHA (doc 2.2): the addresses one HA receives still spread over
    // its 2 pipes / DMC channels, its L2Buffer's 8 banks (2 groups x 4,
    // answers 一.1) and the 48 DRAM banks of each channel.
    const Interleaver I = dv200();
    const memsim::l2b::BankMap l2(2, 4, 6, true, 96, 9);
    const memsim::hbm::AddressMap dram(48, 4, 9, 1024, 96 * 2);
    std::vector<std::int64_t> pipe(2, 0), l2bank(8, 0), dbank(48, 0);
    std::mt19937_64 rng(3);
    int n = 0;
    for (std::uint64_t i = 0; n < 40000; i++) {
        const std::uint64_t a = i * 512;
        if (I.daw(a).haId != 7) continue;
        n++;
        const int p = I.hhaPipe(a, 2);
        pipe[static_cast<std::size_t>(p)]++;
        for (std::uint64_t u = 0; u < 512; u += 64) {
            const auto b = l2.of(a + u);
            l2bank[static_cast<std::size_t>(b.bank * 2 + b.group)]++;
        }
        if (p == 0) dbank[static_cast<std::size_t>(dram.of(a).bank)]++;
    }
    const auto bp = IntlvCounters::balance(pipe), bl = IntlvCounters::balance(l2bank),
               bd = IntlvCounters::balance(dbank);
    std::cout << "   HA 7: pipe cv " << bp.cv << ", L2Buffer bank cv " << bl.cv << ", DRAM bank cv " << bd.cv << std::endl;
    CHECK(bp.cv < 0.05);
    CHECK(bl.cv < 0.05);
    CHECK(bd.min > 0);
    CHECK(bd.cv < 0.15);
    // The L2Buffer bank formula of doc 3.7: X ^ X / phyBanks (8 physical banks)
    CHECK_EQ(Interleaver::l2Bank(64 * 17, 6, 8, true), (17 ^ (17 / 8)) % 8);
    CHECK_EQ(Interleaver::l2Bank(64 * 17, 6, 8, false), 17 % 8);
    // De-interleave: block i of HA h maps to local block i / hhaNum
    CHECK_EQ(I.l2Ram(512 * 96 * 5 + 512 * 3 + 40), std::uint64_t(512 * 5 + 40));
}

TEST(intlv_coc_lanes) {
    auto I = memsim::makeInterleaver(MemParams::parse(""), 96);
    memsim::PipeLanes lanes(4, 512, I);
    for (std::uint64_t a = 0; a < 512 * 200; a += 512) CHECK_EQ(lanes.laneOf(a), I->daw(a).cobLocalPipeId);
    CHECK_THROWS(memsim::PipeLanes(2, 512, I)); // DAW cobLocalPipeId reaches 3
}

// ---------------------------------------------------------------- closed loop

TEST(intlv_protocol_and_loop) {
    CHECK_THROWS(CoreWorkloadSpec::parse("workload=x intlv=xor"));
    CHECK_THROWS(CoreWorkloadSpec::parse("workload=x intlv=modulo daw.hha_intlv_mode=3"));
    auto s = CoreWorkloadSpec::parse("workload=a/b/g.cfg daw.hha_intlv_mode=3");
    CHECK(s.dawEnabled());
    CHECK_EQ(s.dawParams().str("hha_intlv_mode", ""), std::string("3"));
    CHECK(s.tag().find("_daw-hha_intlv_mode3") != std::string::npos);
    CHECK(CoreWorkloadSpec::parse("workload=a/b/g.cfg intlv=modulo").tag().find("_modulo") != std::string::npos);
    CHECK_THROWS(runSpec("cores=1 daw.hha_intlv_mode=2", kShared));

    const std::string wl = std::string(kShared) + " out=atomic_f32";
    const std::string mem = MEMSIM_DATA_DIR;
    auto daw = runSpec("cores=4 mem=ha coc=on dawcfg=" + mem + "/dv200_daw.cfg", wl);
    auto mod = runSpec("cores=4 mem=ha coc=on intlv=modulo", wl);
    auto rnd = runSpec("cores=4 mem=ha daw.hha_intlv_mode=3", wl);
    for (const auto *r : {&daw, &mod, &rnd}) {
        CHECK(r->drained);
        CHECK_EQ(r->stats.get("bytesRead"), r->stats.get("bytesReadExpected"));
        CHECK_EQ(r->stats.get("inFlightAtEnd"), 0.0);
    }
    CHECK(daw.stats.get("intlvCalls") > 0);
    CHECK(daw.stats.has("intlvHaIdCv"));
    CHECK(!mod.stats.has("intlvCalls"));
    CHECK_EQ(daw.stats.get("haHbmRdBytes"), daw.stats.get("haDmcRdBytes"));
    std::cout << "   loop (4 cores): DAW " << daw.stats.get("simulatedNs") << " ns, haId cv "
              << daw.stats.get("intlvHaIdCv") << ", HBM row hit " << daw.stats.get("haHbmRowHit") << " | modulo "
              << mod.stats.get("simulatedNs") << " ns, HBM row hit " << mod.stats.get("haHbmRowHit") << std::endl;
}

TEST(intlv_188ha_esl_anchors) {
    // Verified ESL export_dv200_12top_2bot anchors (188 HAs, nWays=47, 8-row IPoly).
    const auto cfg = MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_2bot_188ha_daw.cfg");
    const Interleaver hi(cfg, 188);
    CHECK_EQ(hi.memDieNum(), 2);
    CHECK_EQ(hi.config().nWays, 47);
    CHECK_EQ(hi.config().lowBits(), 23);

    // haId 141 is die7 local 47. Partition follows ((port & 0xffff) - 0x200) / 6,
    // so it matches die0 local 47 (partition 7), not the old ESL cross-half column.
    const DawResult a0 = hi.daw(0x90C0000000ULL);
    CHECK_EQ(a0.haId, 141);
    CHECK_EQ(a0.partitionId, 7);
    CHECK_EQ(a0.ioPortId, 1);
    CHECK_EQ(a0.cobSuperPipeId, 4);
    CHECK_EQ(a0.cobRingPortIdx, 9);

    CHECK_EQ(hi.daw(0x9C00000000ULL).haId, 56);
    CHECK_EQ(hi.daw(0x9C00000200ULL).haId, 152);
    CHECK_EQ(hi.daw(0x9080000000ULL).haId, 79);

    // Lower 32 GB window anchor (msd_window_base=0, msd_size_msb=35): 0x9D9D70000 -> HA 47.
    MemParams loCfg = cfg;
    loCfg.set("msd_window_base", "0x0");
    loCfg.set("msd_size_msb", "35");
    const Interleaver lo(loCfg, 188);
    const DawResult aLo = lo.daw(0x9D9D70000ULL);
    CHECK_EQ(aLo.haId, 47);
    CHECK_EQ(aLo.partitionId, 7);
    CHECK_EQ(aLo.ioPortId, 1);
    CHECK_EQ(aLo.cobSuperPipeId, 4);
    CHECK_EQ(aLo.cobRingPortIdx, 9);

    // Routing fields cover full ESL distinct sets across af01 address sweep.
    std::set<int> haIds, parts, pipes, ringPorts, cocSets, banks, cqs, ios;
    for (std::uint64_t i = 0; i < 4096; ++i) {
        const DawResult d = hi.daw(0x90C0000000ULL + i * 512ULL);
        haIds.insert(d.haId);
        parts.insert(d.partitionId);
        pipes.insert(d.cobSuperPipeId);
        ringPorts.insert(d.cobRingPortIdx);
        cocSets.insert(d.cocLocalSetId);
        banks.insert(d.hhaBank);
        cqs.insert(d.l3tCqId);
        ios.insert(d.ioPortId);
    }
    CHECK_EQ(haIds.size(), std::size_t(188));
    CHECK_EQ(parts.size(), std::size_t(16));
    CHECK_EQ(pipes.size(), std::size_t(8));
    CHECK_EQ(ringPorts.size(), std::size_t(16));
    CHECK_EQ(cocSets.size(), std::size_t(64));
    CHECK_EQ(banks.size(), std::size_t(8));
    CHECK_EQ(cqs.size(), std::size_t(4));
    CHECK_EQ(ios.size(), std::size_t(2));
}

TEST(intlv_12top_msd_multiwindow_and_tables) {
    // Spec 09 §2-§5: 3 MSD windows (sizeMsb 37/35/35), chip_addr_offset,
    // external ha_table_file, anchor 0x90c0000000, af01 423,360 distribution.
    const auto specParams = MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg");
    const Interleaver spec(specParams, 188);
    CHECK_EQ(spec.config().msdWindows.size(), std::size_t(3));
    CHECK_EQ(spec.config().msdWindows[0].sizeMsb, 37);
    CHECK_EQ(spec.config().msdWindows[1].sizeMsb, 35);
    CHECK_EQ(spec.config().msdWindows[2].sizeMsb, 35);
    CHECK_EQ(spec.config().msdWindows[0].lowBits, 23);
    CHECK_EQ(spec.config().msdWindows[1].lowBits, 21);
    CHECK_EQ(spec.config().msdWindows[2].lowBits, 21);

    // D14: mixing single-window msd_size_msb with multi-window keys must fail.
    MemParams bad = specParams;
    bad.set("msd_size_msb", "37");
    CHECK_THROWS(InterleaveConfig::from(bad, 188));

    // Anchor 0x90c0000000 (09 §7): linear=0x10c0000000, perm=0x860009f, haId=141,
    // dmc=283, COC set=28, channel=0.
    const std::uint64_t anchor = 0x90C0000000ULL;
    CHECK_EQ(spec.linearize(anchor), 0x10C0000000ULL);
    const DawResult a = spec.daw(anchor);
    CHECK_EQ(a.perm, 0x860009FULL);
    CHECK_EQ(a.haId, 141);
    CHECK_EQ(a.dmcChannel, 283);
    CHECK_EQ(a.cocLocalSetId, 28);
    CHECK_EQ(a.partitionId, 7);
    CHECK_EQ(a.ioPortId, 1);
    CHECK_EQ(a.cobSuperPipeId, 4);
    CHECK_EQ(a.cobRingPortIdx, 9);

    // Window 2 anchor: 0x9D9D70000 -> HA 47.
    CHECK_EQ(spec.daw(0x9D9D70000ULL).haId, 47);

    // Window 1 (base 0xC000000000) maps into linear 0x1000.
    CHECK_EQ(spec.linearize(0xC000001000ULL), 0x1000ULL);

    // External ha_table_file must match embedded 188-HA tables entry-by-entry.
    const auto embParams = MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_2bot_188ha_daw.cfg");
    const Interleaver emb(embParams, 188);
    for (int i = 0; i < 4096; ++i) {
        const std::uint64_t pa = anchor + static_cast<std::uint64_t>(i) * 512ULL;
        const DawResult ds = spec.daw(pa), de = emb.daw(pa);
        CHECK_EQ(ds.haId, de.haId);
        CHECK_EQ(ds.partitionId, de.partitionId);
        CHECK_EQ(ds.ioPortId, de.ioPortId);
        CHECK_EQ(ds.cobSuperPipeId, de.cobSuperPipeId);
        CHECK_EQ(ds.cobRingPortIdx, de.cobRingPortIdx);
    }

    // af01 423,360 addresses (stride 512B from 0x90c0000000):
    // per HHA in [2251, 2252], per DMC in [1125, 1126].
    std::vector<int> haCnt(188, 0), dmcCnt(376, 0);
    for (std::uint64_t i = 0; i < 423360ULL; ++i) {
        const DawResult d = spec.daw(anchor + i * 512ULL);
        haCnt[static_cast<std::size_t>(d.haId)]++;
        dmcCnt[static_cast<std::size_t>(d.dmcChannel)]++;
    }
    for (int c : haCnt) CHECK(c >= 2251 && c <= 2252);
    for (int c : dmcCnt) CHECK(c >= 1125 && c <= 1126);
}

TEST(intlv_top_die_3dio_group) {
    // docs/external_impl/top_die_ha_3dio_mapping.md §2 and §3.2.
    const auto cfg = MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg");
    const Interleaver I(cfg, 188);
    CHECK(I.config().top3dioRoute);
    // group A idx/port, group B idx/port for partition 0..15
    static const int kRoute[16][4] = {
        {0, 1, 3, 0}, {7, 1, 4, 0}, {1, 1, 2, 0}, {6, 1, 5, 0}, {2, 1, 1, 0}, {5, 1, 6, 0},
        {3, 1, 0, 0}, {4, 1, 7, 0}, {0, 0, 3, 1}, {7, 0, 4, 1}, {1, 0, 2, 1}, {6, 0, 5, 1},
        {2, 0, 1, 1}, {5, 0, 6, 1}, {3, 0, 0, 1}, {4, 0, 7, 1},
    };
    for (int p = 0; p < 16; ++p) {
        const memsim::intlv::Top3dioRoute a = memsim::intlv::top3dioRoute(p, false);
        const memsim::intlv::Top3dioRoute b = memsim::intlv::top3dioRoute(p, true);
        CHECK_EQ(a.local, kRoute[p][0]);
        CHECK_EQ(a.port, kRoute[p][1]);
        CHECK_EQ(b.local, kRoute[p][2]);
        CHECK_EQ(b.port, kRoute[p][3]);
    }
    const auto &parts = I.config().haToPartition;
    const auto &die0 = I.haPortsDie0();
    const auto &die1 = I.haPortsDie1();
    CHECK_EQ(parts.size(), std::size_t(188));
    auto partOf = [](std::uint32_t port) { return static_cast<int>(((port & 0xffffu) - 0x200u) / 6u); };
    for (int i = 0; i < 94; ++i) {
        CHECK_EQ(parts[static_cast<std::size_t>(i)], partOf(die0[static_cast<std::size_t>(i)]));
        CHECK_EQ(parts[static_cast<std::size_t>(94 + i)], partOf(die1[static_cast<std::size_t>(i)]));
    }
    std::uint64_t a4_d0 = 0, a4_d7 = 0, a8_d0 = 0, a_p15_d7_25d = 0, a_p0_d0_200 = 0;
    for (std::uint64_t i = 0; i < 65536; ++i) {
        const std::uint64_t a = 0x90C0000000ULL + i * 512ULL;
        const DawResult d = I.daw(a);
        if (d.partitionId == 4 && d.haId < 94 && a4_d0 == 0) a4_d0 = a;
        if (d.partitionId == 4 && d.haId >= 94 && a4_d7 == 0) a4_d7 = a;
        if (d.partitionId == 8 && d.haId < 94 && a8_d0 == 0) a8_d0 = a;
        if (d.haId == 185 && a_p15_d7_25d == 0) a_p15_d7_25d = a; // die7 0x7025d -> paired die0 0x200 (p0)
        if (d.haId == 0 && a_p0_d0_200 == 0) a_p0_d0_200 = a;    // die0 0x200 -> paired die7 0x7025d (p15)
        if (a4_d0 && a4_d7 && a8_d0 && a_p15_d7_25d && a_p0_d0_200) break;
    }
    CHECK(a4_d0 != 0 && a4_d7 != 0 && a8_d0 != 0 && a_p15_d7_25d != 0 && a_p0_d0_200 != 0);
    // Doc example 1: same-domain partition 4. Group A local 2 / port 1; Group B local 1 / port 0.
    const DawResult g1 = I.daw(a4_d0, 1);
    const DawResult g4 = I.daw(a4_d0, 4);
    CHECK_EQ(g1.partitionId, 4);
    CHECK_EQ(g1.haId, g4.haId);
    CHECK_EQ(g1.cobSuperPipeId, 2);
    CHECK_EQ(g1.ioPortId, 1);
    CHECK_EQ(g1.cobRingPortIdx, 5);
    CHECK_EQ(g4.cobSuperPipeId, 1);
    CHECK_EQ(g4.ioPortId, 0);
    CHECK_EQ(g4.cobRingPortIdx, 2);
    CHECK_EQ((g1.cobLocalPipeId >> 1) & 1, g1.ioPortId);
    CHECK_EQ((g4.cobLocalPipeId >> 1) & 1, g4.ioPortId);
    CHECK_EQ(g1.cobLocalPipeId & 1, g4.cobLocalPipeId & 1);
    CHECK_EQ(I.daw(a4_d0).cobSuperPipeId, g1.cobSuperPipeId);
    CHECK_EQ(I.daw(a4_d7, 8).cobSuperPipeId, g1.cobSuperPipeId);
    CHECK_EQ(I.daw(a4_d7, 8).ioPortId, g1.ioPortId);
    CHECK_EQ(I.daw(a4_d7, 11).cobSuperPipeId, g4.cobSuperPipeId);
    CHECK_EQ(I.daw(a4_d7, 11).ioPortId, g4.ioPortId);
    // Cross-domain hha_home_remote_map_list remapping (doc §2.4): 0x7025d (haId=185) <-> 0x200 (haId=0).
    const DawResult r1 = I.daw(a_p15_d7_25d, 1);
    const DawResult r4 = I.daw(a_p15_d7_25d, 4);
    CHECK_EQ(r1.haId, 185);
    CHECK_EQ(r1.partitionId, 0);
    CHECK_EQ(r1.cobSuperPipeId, 0);
    CHECK_EQ(r1.ioPortId, 1);
    CHECK_EQ(r1.cobRingPortIdx, 1);
    CHECK_EQ(r4.haId, 185);
    CHECK_EQ(r4.partitionId, 0);
    CHECK_EQ(r4.cobSuperPipeId, 3);
    CHECK_EQ(r4.ioPortId, 0);
    CHECK_EQ(r4.cobRingPortIdx, 6);
    const DawResult r8 = I.daw(a_p0_d0_200, 8);
    const DawResult r11 = I.daw(a_p0_d0_200, 11);
    CHECK_EQ(r8.haId, 0);
    CHECK_EQ(r8.partitionId, 15);
    CHECK_EQ(r8.cobSuperPipeId, 4);
    CHECK_EQ(r8.ioPortId, 0);
    CHECK_EQ(r8.cobRingPortIdx, 8);
    CHECK_EQ(r11.haId, 0);
    CHECK_EQ(r11.partitionId, 15);
    CHECK_EQ(r11.cobSuperPipeId, 7);
    CHECK_EQ(r11.ioPortId, 1);
    CHECK_EQ(r11.cobRingPortIdx, 15);
    // Doc example 2: partition 8 reuses local 0 on group A with the port bit flipped.
    const DawResult h1 = I.daw(a8_d0, 1);
    const DawResult h4 = I.daw(a8_d0, 4);
    CHECK_EQ(h1.partitionId, 8);
    CHECK_EQ(h1.cobSuperPipeId, 0);
    CHECK_EQ(h1.ioPortId, 0);
    CHECK_EQ(h1.cobRingPortIdx, 0);
    CHECK_EQ(h4.cobSuperPipeId, 3);
    CHECK_EQ(h4.ioPortId, 1);
    CHECK_EQ(h4.cobRingPortIdx, 7);
}
