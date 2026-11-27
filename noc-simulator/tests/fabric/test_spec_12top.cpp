// Spec 12top_2bot structural verification (docs/external_impl/01, 03, 05, 10):
// verifies exact instance counts, CS counts, ConnectPoints, swapMainRing,
// flit width, SLLC 19-cycle pipeline, 188 active HA / 376 DMC, and documents
// the known D2U port count gap (10 exported vs 16 spec, O13).
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/Interleave.h"
#include "memsim/homeagent/HaConfig.h"
#include "test_main.h"
#include "test_paths.h"

using namespace fabric;

TEST(spec_12top_topology_and_instance_counts) {
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    CHECK_EQ(topo->dies.size(), std::size_t(14));
    CHECK_EQ(topo->bottomNcbwrFlitBytes, 0);
    CHECK_EQ(topo->sllc.pipelineLatency(), 19);
    CHECK_EQ(topo->sllc.datFlitBytes, 64);

    int topDies = 0, botDies = 0;
    for (const auto &d : topo->dies) {
        if (d.topDie) {
            topDies++;
            CHECK_EQ(d.nocGHz, 2.5);
            CHECK_EQ(d.flitBytes, 64);
            CHECK_EQ(d.mr->totalCs(), 42);
        } else {
            botDies++;
            CHECK_EQ(d.nocGHz, 1.8);
            CHECK_EQ(d.flitBytes, 64);
            CHECK_EQ(d.mr->totalCs(), 840);
            CHECK_EQ(d.mr->connectPoints.size(), std::size_t(192));
            CHECK_EQ(d.mr->swapMainRings.size(), std::size_t(4));
            CHECK_EQ(d.mr->swapMainRings[0], 0);
            CHECK_EQ(d.mr->swapMainRings[1], 1);
            CHECK_EQ(d.mr->swapMainRings[2], 12);
            CHECK_EQ(d.mr->swapMainRings[3], 13);
        }
    }
    CHECK_EQ(topDies, 12);
    CHECK_EQ(botDies, 2);

    int dio3dLinks = 0, sllcLinks = 0;
    for (const auto &l : topo->links) {
        if (l.kind == ring::LinkKind::Dio3d) dio3dLinks++;
        else sllcLinks++;
    }
    CHECK_EQ(dio3dLinks, 96);
    CHECK_EQ(sllcLinks, 28);

    ring::MultiRingFabric fab(topo, ring::Mechanisms());
    // 120 AI Cores = 240 CA ring ports (20 per top die x 12 top dies).
    CHECK_EQ(fab.portsWithRole(Role::Requester).size(), std::size_t(240));
    // 192 HA ring ports (96 per bottom die; 188 active via DAW ha_table_file).
    CHECK_EQ(fab.portsWithRole(Role::Memory).size(), std::size_t(192));

    // Count COC ring ports (192 = 96 COC x 2 ring ports) and COC IO ports (96 = 1 per 3DIO).
    int cocRingPorts = 0, cocIoPorts = 0, d2uPortsPerBotDie = 0;
    for (const auto &d : topo->dies) {
        for (const auto &dev : d.mr->devices) {
            if (dev.deviceKind == ring::DeviceKind::COC) cocRingPorts++;
            if (d.id == 0 && dev.deviceKind == ring::DeviceKind::D2U) d2uPortsPerBotDie++;
        }
    }
    for (const auto &l : topo->links)
        if (l.kind == ring::LinkKind::Dio3d && l.ioPort.has_value()) cocIoPorts++;
    CHECK_EQ(cocRingPorts, 192);
    CHECK_EQ(cocIoPorts, 96);

    // 188 active HHAs x 2 DMCs = 376 DMCs.
    const auto dawParams = memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg");
    const memsim::Interleaver intlv(dawParams, 188);
    CHECK_EQ(intlv.hhaNum(), 188);
    CHECK_EQ(intlv.haPortsDie0().size(), std::size_t(94));
    CHECK_EQ(intlv.haPortsDie1().size(), std::size_t(94));
    const auto haCfg = memsim::HaConfig::from(memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_hha.cfg"));
    CHECK_EQ(intlv.hhaNum() * haCfg.dmcCount(), 376);

    // Known gap O13: ESL bottom export ships 10 D2U_SLLC ports (0x20..0x29) per bottom die vs spec 16.
    CHECK_EQ(d2uPortsPerBotDie, 10);
}
