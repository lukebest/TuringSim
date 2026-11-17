#ifndef ENDPOINTS_PROTOCOL_H
#define ENDPOINTS_PROTOCOL_H

#include "fabric/Transaction.h"
#include <cstdint>
#include <memory>

// Minimal CHI-like read/write protocol shared by the reference endpoints.
// Read : REQ(ReadNoSnp)  -> DAT(CompData, size bytes)
// Write: REQ(WriteNoSnp) -> RSP(DBIDResp) -> DAT(NCBWrData, size) -> RSP(Comp)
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
};

struct ReqInfo {
    std::uint64_t requestId = 0; // requester-local id
    std::uint32_t size = 64;
    fabric::Tick issued = -1;    // first REQ handed to the fabric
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
    t->payload = std::move(payload);
    return t;
}

} // namespace endpoints

#endif
