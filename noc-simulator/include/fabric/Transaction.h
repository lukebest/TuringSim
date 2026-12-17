#ifndef FABRIC_TRANSACTION_H
#define FABRIC_TRANSACTION_H

#include "fabric/Time.h"
#include <cstdint>
#include <memory>
#include <string>

namespace fabric {

// CHI-style message classes. Every fabric carries all four; a fabric may map
// several of them onto the same physical network (see GraphFabric).
enum class Channel : std::uint8_t { REQ = 0, RSP = 1, SNP = 2, DAT = 3 };
constexpr int kChannelCount = 4;
inline int idx(Channel c) { return static_cast<int>(c); }
inline const char *channelName(Channel c) {
    static const char *names[] = {"REQ", "RSP", "SNP", "DAT"};
    return names[idx(c)];
}

// Globally unique endpoint address: die (or chip partition) + port id that is
// unique inside the die. Fabrics without dies use die 0.
struct GlobalPortId {
    int die = -1;
    std::uint32_t port = 0;
    bool valid() const { return die >= 0; }
    bool operator==(const GlobalPortId &o) const { return die == o.die && port == o.port; }
    bool operator!=(const GlobalPortId &o) const { return !(*this == o); }
    bool operator<(const GlobalPortId &o) const {
        return die != o.die ? die < o.die : port < o.port;
    }
    std::string str() const;
};

// The unit a node hands to the NoC and receives back. The NoC never looks at
// `opcode`/`tag`/`payload`; they belong to the node protocol. The NoC splits a
// transaction into flits internally (DAT by sizeBytes / fabric flit size, all
// other channels one flit) and delivers it once every flit has arrived.
struct Transaction {
    std::uint64_t id = 0;     // unique per simulation (Fabric::newTxnId)
    std::uint64_t tag = 0;    // node-defined correlation id (e.g. CHI TxnID)
    GlobalPortId src;         // originating endpoint
    GlobalPortId dst;         // final endpoint
    Channel channel = Channel::REQ;
    std::uint8_t subChannel = 0;
    std::uint16_t opcode = 0;
    std::uint32_t sizeBytes = 0; // payload size; only DAT uses it for flit count
    std::uint32_t reqSizeBytes = 0; // request byte size for REQ/SNP tracing
    std::uint64_t addr = 0;      // byte address (populated for REQ/SNP)
    bool traceZeroSize = false;  // ESL D2D SNP quirk: size reported as 0 in trace
    GlobalPortId traceSrc;       // optional trace srcid override (e.g. AIC write passthrough)
    std::shared_ptr<void> payload; // node-private

    // Congestion level (0 free .. 3 heavy) written by the fabric. Nodes may
    // use it for throttling; the fabric never throttles because of it.
    std::uint8_t cbusy = 0;

    // Independent signal fields for srcfc_dfw (do not interfere with cbusy).
    static constexpr std::uint8_t kDfwSrcNone = 0;
    static constexpr std::uint8_t kDfwSrcCocL15 = 3;
    std::uint8_t dfwLevel = 0; // 0..3 owed-beat level stamped by 3DIO top-side
    std::uint8_t dfwSrc = 0;   // kDfwSrcCocL15 when served from COC L1.5
    std::uint8_t lockLevel = 0; // 0..3 COC lock-table occupancy level stamped upstream
    bool vringDetour = false;  // set on forward PG D2D V-ring detour, persists across die crossing

    // ringGrant: credits consumed by this transaction's flits at the source
    // die, still to be returned when those flits reach the destination die.
    std::uint16_t grantCount = 0;

    // Timestamps in picoseconds (-1 = not reached).
    Tick created = -1;   // node created it
    Tick injected = -1;  // first flit accepted by the fabric
    Tick delivered = -1; // handed to the destination sink

    // Fabric statistics (filled while in flight).
    std::uint32_t ringChanges = 0;
    std::uint32_t ejectFails = 0;
    std::uint32_t dieCrossings = 0;
    std::uint32_t deflections = 0;
};

using TxnPtr = std::shared_ptr<Transaction>;

} // namespace fabric

#endif
