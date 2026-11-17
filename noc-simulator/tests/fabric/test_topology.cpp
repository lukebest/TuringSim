// Static topology tests: DV200 counts (NOC_TOPOLOGY.md 3.4, adjusted to the
// real export) and routing properties.
#include "graphs/ring/MultiDieTopology.h"
#include "test_main.h"
#include "test_paths.h"
#include <set>

using namespace ring;

static std::shared_ptr<MultiDieTopology> dv200() {
    static auto t = MultiDieTopology::load(ft::dataDir() + "/dv200/system.cfg");
    return t;
}

TEST(dv200_die_counts) {
    auto t = dv200();
    CHECK_EQ(t->dies.size(), std::size_t(7));
    const MultiRing &b = *t->die(0).mr;
    CHECK_EQ(b.ringCnt, 28);
    CHECK_EQ(b.hRingCnt, 12);
    CHECK_EQ(b.totalCs(), 840);
    CHECK_EQ(static_cast<int>(b.devices.size()), 235);
    CHECK_EQ(b.deviceNiCount(), 438);
    CHECK_EQ(static_cast<int>(b.connectPoints.size()), 192);
    int k3dio = 0, ha = 0, d2d = 0, d2u = 0, stars = 0, x1 = 0, x2 = 0;
    for (auto &d : b.devices) {
        k3dio += d.deviceKind == DeviceKind::IO3D;
        ha += d.deviceKind == DeviceKind::HA;
        d2d += d.deviceKind == DeviceKind::D2D;
        d2u += d.deviceKind == DeviceKind::D2U;
        stars += d.deviceKind == DeviceKind::STARS;
        (d.legs.size() == 1 ? x1 : x2)++;
    }
    CHECK_EQ(k3dio, 96);
    CHECK_EQ(ha, 96);
    CHECK_EQ(d2d, 32);
    CHECK_EQ(d2u, 10);
    CHECK_EQ(stars, 1);
    CHECK_EQ(x1, 32);
    CHECK_EQ(x2, 203);
    // every top die shares one topology
    for (int d = 1; d <= 6; d++) {
        const MultiRing &tp = *t->die(d).mr;
        CHECK(&tp == t->die(1).mr.get());
        CHECK_EQ(tp.ringCnt, 2);
        CHECK_EQ(tp.totalCs(), 42);
        CHECK_EQ(static_cast<int>(tp.devices.size()), 36);
    }
    CHECK_EQ(t->links.size(), std::size_t(48));
}

TEST(dv200_ring_latency_totals) {
    const MultiRing &b = *dv200()->die(0).mr;
    // Sum of CC link latencies per ring (the reference oneCycleLatency).
    for (int r = 0; r < 12; r++) CHECK_EQ(b.rings[r][3].oneCycleLatency, 80);
    CHECK_EQ(b.rings[12][3].oneCycleLatency, 106);
    CHECK_EQ(b.rings[13][3].oneCycleLatency, 106);
    for (int r = 14; r < 26; r++) CHECK_EQ(b.rings[r][3].oneCycleLatency, 102);
    CHECK_EQ(b.rings[26][3].oneCycleLatency, 108);
    const MultiRing &tp = *dv200()->die(1).mr;
    CHECK_EQ(tp.rings[0][3].oneCycleLatency, 42);
    CHECK_EQ(tp.rings[0][3].etagReserveCycle, 10);
    CHECK_EQ(b.rings[0][3].etagReserveCycle, 0);
}

TEST(dv200_bottom_routes_reachable) {
    const MultiRing &b = *dv200()->die(0).mr;
    // The reference router only builds 0-hop, H<->V 1-hop and DV200-whitelisted
    // V-H-V 2-hop routes, so same-kind pairs across ring pairs (3DIO<->3DIO,
    // HA<->HA, ...) and 3DIO<->STARS are not generated. Every pair that carries
    // DV200 traffic must be reachable on every channel: 3DIO<->HA and
    // HA<->D2D/D2U/STARS. Paths cross at most two ConnectPoints.
    auto needed = [](DeviceKind a, DeviceKind c) {
        auto io = [](DeviceKind k) {
            return k == DeviceKind::IO3D || k == DeviceKind::D2D || k == DeviceKind::D2U ||
                   k == DeviceKind::STARS;
        };
        return (a == DeviceKind::HA && io(c)) || (c == DeviceKind::HA && io(a));
    };
    std::vector<std::uint32_t> ports;
    for (auto &d : b.devices) ports.push_back(d.portId);
    int checked = 0;
    for (std::size_t i = 0; i < ports.size(); i += 3)
        for (std::size_t j = 0; j < ports.size(); j += 2) {
            DeviceKind a = b.kindOf(ports[i]), c = b.kindOf(ports[j]);
            if (!needed(a, c)) continue;
            for (int ch = 0; ch < 4; ch++) {
                const Route &r = b.route(static_cast<Channel>(ch), ports[i], ports[j]);
                CHECK(r.reachable);
                for (auto &p : r.paths) {
                    CHECK(p.size() == 2 || p.size() == 4 || p.size() == 6);
                    for (std::size_t k = 1; k + 1 < p.size(); k += 2) {
                        // consecutive CP endpoints are a ConnectPoint pair: one H, one V
                        CHECK(b.isH(p[k].ring) != b.isH(p[k + 1].ring));
                    }
                }
                checked++;
            }
        }
    CHECK(checked > 100);
}

TEST(dv200_top_routes) {
    const MultiRing &t = *dv200()->die(1).mr;
    // AIC on ring 0 reaches its COC group on both rings (group target).
    const Route &r = t.route(Channel::REQ, 0x0, 0x40);
    CHECK(r.reachable);
    std::set<int> rings;
    for (auto &p : r.paths) rings.insert(p.back().ring);
    CHECK(rings.count(0) == 1);
    // AIC on ring 1 to COC 0x40 (ring 0) goes through the group member 0x41.
    const Route &r2 = t.route(Channel::REQ, 0x1, 0x40);
    CHECK(r2.reachable);
    for (auto &p : r2.paths) CHECK_EQ(p.size(), std::size_t(2));
}

TEST(port_config_rules) {
    const MultiRing &b = *dv200()->die(0).mr;
    auto cc = b.portConfigs.at(ft::dataDir() + "/dv200/parameter_AI_bottom/ring_cfg/port_ChangeRing_cc.toml");
    CHECK_EQ((*cc)[Channel::DAT].l1SwapDirection, 0);
    CHECK_EQ((*cc)[Channel::DAT].maxSplitNum, 1);
    CHECK_EQ((*cc)[Channel::REQ].maxSplitNum, 2);
    CHECK_EQ((*cc)[Channel::REQ].outBufDepth, 15);
    CHECK_EQ((*cc)[Channel::REQ].outLatency, 4);
    CHECK_EQ((*cc)[Channel::REQ].itagThreshold, 100); // not set -> reference default
    CHECK_THROWS(PortConfig::fromToml(TomlDoc::parseString("[common]\nbogusKey = 1\n"), "x"));
    CHECK_THROWS(PortConfig::fromToml(
        TomlDoc::parseString("[common]\ninsertAfterRemoval = true\nl1SwapEn = true\nmaxSplitNum = 1\nl1SwapDirection = 2\n"),
        "x"));
}
