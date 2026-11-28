// Route-table and runtime-routing checks against the ESL TMultiRing rules.
#include "graphs/ring/MultiRing.h"
#include "graphs/ring/MultiRingFabric.h"
#include "graphs/ring/NetworkInterface.h"
#include "graphs/ring/RingNet.h"
#include "test_main.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>

namespace fs = std::filesystem;
using ring::Channel;
using ring::MultiRing;
using ring::Route;

namespace {

const char *kPortToml = "[common]\noutputBufferDepth = 4\nshareBufferEn = false\n"
                        "singleSplitEn = true\nsplitBufferDepth = 4\n";

struct Dev {
    const char *kind;
    unsigned port;
    std::vector<std::pair<int, int>> at; // (ring, cs), one or two legs, all UP
};

struct Spec {
    std::string tag;
    int rings = 1;
    int hRings = 1;
    int cs = 4;
    int strategy1 = 2;
    int strategy2 = 0;
    bool dv200 = true;
    bool strictSlots = true;
    std::vector<int> weight; // full-ring link weight, size cs; empty = 1
    std::vector<std::array<int, 4>> cps; // ringA csA ringB csB
    std::vector<Dev> devs;
    std::vector<std::string> extra;
};

std::string writeRing(int cs, const std::vector<int> &weight) {
    std::ostringstream o;
    o << "CS_NUM " << cs << "\nNode_list";
    for (int i = 0; i < cs; i++) o << ' ' << i;
    o << "\nTopology FullRing\n";
    for (int i = 0; i < cs; i++) {
        int w = weight.empty() ? 1 : weight[static_cast<std::size_t>(i)];
        o << "Link (CS " << i << " 1) (CS " << (i + 1) % cs << " 0) 1 " << w << "\n";
    }
    return o.str();
}

std::shared_ptr<MultiRing> build(const Spec &s) {
    fs::path dir = fs::temp_directory_path() / ("noc_route_" + s.tag);
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "port.toml") << kPortToml;
    for (int r = 0; r < s.rings; r++)
        std::ofstream(dir / ("Network_parameter" + std::to_string(r) + ".csv")) << writeRing(s.cs, s.weight);
    std::ofstream(dir / "Network_parameter_common.csv") << "\n";
    std::ofstream m(dir / "manyring.csv");
    m << "sub_channel_cnt req 1 rsp 1 snp 1 dat 1\nring_cnt " << s.rings << "\nHring_cnt " << s.hRings
      << "\nroutingStrategy1Hop " << s.strategy1 << "\nroutingStrategy2Hop " << s.strategy2 << "\n";
    for (auto &cp : s.cps)
        m << "ConnectPoint " << cp[0] << ' ' << cp[1] << " UP " << cp[2] << ' ' << cp[3]
          << " UP port.toml port.toml\n";
    for (auto &d : s.devs) {
        m << "ConnectDev " << d.kind << ' ' << d.port;
        for (auto leg : d.at)
            for (int c = 0; c < 4; c++) m << ' ' << leg.first << ' ' << leg.second << " UP";
        m << " port.toml\n";
    }
    for (auto &e : s.extra) m << e << "\n";
    m.close();
    return MultiRing::load((dir / "manyring.csv").string(),
                           s.dv200 ? ring::TwoHopPolicy::DV200 : ring::TwoHopPolicy::Any, s.strictSlots);
}

int selectOf(const Route &r) { return r.selectId; }

struct Parsed {
    std::uint32_t src = 0, dst = 0;
    std::string body;
};

Parsed parseRoute(const std::string &line) {
    Parsed p;
    auto s = line.find("src: 0x");
    auto d = line.find("dst: 0x");
    auto b = line.find("router: ");
    if (s == std::string::npos || d == std::string::npos || b == std::string::npos)
        throw ft::Failure("bad route line: " + line.substr(0, 80));
    p.src = static_cast<std::uint32_t>(std::stoul(line.substr(s + 7), nullptr, 16)) & 0xfffu;
    p.dst = static_cast<std::uint32_t>(std::stoul(line.substr(d + 7), nullptr, 16)) & 0xfffu;
    p.body = line.substr(b + 8);
    if (!p.body.empty() && p.body.back() == '\r') p.body.pop_back();
    return p;
}

std::map<std::pair<std::uint32_t, std::uint32_t>, std::string> indexDump(std::istream &in) {
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        Parsed p = parseRoute(line);
        out[{p.src, p.dst}] = p.body;
    }
    return out;
}

} // namespace

TEST(route_dir_self_uses_position_of_position) {
    // ESL writes circleDirection[pos(s)] into routeDir[s][s]. With an identity
    // Node_list that is s%2; a swapped list is not.
    fs::path dir = fs::temp_directory_path() / "noc_route_dir_self";
    fs::create_directories(dir);
    std::ofstream(dir / "n.csv") << "CS_NUM 4\nNode_list 1 0 2 3\nTopology FullRing\n"
                                    "Link (CS 1 1) (CS 0 0) 1\nLink (CS 0 1) (CS 2 0) 1\n"
                                    "Link (CS 2 1) (CS 3 0) 1\nLink (CS 3 1) (CS 1 0) 1\n";
    auto rp = ring::RingParams::load("", (dir / "n.csv").string(), "Req");
    // pos = [1,0,2,3] for cs 0,1,2,3. routeDir[s][s] = pos[pos[s]] % 2.
    CHECK_EQ(rp.routeDir[1][1], 1); // pos[1]=0, pos[0]=1, 1%2=1
    CHECK_EQ(rp.routeDir[0][0], 0); // pos[0]=1, pos[1]=0, 0%2=0
    CHECK_EQ(rp.routeDir[2][2], 0);
    CHECK_EQ(rp.routeDir[3][3], 1);
}

TEST(route_strategy_1hop_and_tie) {
    auto load = [](int strategy) {
        fs::path dir = fs::temp_directory_path() / ("noc_route_s1_" + std::to_string(strategy));
        fs::remove_all(dir);
        fs::create_directories(dir);
        std::ofstream(dir / "port.toml") << kPortToml;
        std::ofstream(dir / "Network_parameter0.csv")
            << "CS_NUM 4\nNode_list 0 1 2 3\nTopology FullRing\n"
               "Link (CS 0 1) (CS 1 0) 1 5\nLink (CS 1 1) (CS 2 0) 1 1\n"
               "Link (CS 2 1) (CS 3 0) 1 20\nLink (CS 3 1) (CS 0 0) 1 20\n";
        std::ofstream(dir / "Network_parameter1.csv")
            << "CS_NUM 4\nNode_list 0 1 2 3\nTopology FullRing\n"
               "Link (CS 0 1) (CS 1 0) 1 1\nLink (CS 1 1) (CS 2 0) 1 1\n"
               "Link (CS 2 1) (CS 3 0) 1 10\nLink (CS 3 1) (CS 0 0) 1 1\n";
        std::ofstream(dir / "Network_parameter_common.csv") << "\n";
        std::ofstream(dir / "manyring.csv")
            << "sub_channel_cnt req 1 rsp 1 snp 1 dat 1\nring_cnt 2\nHring_cnt 1\n"
            << "routingStrategy1Hop " << strategy << "\nroutingStrategy2Hop 0\n"
            << "ConnectPoint 0 0 UP 1 0 UP port.toml port.toml\n"
            << "ConnectPoint 0 2 UP 1 2 UP port.toml port.toml\n"
            << "ConnectDev AIC 0x10 0 1 UP 0 1 UP 0 1 UP 0 1 UP port.toml\n"
            << "ConnectDev HA 0x200 1 3 UP 1 3 UP 1 3 UP 1 3 UP port.toml\n";
        return MultiRing::load((dir / "manyring.csv").string(), ring::TwoHopPolicy::DV200);
    };
    // CP at H0 (index 0): src dist 5, dst dist 1. CP at H2 (index 1): src 1, dst 3.
    CHECK_EQ(selectOf(load(0)->route(Channel::REQ, 0x10, 0x200)), 1); // shortest src
    CHECK_EQ(selectOf(load(1)->route(Channel::REQ, 0x10, 0x200)), 0); // shortest dst
    CHECK_EQ(selectOf(load(2)->route(Channel::REQ, 0x10, 0x200)), 1); // shortest sum (4<6)
    CHECK_EQ(selectOf(load(3)->route(Channel::REQ, 0x10, 0x200)), 1); // H segment
    CHECK_EQ(selectOf(load(4)->route(Channel::REQ, 0x10, 0x200)), 0); // V segment

    // Equal sums keep the ConnectPoint that was listed first.
    fs::path dir = fs::temp_directory_path() / "noc_route_s1_tie";
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "port.toml") << kPortToml;
    for (int r = 0; r < 2; r++)
        std::ofstream(dir / ("Network_parameter" + std::to_string(r) + ".csv")) << writeRing(4, {});
    std::ofstream(dir / "Network_parameter_common.csv") << "\n";
    std::ofstream(dir / "manyring.csv")
        << "sub_channel_cnt req 1 rsp 1 snp 1 dat 1\nring_cnt 2\nHring_cnt 1\n"
           "routingStrategy1Hop 2\nroutingStrategy2Hop 0\n"
           "ConnectPoint 0 0 UP 1 0 UP port.toml port.toml\n"
           "ConnectPoint 0 2 UP 1 2 UP port.toml port.toml\n"
           "ConnectDev AIC 0x10 0 1 UP 0 1 UP 0 1 UP 0 1 UP port.toml\n"
           "ConnectDev HA 0x200 1 3 UP 1 3 UP 1 3 UP 1 3 UP port.toml\n";
    auto tie = MultiRing::load((dir / "manyring.csv").string(), ring::TwoHopPolicy::DV200);
    const Route &tr = tie->route(Channel::REQ, 0x10, 0x200);
    CHECK_EQ(tr.selectId, 0);
    CHECK(tr.priDist[0] == tr.priDist[1]);
}

TEST(route_2hop_whitelist_and_h_ring_map) {
    Spec s;
    s.tag = "hop2";
    s.rings = 14;
    s.hRings = 12;
    s.cs = 4;
    s.devs = {{"HA", 0x200, {{12, 2}}}, {"HA", 0x206, {{13, 2}}},
              {"D2D_SLLC", 0x00, {{13, 1}}}, {"3DIO", 0x100, {{0, 0}}},
              {"3DIO", 0x110, {{1, 0}}},     {"STARS", 0x280, {{12, 3}}},
              {"D2D_SLLC", 0x04, {{13, 3}}}};
    // HA 0x200 on even V12 maps to H11. STARS on ring 12 maps to H8.
    s.cs = 6;
    s.cps = {{{12, 0, 11, 0}}, {{11, 1, 13, 0}}, {{12, 1, 8, 0}}, {{8, 1, 13, 4}}};
    auto mr = build(s);
    const Route &haD2d = mr->route(Channel::REQ, 0x200, 0x00);
    CHECK(haD2d.reachable);
    CHECK_EQ(haD2d.paths[static_cast<std::size_t>(haD2d.selectId)][2].ring, 11);
    CHECK(!mr->route(Channel::REQ, 0x200, 0x206).reachable); // HA <-> HA
    CHECK(!mr->route(Channel::REQ, 0x100, 0x110).reachable); // H <-> H
    const Route &stars = mr->route(Channel::REQ, 0x280, 0x04);
    CHECK(stars.reachable);
    CHECK_EQ(stars.paths[static_cast<std::size_t>(stars.selectId)][2].ring, 8);

    // strategy2Hop 1 selects the total. One path either way; select stays 0.
    s.strategy2 = 1;
    s.tag = "hop2_total";
    auto total = build(s);
    CHECK_EQ(total->route(Channel::REQ, 0x200, 0x00).selectId, 0);
}

TEST(route_vring_detour_forward_and_back) {
    Spec s;
    s.tag = "detour";
    s.rings = 28;
    s.hRings = 12;
    s.cs = 8;
    s.devs = {{"HA", 0x200, {{12, 0}}}, {"D2D_SLLC", 0x10, {{14, 4}}}};
    // Forward (target is D2D) uses H8 and the nearest ConnectPoint.
    // A second pair on H11 is the normal 2-hop (HA idx 0, V12 even -> H11).
    s.cps = {{{12, 1, 8, 1}}, {{12, 6, 8, 6}}, {{8, 2, 14, 2}}, {{8, 5, 14, 5}},
             {{12, 3, 11, 0}}, {{11, 2, 14, 0}}};
    auto mr = build(s);
    const Route &fwd = mr->route(Channel::REQ, 0x200, 0x10);
    CHECK(fwd.vringDetourIdx >= 0);
    const auto &dp = fwd.paths[static_cast<std::size_t>(fwd.vringDetourIdx)];
    CHECK_EQ(dp.size(), std::size_t(6));
    CHECK_EQ(dp[2].ring, 8);
    CHECK_EQ(dp[1].cs, 1); // nearest source CP, not cs 6
    CHECK_EQ(dp[3].cs, 2); // nearest H-ring CP
    CHECK_EQ(fwd.secDist[static_cast<std::size_t>(fwd.vringDetourIdx)], std::numeric_limits<std::uint32_t>::max());
    CHECK(fwd.selectId != fwd.vringDetourIdx);

    // Backward (source is D2D) uses H11 and the first CP in the CW walk,
    // including the one step onto a CS id that does not exist.
    Spec b = s;
    b.tag = "detour_back";
    b.devs = {{"D2D_SLLC", 0x10, {{12, 0}}}, {"HA", 0x200, {{14, 4}}}};
    b.cps = {{{12, 3, 11, 1}}, {{11, 4, 14, 1}}};
    auto back = build(b);
    const Route &br = back->route(Channel::REQ, 0x10, 0x200);
    CHECK(br.vringDetourIdx >= 0);
    const auto &bp = br.paths[static_cast<std::size_t>(br.vringDetourIdx)];
    CHECK_EQ(bp[2].ring, 11);
    CHECK_EQ(bp[1].cs, 3);
}

TEST(route_group_merge_copy_and_append) {
    // Unreachable group member copies the sibling router, select included.
    Spec copy;
    copy.tag = "grp_copy";
    copy.rings = 2;
    copy.hRings = 2;
    copy.cs = 4;
    copy.devs = {{"AIC", 0x0, {{0, 0}}}, {"COC", 0x40, {{0, 1}}}, {"COC", 0x41, {{1, 1}}}};
    copy.extra = {"portIdGroup 0 0x40 0x41"};
    auto mr = build(copy);
    const Route &via = mr->route(Channel::REQ, 0x0, 0x41);
    CHECK(via.reachable);
    CHECK_EQ(via.paths.size(), std::size_t(1));
    CHECK_EQ(via.paths[0][0].ring, 0);
    CHECK_EQ(via.paths[0][1].cs, 1);
    CHECK_EQ(via.selectId, 0);

    // Appending a shorter sibling does not move selectId.
    Spec app;
    app.tag = "grp_append";
    app.cs = 8;
    app.devs = {{"AIC", 0x0, {{0, 0}}}, {"HA", 0x200, {{0, 3}}}, {"HA", 0x201, {{0, 1}}}};
    app.extra = {"portIdGroup 1 0x200 0x201"};
    auto g = build(app);
    const Route &r = g->route(Channel::REQ, 0x0, 0x200);
    CHECK_EQ(r.paths.size(), std::size_t(2));
    CHECK(r.priDist[1] < r.priDist[0]);
    CHECK_EQ(r.selectId, 0);
    CHECK_EQ(r.vringDetourIdx, -1);
}

TEST(route_special_route_forces_select_zero) {
    Spec s;
    s.tag = "special";
    s.cs = 8;
    s.devs = {{"AIC", 0x0, {{0, 0}}}, {"HA", 0x201, {{0, 4}}}};
    s.extra = {"SpecialRoute REQ 0x0 0x201 Choice 1 Route 0 0 UP 1 0 4 UP 2"};
    auto mr = build(s);
    const Route &r = mr->route(Channel::REQ, 0x0, 0x201);
    CHECK(r.reachable);
    CHECK_EQ(r.selectId, 0);
    CHECK_EQ(r.paths.size(), std::size_t(1));
    CHECK_EQ(r.paths[0][0].dir, 1);
    CHECK_EQ(r.paths[0][1].dir, 2);
    CHECK_EQ(r.paths[0][1].cs, 4);
}

TEST(route_this_ring_tgt_sentinel) {
    // Weight 300 is above the 0xff sentinel, so a same-ring target does not
    // win the direction and the search also keeps the cross-ring ConnectPoint.
    fs::path dir = fs::temp_directory_path() / "noc_route_sentinel";
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "port.toml") << kPortToml;
    auto heavy = [] {
        return "CS_NUM 4\nNode_list 0 1 2 3\nTopology FullRing\n"
               "Link (CS 0 1) (CS 1 0) 1 300\nLink (CS 1 1) (CS 2 0) 1 300\n"
               "Link (CS 2 1) (CS 3 0) 1 300\nLink (CS 3 1) (CS 0 0) 1 300\n";
    };
    std::ofstream(dir / "Network_parameter0.csv") << heavy();
    std::ofstream(dir / "Network_parameter1.csv") << writeRing(4, {});
    std::ofstream(dir / "Network_parameter_common.csv") << "\n";
    std::ofstream(dir / "manyring.csv")
        << "sub_channel_cnt req 1 rsp 1 snp 1 dat 1\nring_cnt 2\nHring_cnt 1\n"
           "ConnectPoint 0 1 UP 1 1 UP port.toml port.toml\n"
           "ConnectDev HA 0x200 0 2 UP 0 2 UP 0 2 UP 0 2 UP 1 0 UP 1 0 UP 1 0 UP 1 0 UP port.toml\n";
    auto mr = MultiRing::load((dir / "manyring.csv").string(), ring::TwoHopPolicy::DV200);
    std::uint64_t cs = 0, port = 0;
    int dirn = 7;
    mr->thisRingTgt(Channel::REQ, 0, 0, 0x200, cs, port, dirn);
    // 600 does not beat the 0xff sentinel, so the caller's direction is kept
    // and the same-ring bit stays set. The other leg is a farther ring, so its
    // ConnectPoint is not added.
    CHECK_EQ(cs, 1ull << 2);
    CHECK_EQ(dirn, 7);

    // Under the sentinel the same-ring hop wins and the ConnectPoint stays out.
    std::ofstream(dir / "Network_parameter0.csv") << writeRing(4, {});
    auto light = MultiRing::load((dir / "manyring.csv").string(), ring::TwoHopPolicy::DV200);
    cs = port = 0;
    dirn = 7;
    light->thisRingTgt(Channel::REQ, 0, 0, 0x200, cs, port, dirn);
    CHECK_EQ(cs, 1ull << 2);
    CHECK_EQ(dirn, light->rings[0][0].routeDir[0][2]);
}

TEST(route_detour_participates_in_target_mask_and_reselect) {
    Spec s;
    s.tag = "detour_rt";
    s.rings = 28;
    s.hRings = 12;
    s.cs = 8;
    s.devs = {{"HA", 0x200, {{12, 0}}}, {"D2D_SLLC", 0x10, {{14, 4}}}};
    s.cps = {{{12, 1, 8, 1}}, {{12, 6, 8, 6}}, {{8, 2, 14, 2}}, {{8, 5, 14, 5}},
             {{12, 3, 11, 0}}, {{11, 2, 14, 0}}};
    auto mr = build(s);
    const Route &r = mr->route(Channel::REQ, 0x200, 0x10);
    const int detourCs = r.paths[static_cast<std::size_t>(r.vringDetourIdx)][1].cs;
    const int normalCs = r.paths[static_cast<std::size_t>(r.selectId)][1].cs;
    CHECK(detourCs != normalCs);

    ring::PortConfig pc = ring::PortConfig::fromToml(ring::TomlDoc::parseString(kPortToml), "p");
    ring::Mechanisms mech = ring::Mechanisms::none();
    ring::FlitPool pool;
    ring::RingNet net(*mr, 12, Channel::REQ, 0, 0, false, mech, pool);
    auto *ni = net.addNi(0, ring::UP, pc[Channel::REQ], ring::DeviceKind::HA, 0x200, false);
    ring::Flit *f = pool.alloc();
    f->route = &r;
    f->routeSelect = r.selectId;
    f->routerLevel = 0;
    f->localPort = 0x10;
    ni->pushFlitToIn(f, 0);
    CHECK((f->tgtAllCs & (1ull << detourCs)) != 0);
    CHECK((f->tgtAllCs & (1ull << normalCs)) != 0);
    CHECK_EQ(f->tgtCs, 1ull << normalCs);

    ring::Flit *hop = pool.alloc();
    hop->route = &r;
    hop->routeSelect = r.selectId;
    hop->routerLevel = 1;
    hop->tgtCs = 1ull << detourCs;
    hop->valid = true;
    hop->readyTime = 0;
    net.cs(detourCs).in[ring::CC].push_back(hop);
    net.wake();
    net.evaluate(0);
    CHECK_EQ(hop->routeSelect, r.vringDetourIdx);
}

TEST(route_rbrg_same_cs_keeps_local_port) {
    Spec s;
    s.tag = "rbrg_same";
    s.rings = 2;
    s.hRings = 1;
    s.cs = 4;
    s.strictSlots = false; // the CP and the HA intentionally share a CS
    s.devs = {{"AIC", 0x10, {{0, 1}}}, {"HA", 0x200, {{1, 0}}}};
    s.cps = {{{0, 2, 1, 0}}}; // V-side CP shares the HA's CS
    auto mr = build(s);
    const Route &r = mr->route(Channel::REQ, 0x10, 0x200);
    CHECK_EQ(r.paths[0][2].dir, ring::R_UP);

    ring::PortConfig pc = ring::PortConfig::fromToml(ring::TomlDoc::parseString(kPortToml), "p");
    ring::Mechanisms mech = ring::Mechanisms::none();
    ring::FlitPool pool;
    ring::RingNet h(*mr, 0, Channel::REQ, 0, 0, false, mech, pool);
    ring::RingNet v(*mr, 1, Channel::REQ, 0, 0, false, mech, pool);
    auto *a = h.addNi(2, ring::UP, pc[Channel::REQ], ring::DeviceKind::RBRG, 0, true);
    auto *b = v.addNi(0, ring::UP, pc[Channel::REQ], ring::DeviceKind::RBRG, 0, true);
    a->peer = b;
    b->peer = a;
    ring::Flit *f = pool.alloc();
    f->route = &r;
    f->routeSelect = 0;
    f->routerLevel = 1; // conSrc; reinit steps onto conDst
    f->localPort = 0x200;
    f->outport = ring::O_CC;
    a->pushFlitToOut(f, ring::CC, 0, mech);
    CHECK_EQ(f->outport, ring::R_UP);
}

TEST(route_aic3dio_expand_only_for_aic) {
    auto topo = ring::MultiDieTopology::load(std::string(FABRIC_TEST_DATA_DIR) + "/dv200_12top/system.cfg");
    ring::MultiRingFabric fab(topo, ring::Mechanisms::none());
    ring::DieEngine &bot = fab.die(0);
    const auto *io = bot.mr.device(0x100);
    CHECK(io != nullptr);
    const int ringId = io->legs[0][0].ring;
    const int cs = io->legs[0][0].cs;
    ring::RingNet &net = bot.net(ringId, 0, 0);

    fabric::Transaction aic;
    aic.dst = {1, 0x0};
    aic.channel = Channel::REQ;
    ring::Flit flit;
    flit.txn = &aic;
    flit.localPort = 0x100;
    flit.tgtCs = flit.tgtAllCs = 1ull << cs;
    net.expandTargets(flit, ringId, true);
    CHECK(__builtin_popcountll(flit.tgtCs) >= 4);
    CHECK_EQ(flit.tgtAllCs, flit.tgtCs);

    fabric::Transaction coc = aic;
    coc.dst.port = 0x40;
    ring::Flit other;
    other.txn = &coc;
    other.localPort = 0x100;
    other.tgtCs = other.tgtAllCs = 1ull << cs;
    net.expandTargets(other, ringId, true);
    CHECK_EQ(other.tgtCs, 1ull << cs);

    aic.channel = Channel::DAT;
    ring::Flit dat;
    dat.txn = &aic;
    dat.localPort = 0x100;
    dat.tgtCs = dat.tgtAllCs = 1ull << cs;
    net.expandTargets(dat, ringId, true);
    CHECK_EQ(dat.tgtCs, 1ull << cs);
}

TEST(route_esl_golden_top_and_bottom_sample) {
    const fs::path root = ESL_ROUTE_GOLDEN_DIR;
    auto mr = MultiRing::load((root / "top/ring_cfg/manyring.csv").string(), ring::TwoHopPolicy::DV200);
    std::stringstream dumped;
    mr->dumpRoutes(Channel::REQ, dumped);
    std::ifstream golden(root / "top_router_Req.txt");
    CHECK(golden.is_open());
    auto got = indexDump(dumped);
    auto exp = indexDump(golden);
    CHECK_EQ(got.size(), exp.size());
    for (auto &kv : exp) {
        auto it = got.find(kv.first);
        CHECK(it != got.end());
        if (it->second != kv.second)
            throw ft::Failure("top route mismatch src " + std::to_string(kv.first.first) + " dst " +
                             std::to_string(kv.first.second));
    }

    auto bot = MultiRing::load((root / "bottom/ring_cfg/manyring.csv").string(), ring::TwoHopPolicy::DV200,
                               false);
    std::stringstream botDump;
    bot->dumpRoutes(Channel::REQ, botDump);
    auto botGot = indexDump(botDump);
    std::ifstream sample(root / "bottom_router_Req_sample.txt");
    CHECK(sample.is_open());
    auto botExp = indexDump(sample);
    CHECK(botExp.size() > 500);
    for (auto &kv : botExp) {
        auto it = botGot.find(kv.first);
        CHECK(it != botGot.end());
        if (it->second != kv.second)
            throw ft::Failure("bottom route mismatch src " + std::to_string(kv.first.first) + " dst " +
                             std::to_string(kv.first.second));
    }
}
