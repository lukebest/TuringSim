// Spec 12top_2bot structural verification (docs/external_impl/01, 03, 05, 10):
// verifies exact instance counts, CS counts, ConnectPoints, swapMainRing,
// flit width, SLLC 19-cycle pipeline, 188 active HA / 376 DMC, and documents
// the known D2U port count gap (10 exported vs 16 spec, O13).
#include "endpoints/Endpoints.h"
#include "graphs/ring/MultiDieTopology.h"
#include "graphs/ring/MultiRingFabric.h"
#include "memsim/api/Interleave.h"
#include "memsim/homeagent/HaConfig.h"
#include "test_main.h"
#include "test_paths.h"
#include <string>
#include <utility>

using namespace fabric;

TEST(spec_12top_topology_and_instance_counts) {
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    CHECK_EQ(topo->dies.size(), std::size_t(14));
    CHECK_EQ(topo->bottomNcbwrFlitBytes, 0);
    CHECK_EQ(topo->sllc.pipelineLatency(), 19);
    CHECK_EQ(topo->sllc.datFlitBytes, 64);
    CHECK_EQ(topo->devicePorts.at("AIC").ghz, 1.5);
    CHECK_EQ(topo->devicePorts.at("AIC").txDatFlitsPerCycle, 1);
    CHECK_EQ(topo->devicePorts.at("AIC").rxDatFlitsPerCycle, 2);
    CHECK_EQ(topo->devicePorts.at("AIC").compDataFlitCost, 1);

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
            CHECK_EQ(d.mr->totalCs(), 870);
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

    // ESL bottom export now ships 16 D2U_SLLC ports (0x20..0x2f) per bottom die.
    CHECK_EQ(d2uPortsPerBotDie, 16);
}

namespace {

// Streams `n` back-to-back 256 B DAT transactions from `src` to `dst` (die 1)
// and returns the delivered rate in GB/s.
double datStreamGBps(std::uint32_t src, std::uint32_t dst, endpoints::Opcode op, int n) {
    struct Sink : TlmEndpoint {
        using TlmEndpoint::TlmEndpoint;
        std::vector<Tick> at;
        void onReceive(TxnPtr, Tick now) override { at.push_back(now); }
        bool busy() const override { return pendingSends() > 0; }
    };
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    ring::MultiRingFabric fab(topo, ring::Mechanisms::none());
    SimKernel k;
    fab.elaborate(k);
    NocPort *s = fab.port(GlobalPortId{1, src});
    NocPort *d = fab.port(GlobalPortId{1, dst});
    CHECK(s && d);
    endpoints::NodeSet nodes(fab);
    auto &tx = nodes.add<Sink>("tx");
    auto &rx = nodes.add<Sink>("rx");
    nodes.bind(tx, *s);
    nodes.bind(rx, *d);
    nodes.finalize(k);
    const int subs = s->info().subChannels[idx(Channel::DAT)];
    for (int i = 0; i < n; i++) {
        auto t = endpoints::makeTxn(Channel::DAT, op, s->info().id, d->info().id, static_cast<std::uint64_t>(i + 1), 256);
        t->subChannel = static_cast<std::uint8_t>(i % subs);
        tx.submit(std::move(t), 0);
    }
    k.runUntil([&] { return static_cast<int>(rx.at.size()) == n; }, nsToTicks(1e5));
    CHECK_EQ(rx.at.size(), static_cast<std::size_t>(n));
    return 256.0 * (n - 1) / ticksToNs(rx.at.back() - rx.at.front());
}

} // namespace

TEST(spec_12top_aic_port_bandwidth) {
    // One AIC CHI port: 2 read subchannels accept 2 CompData flits/cycle
    // (64 B x 2 x 1.5 GHz = 192 GB/s) and 1 write subchannel sends 1
    // NCBWrData flit/cycle (96 GB/s). Two ports per AIC: read 4, write 2.
    const std::uint32_t aic = 0x0, coc = 0x44;
    const double rd = datStreamGBps(coc, aic, endpoints::CompData, 200);
    const double wrIn = datStreamGBps(coc, aic, endpoints::NCBWrData, 200);
    const double wrOut = datStreamGBps(aic, coc, endpoints::NCBWrData, 200);
    std::cout << "   AIC port DAT: CompData in " << rd << " GB/s, NCBWrData in " << wrIn << " GB/s, out " << wrOut
              << " GB/s" << std::endl;
    CHECK(rd >= 192.0 * 0.97 && rd <= 192.0 * 1.03);
    CHECK(wrIn >= 96.0 * 0.97 && wrIn <= 96.0 * 1.03);
    CHECK(wrOut >= 96.0 * 0.97 && wrOut <= 96.0 * 1.03);
}

TEST(spec_12top_partition_selects_3dio) {
    // An address in partition 4 takes 3dio2 / 0x45 from die 1 (group A)
    // and 3dio25 / 0x42 from die 4 (group B). Die 8 and die 11 are the
    // same local choice on the other bottom die.
    const auto topo = ring::MultiDieTopology::load(ft::dataDir() + "/dv200_12top/system.cfg");
    ring::MultiRingFabric fab(topo, ring::Mechanisms::none());
    const auto intlv = memsim::makeInterleaver(
        memsim::MemParams::load(std::string(MEMSIM_DATA_DIR) + "/dv200_12top_daw.cfg"), 188);
    fab.setTopLinkSelect([intlv](int topDie, std::uint64_t addr, int &link, int &member) {
        const memsim::DawResult d = intlv->daw(addr, topDie);
        link = d.cobSuperPipeId;
        member = d.ioPortId;
        return true;
    });
    std::uint64_t addrD0 = 0, addrD7 = 0, addr25d = 0;
    for (std::uint64_t i = 0; i < 65536; ++i) {
        const std::uint64_t a = 0x90C0000000ULL + i * 512ULL;
        const auto d = intlv->daw(a);
        if (d.partitionId == 4 && d.haId < 94 && addrD0 == 0) addrD0 = a;
        if (d.partitionId == 4 && d.haId >= 94 && addrD7 == 0) addrD7 = a;
        if (d.haId == 185 && addr25d == 0) addr25d = a;
        if (addrD0 && addrD7 && addr25d) break;
    }
    CHECK(addrD0 != 0 && addrD7 != 0 && addr25d != 0);
    const GlobalPortId ha{0, 0x200};
    auto chosen = [&](int die, std::uint64_t a) {
        int rr = 0;
        const std::uint32_t port = fab.die(die).localTarget(0x0, ha, idx(Channel::REQ), rr, a);
        const ring::Bridge *b = fab.die(die).bridge(port);
        CHECK(b && b->gateway());
        return std::make_pair(port, b->gateway()->link().name());
    };
    const auto d1 = chosen(1, addrD0);
    const auto d4 = chosen(4, addrD0);
    const auto d8 = chosen(8, addrD7);
    const auto d11 = chosen(11, addrD7);
    const auto d1Rem = chosen(1, addr25d);
    CHECK_EQ(d1.first, 0x45u);
    CHECK_EQ(d1.second, std::string("3dio2"));
    CHECK_EQ(d4.first, 0x42u);
    CHECK_EQ(d4.second, std::string("3dio25"));
    CHECK_EQ(d8.first, 0x45u);
    CHECK_EQ(d8.second, std::string("3dio50"));
    CHECK_EQ(d11.first, 0x42u);
    CHECK_EQ(d11.second, std::string("3dio73"));
    CHECK_EQ(d1Rem.first, 0x41u);
    CHECK_EQ(d1Rem.second, std::string("3dio0"));
}
