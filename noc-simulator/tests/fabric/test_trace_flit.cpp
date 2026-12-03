// Tests of TraceFlitProtocol: the model's per-flit trace formats (NOC_FLIT_PKT
// and NOC_FLITSET DEV_IN rows) and the bridge-name -> device-port mapping.
#include "TraceFlitProtocol.h"
#include "memsim/interleave/InterleaveConfig.h"
#include "graphs/ring/MultiDieTopology.h"
#include "test_main.h"
#include "test_paths.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

using TraceFlitProtocol = ::TraceFlitProtocol;

namespace {

std::string tempFile(const std::string &name, const std::string &body) {
    const std::string path = "/tmp/noc_trace_flit_test_" + name + ".csv";
    std::ofstream out(path);
    out << body;
    out.close();
    return path;
}

}  // namespace

TEST(trace_flit_bridge_name_to_device) {
    using P = TraceFlitProtocol;
    CHECK_EQ(P::bridgeNameToNode("ManyRing_0_0_0_1x2bridge_0x280"), std::string("die0.Generic.0x280"));
    CHECK_EQ(P::bridgeNameToNode("ManyRing_0_0_7_1x1bridge_0x70012"), std::string("die7.Generic.0x70012"));
    CHECK_EQ(P::bridgeNameToNode("ManyRing_0_1_3_bridge_0x0"), std::string("die3.Generic.0x0"));
    CHECK_EQ(P::bridgeNameToNode("not_a_bridge"), std::string(""));
    CHECK_EQ(P::bridgeNameToNode(""), std::string(""));
}

TEST(trace_flit_pkt_line) {
    // NOC_FLIT_PKT: ns,chip,die,bridge,channel,sub,portId,flitID,opcode,size,addr,srcid,tgtid,txnid,qos
    TraceFlitProtocol::Flit f;
    std::string why;
    const bool ok = TraceFlitProtocol::parseLine(
        "230.0,0,0,ManyRing_0_0_0_1x2bridge_0x25c,3,1,604,1028,0,0,604,640,0,15,7", 1, f, why);
    CHECK(ok);
    CHECK_EQ(why, std::string(""));
    CHECK_EQ(f.chip, 0);
    CHECK_EQ(f.die, 0);
    CHECK_EQ(f.channel, 3);
    CHECK_EQ(f.sub, 1);
    CHECK_EQ(f.portId, 604u);
    CHECK_EQ(f.flitId, 1028ull);
    CHECK_EQ(f.key, 1ull);  // trace position: flitID is not unique in the export
    CHECK_EQ(f.addr, 604ull);
    CHECK_EQ(f.srcId, 640);
    CHECK_EQ(f.tgtId, 0);
    CHECK_EQ(f.txnId, 15);
    CHECK_EQ(f.name, std::string("ManyRing_0_0_0_1x2bridge_0x25c"));
    CHECK(why.find("line") == std::string::npos);
}

TEST(trace_flit_flitset_dev_in_row) {
    // NOC_FLITSET kind-10 (DEV_IN) rows: ns,chip,die,ring,channel,sub,csId,kind,
    // dir,argA,argB,opcode,size,addr,srcid,tgtid,txnid,name
    TraceFlitProtocol::Flit f;
    std::string why;
    CHECK(TraceFlitProtocol::parseLine("24.64,0,0,-1,0,0,-1,10,-1,4294967295,0,4,7,550292684800,640,604,0,"
                                       "ManyRing_0_0_0_1x2bridge_0x280",
                                       1, f, why));
    CHECK_EQ(f.channel, 0);
    CHECK_EQ(f.opcode, 4);
    CHECK_EQ(f.size, 7u);
    CHECK_EQ(f.addr, 550292684800ull);
    CHECK_EQ(f.flitId, 0ull);
    CHECK_EQ(f.key, 1ull);
    CHECK_EQ(f.name, std::string("ManyRing_0_0_0_1x2bridge_0x280"));

    // A ring event (kind != 10) repeats a flit's route and is not a row.
    TraceFlitProtocol::Flit g;
    CHECK(!TraceFlitProtocol::parseLine("24.64,0,0,0,0,0,0,2,0,1,2,4,7,0,0,0,0,", 2, g, why));
    CHECK_EQ(why, std::string(""));
}

TEST(trace_flit_malformed) {
    TraceFlitProtocol::Flit f;
    std::string why;
    CHECK(!TraceFlitProtocol::parseLine("1,2,3", 7, f, why));
    CHECK(why.find("line 7") != std::string::npos);
    CHECK(!TraceFlitProtocol::parseLine("24.64,0,0,ManyRing_0_0_0_1x2bridge_0x280,9,0,640,0,4,7,0,0,0,0,15", 8, f, why));
    CHECK(why.find("channel") != std::string::npos);
    CHECK(!TraceFlitProtocol::parseLine("24.64,0,0,ManyRing_0_0_0_1x2bridge_0x280,0,0,640,x,4,7,0,0,0,0,15", 9, f, why));
    CHECK(why.find("column 7") != std::string::npos);
    CHECK(!TraceFlitProtocol::parseLine("-1.0,0,0,ManyRing_0_0_0_1x2bridge_0x280,0,0,640,1,4,7,0,0,0,0,15", 10, f, why));
    CHECK(why.find("negative") != std::string::npos);
}

TEST(trace_flit_load_orders_by_time_and_skips_headers) {
    const std::string body =
        "# ns,chip,die,bridge,channel,sub,portId,flitID,opcode,size,addr,srcid,tgtid,txnid,qos\n"
        "10.0,0,0,ManyRing_0_0_0_1x2bridge_0x280,0,0,640,1,4,7,0,0,0,1,15\n"
        "20.5,0,0,ManyRing_0_0_0_1x2bridge_0x25c,3,0,604,2,1028,0,0,604,640,0,15\n";
    const std::string path = tempFile("load", body);
    auto rows = TraceFlitProtocol::loadTrace(path, -1, -1);
    CHECK_EQ(rows.size(), 2u);
    CHECK_EQ(rows[0].ns, 10.0);
    CHECK_EQ(rows[1].ns, 20.5);
    std::remove(path.c_str());
}

TEST(trace_flit_params) {
    const auto p = TraceFlitProtocol::parseParams("trace=/tmp/a.csv channel=HA mem=cycle memNs=12.5 maxNs=99 limit=7");
    CHECK_EQ(p.traceFile, std::string("/tmp/a.csv"));
    CHECK_EQ(p.channelNode, std::string("HA"));
    CHECK_EQ(p.mem, std::string("cycle"));
    CHECK_EQ(p.memNs, 12.5);
    CHECK_EQ(p.maxNs, 99.0);
    CHECK_EQ(p.limit, 7);
    bool threw = false;
    try {
        TraceFlitProtocol::parseParams("channel=HA");
    } catch (const std::exception &) {
        threw = true;
    }
    CHECK(threw);
    threw = false;
    try {
        TraceFlitProtocol::parseParams("trace=/tmp/a.csv mem=none extra=1");
    } catch (const std::exception &) {
        threw = true;
    }
    CHECK(threw);
}

TEST(trace_flit_daw_cfg_args) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "trace_daw_cfg";
    fs::create_directories(dir);
    std::ofstream(dir / "daw.cfg")
        << "InstSpace ( 0x600000000, 0x61fffffff )\n"
        << "hha_intlv_mode 4\nhha_intlv_mod_bits 0\nHApartitionNum 16\n"
        << "ipoly_bit_config_begin\n"
        << "    0 8 12 13 14 18 21 23\n"
        << "    1 9 13 14 15 19 22\n"
        << "ipoly_bit_config_end\n"
        << "Cube_DAW_entry (HHA, 0, HA, CHIP, 2, 0x200000000000000, 0x200000000000004, 0x0, 188, 0x200 0x201)\n"
        << "3Dio_link_connect 0 0 1 0 0 0\n";
    auto p = TraceFlitProtocol::dawCfgParams((dir / "daw.cfg").string());
    CHECK_EQ(p.str("hha_intlv_mode", ""), std::string("4"));
    CHECK_EQ(p.str("HApartitionNum", ""), std::string("16"));
    CHECK_EQ(p.str("ipoly_bit_config_0", ""), std::string("8,12,13,14,18,21,23"));
    CHECK(!p.has("InstSpace"));
    CHECK(!p.has("3Dio_link_connect"));
    CHECK(!p.has("Cube_DAW_entry"));
}

// export_dv200_6top_1bot/parameter_base/msd.cfg: the windows of the HA decide
// address linearization (address - base) and the permutation window size.
TEST(trace_flit_msd_cfg_windows) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "trace_msd_cfg";
    fs::create_directories(dir / "parameter_base");
    std::ofstream(dir / "parameter_base/msd.cfg")
        << "msd_window_cnt            = 3;\n"
        << "msd_window_enable         = 0x3fff;\n"
        << "# msd_window_base_addr_list = (0x0, 0x0);\n"
        << "msd_window_base_addr_list = (0x8000000000,0xC000000000,0x0);\n"
        << "msd_window_size_list      = (0x1800000000,0x600000000,0x600000000);\n";
    std::ofstream(dir / "parameter_base/daw.cfg") << "interleave_log_size 9\n";
    auto p = TraceFlitProtocol::dawCfgParams((dir / "parameter_base/daw.cfg").string());
    CHECK_EQ(p.str("msd_window", ""),
             std::string("549755813888,103079215104;824633720832,25769803776;0,25769803776"));
    const auto c = memsim::InterleaveConfig::from(p, 96);
    CHECK_EQ(c.windowSizeMsb, 34);
    CHECK_EQ(c.windowOf(0xC000001000ULL), 1);
    CHECK_EQ(c.windowOf(0x8880000000ULL), 0);
    const auto w = memsim::InterleaveConfig::from(memsim::MemParams::parse("msd_window=0,0x1000000000"), 96);
    CHECK_EQ(w.windowOf(0x800), 0);
    CHECK_EQ(w.windowOf(0xFFFFFFF00ULL), 0);
    CHECK_EQ(w.windowOf(0x1000000000ULL), -1);
}
