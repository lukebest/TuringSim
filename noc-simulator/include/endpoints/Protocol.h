#ifndef ENDPOINTS_PROTOCOL_H
#define ENDPOINTS_PROTOCOL_H

#include "fabric/Transaction.h"
#include <cstdint>
#include <memory>

// Minimal CHI-like read/write protocol shared by the reference endpoints.
// Read : REQ(ReadNoSnp)  -> DAT(CompData, size bytes)
// Write: REQ(WriteNoSnp) -> RSP(DBIDResp) -> DAT(NCBWrData, size) -> RSP(Comp)
// Atomic store: as Write with REQ(AtomicStore).
// Atomic load : REQ(AtomicLoad) -> RSP(DBIDResp) -> DAT(NCBWrData, size) -> DAT(CompData, size);
//               the NCBWrData carries a ReqInfo with kind == AtomicLoad.
// Real node models are free to use their own opcodes and payloads; the fabric
// never interprets them.
namespace endpoints {

enum Opcode : std::uint16_t {
    ReadNoSnp = 1,
    WriteNoSnp = 2,
    CompData = 3,
    DBIDResp = 4,
    NCBWrData = 5,
    Comp = 6,
    AtomicStore = 7,
    AtomicLoad = 8,
    ReadShared = 9,      // ESL REQ 0x001 (D2D proxy read)
    ReadOnce = 10,       // ESL REQ 0x003
    MakeUnique = 11,     // ESL REQ 0x00c (D2D proxy write)
    WriteNoSnpFull = 12, // ESL REQ 0x01d
    CompAck = 13,        // ESL RSP 0x102
    CompDBIDResp = 14,   // ESL RSP 0x105
    RespSepData = 15,    // ESL RSP 0x10a (D2D proxy read rsp)
    WriteBackFull = 16,  // ESL REQ 0x01b (D2D dirty eviction)
};

enum class ReqKind : std::uint8_t { Unspecified, Read, Write, AtomicStore, AtomicLoad };

struct ReqInfo {
    std::uint64_t requestId = 0; // requester-local id
    std::uint32_t size = 64;
    fabric::Tick issued = -1;    // first REQ handed to the fabric
    ReqKind kind = ReqKind::Unspecified;
    int datSlot = -1;            // DAT sub-channel key for the data response (-1: use the tag)
    std::uint64_t addr = 0;      // byte address of the access (for address-aware nodes, e.g. the COC)
    fabric::GlobalPortId origRequester; // original COC IO port for D2D DMT/DCT direct data
    fabric::GlobalPortId remoteHome;    // actual home HA when routed via local proxy HA
    std::uint64_t origTag = 0;          // original COC downstream tag for D2D DMT/DCT
    bool noAlloc = false;               // source hint: serve this streaming read without allocating L2
};

inline fabric::TxnPtr makeTxn(fabric::Channel ch, Opcode op, const fabric::GlobalPortId &src,
                              const fabric::GlobalPortId &dst, std::uint64_t tag, std::uint32_t size,
                              std::shared_ptr<void> payload = nullptr) {
    auto t = std::make_shared<fabric::Transaction>();
    t->channel = ch;
    t->opcode = op;
    t->src = src;
    t->dst = dst;
    t->tag = tag;
    t->sizeBytes = ch == fabric::Channel::DAT ? size : 0;
    t->reqSizeBytes = (ch == fabric::Channel::REQ || ch == fabric::Channel::SNP) ? size : 0;
    t->payload = std::move(payload);
    return t;
}

inline fabric::TxnPtr makeTxn(fabric::Channel ch, Opcode op, const fabric::GlobalPortId &src,
                              const fabric::GlobalPortId &dst, std::uint64_t tag, std::uint32_t size,
                              std::shared_ptr<ReqInfo> info) {
    auto t = makeTxn(ch, op, src, dst, tag, size, std::static_pointer_cast<void>(info));
    if (info) {
        t->addr = info->addr;
        if (t->reqSizeBytes == 0 && (ch == fabric::Channel::REQ || ch == fabric::Channel::SNP))
            t->reqSizeBytes = info->size;
    }
    return t;
}

} // namespace endpoints

#endif
