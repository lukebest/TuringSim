#include "fabric/FlitTrace.h"
#include <cstdio>
#include <filesystem>
#include <stdexcept>

namespace fabric {

namespace {
constexpr std::size_t kIoBufBytes = 1 << 20; // 1 MiB buffered I/O per stream

std::FILE *openCsv(const std::filesystem::path &path, std::vector<char> &buf, const char *header) {
    std::FILE *fp = std::fopen(path.c_str(), "wb");
    if (!fp) throw std::runtime_error("FlitTrace: cannot open " + path.string());
    buf.resize(kIoBufBytes);
    std::setvbuf(fp, buf.data(), _IOFBF, buf.size());
    std::fputs(header, fp);
    return fp;
}
} // namespace

FlitTrace::FlitTrace(const std::string &dir, double winStartNs, double winEndNs)
    : winStartNs_(winStartNs), winEndNs_(winEndNs) {
    std::filesystem::path root(dir);
    std::filesystem::create_directories(root);
    flitFp_ = openCsv(root / "flit.csv", flitBuf_,
                      "time_ns,die,ring,channel,kind,opcode,size_bytes,srcid,tgtid,txnid,flitid,addr,bridge,"
                      "ha_id,ha_pipe_id,partition_id,cob_super_pipe_id,cob_ring_port_idx,"
                      "coc_local_set_id,hha_bank,l3t_cq_id,io_port_id\n");
    pkgFp_ = openCsv(root / "pkg.csv", pkgBuf_,
                     "time_ns,die,channel,opcode,size_bytes,srcid,tgtid,txnid,flitid,addr\n");
    excFp_ = openCsv(root / "exc.csv", excBuf_,
                     "time_ns,devtype,die,port,srcid,txnid,size_bytes\n");
    hopFp_ = openCsv(root / "hop.csv", hopBuf_,
                     "time_ns,die,ring,cs,dir,channel,txnid,flitid,srcid,tgtid\n");
}

FlitTrace::~FlitTrace() {
    flush();
    if (flitFp_) std::fclose(flitFp_);
    if (pkgFp_) std::fclose(pkgFp_);
    if (excFp_) std::fclose(excFp_);
    if (hopFp_) std::fclose(hopFp_);
}

void FlitTrace::flush() {
    if (flitFp_) std::fflush(flitFp_);
    if (pkgFp_) std::fflush(pkgFp_);
    if (excFp_) std::fflush(excFp_);
    if (hopFp_) std::fflush(hopFp_);
}

const char *FlitTrace::lowerChannel(Channel ch) {
    static const char *kNames[] = {"req", "rsp", "snp", "dat"};
    return kNames[idx(ch)];
}

int FlitTrace::eslOpcode(Channel ch, std::uint16_t rawOp) {
    if (ch == Channel::SNP) return 0;
    // Map endpoints::Opcode values into ESL (chn<<8 | op) space.
    switch (rawOp) {
    case 1:  return 4;           // ReadNoSnp -> 0x004
    case 2:  return 29;          // WriteNoSnp -> 0x01d (WriteNoSnpFull)
    case 3:  return (4 << 8) | 4; // CompData -> 0x404 (1028)
    case 4:  return (1 << 8) | 5; // DBIDResp -> 0x105 (261)
    case 5:  return (4 << 8) | 3; // NCBWrData -> 0x403 (1027)
    case 6:  return (1 << 8) | 4; // Comp -> 0x104 (260)
    case 7:  return 29;          // AtomicStore -> 0x01d
    case 8:  return 4;           // AtomicLoad -> 0x004
    case 9:  return 1;           // ReadShared / D2D Read -> 0x001
    case 10: return 3;           // ReadOnce -> 0x003
    case 11: return 12;          // MakeUnique / D2D Write -> 0x00c
    case 12: return 29;          // WriteNoSnpFull -> 0x01d
    case 13: return (1 << 8) | 2; // CompAck -> 0x102 (258)
    case 14: return (1 << 8) | 5; // CompDBIDResp -> 0x105 (261)
    case 15: return (1 << 8) | 10; // RespSepData / D2D Rsp -> 0x10a (266)
    case 16: return 27;          // WriteBackFull -> 0x01b
    default: return static_cast<int>(rawOp);
    }
}

void FlitTrace::recordDevIn(Tick now, int die, int bridgeLegs, std::uint32_t bridgePort,
                            const Transaction &txn, std::uint64_t flitId) {
    const double ns = ticksToNs(now);
    if (!inWindow(ns)) return;

    const char *chStr = lowerChannel(txn.channel);
    const int op = eslOpcode(txn.channel, txn.opcode);
    const std::uint32_t srcid = eslNodeId(txn.traceSrc.valid() ? txn.traceSrc : txn.src);
    const std::uint32_t tgtid = eslNodeId(txn.dst);
    const std::uint32_t globalBridge = (static_cast<std::uint32_t>(die) << 16) | (bridgePort & 0xFFFFu);
    const std::uint32_t sz =
        (txn.channel == Channel::REQ || txn.channel == Channel::SNP) ? (txn.traceZeroSize ? 0u : txn.reqSizeBytes) : 0u;
    const std::uint64_t addr = (txn.channel == Channel::REQ || txn.channel == Channel::SNP) ? txn.addr : 0ULL;

    char line[512];
    int n = 0;
    if (txn.channel == Channel::REQ && routeLookup_ && addr != 0) {
        const TraceRouteInfo r = routeLookup_(addr);
        if (r.valid) {
            n = std::snprintf(line, sizeof(line),
                              "%.2f,%d,-1,%s,DEV_IN,%d,%u,%u,%u,%llu,%llu,0x%llx,"
                              "ManyRing_0_0_%d_1x%dbridge_0x%x,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                              ns, die, chStr, op, sz, srcid, tgtid,
                              static_cast<unsigned long long>(txn.tag),
                              static_cast<unsigned long long>(flitId),
                              static_cast<unsigned long long>(addr),
                              die, bridgeLegs, globalBridge,
                              r.haId, r.haPipeId, r.partitionId, r.cobSuperPipeId, r.cobRingPortIdx,
                              r.cocLocalSetId, r.hhaBank, r.l3tCqId, r.ioPortId);
        }
    }
    if (n <= 0) {
        n = std::snprintf(line, sizeof(line),
                          "%.2f,%d,-1,%s,DEV_IN,%d,%u,%u,%u,%llu,%llu,0x%llx,"
                          "ManyRing_0_0_%d_1x%dbridge_0x%x,,,,,,,,,\n",
                          ns, die, chStr, op, sz, srcid, tgtid,
                          static_cast<unsigned long long>(txn.tag),
                          static_cast<unsigned long long>(flitId),
                          static_cast<unsigned long long>(addr),
                          die, bridgeLegs, globalBridge);
    }
    if (n > 0) std::fwrite(line, 1, static_cast<std::size_t>(n), flitFp_);

    const int pn = std::snprintf(line, sizeof(line), "%.2f,%d,%s,%d,%u,%u,%u,%llu,%llu,0x%llx\n",
                                 ns, die, chStr, op, sz, srcid, tgtid,
                                 static_cast<unsigned long long>(txn.tag),
                                 static_cast<unsigned long long>(flitId),
                                 static_cast<unsigned long long>(addr));
    if (pn > 0) std::fwrite(line, 1, static_cast<std::size_t>(pn), pkgFp_);
}

void FlitTrace::recordRingEvent(Tick now, int die, int ring, const char *kind,
                                const Transaction &txn, std::uint64_t flitId) {
    const double ns = ticksToNs(now);
    if (!inWindow(ns)) return;

    char line[256];
    const int n = std::snprintf(line, sizeof(line),
                                "%.2f,%d,%d,%s,%s,%d,0,%u,%u,%llu,%llu,0x0,,,,,,,,,,\n",
                                ns, die, ring, lowerChannel(txn.channel), kind,
                                eslOpcode(txn.channel, txn.opcode),
                                eslNodeId(txn.traceSrc.valid() ? txn.traceSrc : txn.src), eslNodeId(txn.dst),
                                static_cast<unsigned long long>(txn.tag),
                                static_cast<unsigned long long>(flitId));
    if (n > 0) std::fwrite(line, 1, static_cast<std::size_t>(n), flitFp_);
}

void FlitTrace::recordExc(Tick now, int devType, int die, std::uint32_t port,
                          const Transaction &txn, std::uint32_t bytes) {
    const double ns = ticksToNs(now);
    if (!inWindow(ns)) return;

    char line[192];
    const int n = std::snprintf(line, sizeof(line), "%.2f,%d,%d,0x%x,%u,%llu,%u\n",
                                ns, devType, die, port,
                                eslNodeId(txn.traceSrc.valid() ? txn.traceSrc : txn.src),
                                static_cast<unsigned long long>(txn.tag),
                                bytes);
    if (n > 0) std::fwrite(line, 1, static_cast<std::size_t>(n), excFp_);
}

void FlitTrace::recordHop(Tick now, int die, int ring, int cs, int dir,
                          const Transaction &txn, std::uint64_t flitId) {
    const double ns = ticksToNs(now);
    if (!inWindow(ns)) return;

    char line[192];
    const int n = std::snprintf(
        line, sizeof(line), "%.2f,%d,%d,%d,%d,%s,%llu,%llu,%u,%u\n",
        ns, die, ring, cs, dir, lowerChannel(txn.channel),
        static_cast<unsigned long long>(txn.tag),
        static_cast<unsigned long long>(flitId),
        eslNodeId(txn.traceSrc.valid() ? txn.traceSrc : txn.src),
        eslNodeId(txn.dst));
    if (n > 0) std::fwrite(line, 1, static_cast<std::size_t>(n), hopFp_);
}

} // namespace fabric
