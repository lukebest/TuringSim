#ifndef MEMSIM_COC_COALESCE_BUFFER_H
#define MEMSIM_COC_COALESCE_BUFFER_H

#include "fabric/Kernel.h"
#include "fabric/Transaction.h"
#include "memsim/api/CocNodeIf.h"
#include "memsim/coc/CocConfig.h"
#include <cstdint>
#include <memory>
#include <vector>

namespace memsim {

enum class CocKind : std::uint8_t { Read, Write, AtomicStore, AtomicLoad };
inline bool isRead(CocKind k) { return k == CocKind::Read; }

// One request of a core, as the COC shell hands it to the coalesce buffer.
struct CocReq {
    std::uint64_t id = 0;         // COC-local, increasing in arrival order
    CocKind kind = CocKind::Read;
    std::uint64_t addr = 0;
    std::uint32_t size = 64;
    fabric::GlobalPortId requester; // core port that sent the REQ
    fabric::GlobalPortId home;      // HA the core addressed
    std::uint64_t upTag = 0;        // the core's transaction tag
    int ringPort = 0;               // COC ring port used for the responses
    int datSlot = -1;               // DAT sub-channel key of the core (-1: tag)
    fabric::Tick arrived = 0;       // delivery time at the COC
    std::uint64_t downId = 0;       // set by the buffer when the request is granted
    bool noAlloc = false;           // source streaming hint carried to the home
};
using CocReqPtr = std::shared_ptr<CocReq>;

// One request towards the home: a lock table entry (leader + merged
// members) or a bypassed single request.
struct DownReq {
    std::uint64_t id = 0;
    CocKind kind = CocKind::Read;
    std::uint64_t addr = 0;
    std::uint32_t size = 64;
    fabric::GlobalPortId home;
    bool bypass = false;
    bool noAlloc = false;
    std::vector<CocReqPtr> members; // members[0] is the leader
};
using DownReqPtr = std::shared_ptr<DownReq>;

// Scheduling / coalescing / rate limiting core of the COC. The COC shell
// (Coc) owns ports and the CHI handshakes; everything that decides when a
// request goes downstream and which requests share it sits behind this
// interface, so it can be replaced without touching the shell.
class ICoalesceBuffer {
  public:
    class Host {
      public:
        virtual ~Host() = default;
        // `req` joined `down` (as leader, merged member or bypass) at `when`;
        // writes and atomics get their upstream DBIDResp from here.
        virtual void onGrant(const CocReq &req, const DownReqPtr &down, fabric::Tick when) = 0;
        // `down` leaves the buffer towards the home at `when`. Read members
        // may still join it until it retires; write members may not.
        virtual void onIssue(const DownReqPtr &down, fabric::Tick when) = 0;
        // False while the IO port cannot take another request (3DIO back
        // pressure); the buffer retries on the next cycle.
        virtual bool canIssue() const { return true; }
        virtual bool canIssue(bool /*useSnp*/) const { return canIssue(); }
    };
    virtual ~ICoalesceBuffer() = default;

    // Whether push() may be called now (false = back-pressure the ring).
    virtual bool canAccept() const = 0;
    // Request delivered to the COC at `now`.
    virtual void push(CocReqPtr req, fabric::Tick now) = 0;
    // The home completed `downId` (last downstream response handled).
    virtual void retire(std::uint64_t downId, fabric::Tick now) = 0;
    virtual bool busy() const = 0;
    // Lock table occupancy: entries in use and the capacity they share. A source
    // flow control scheme reads this through the COC shell.
    virtual int lockUsed() const { return 0; }
    virtual int lockCapacity() const { return 0; }
};

// The default implementation (see CoalesceBuffer.cpp for the model).
std::unique_ptr<ICoalesceBuffer> makeCoalesceBuffer(const CocConfig &cfg, fabric::SimKernel &k,
                                                    ICoalesceBuffer::Host &host, CocCounters &ctr,
                                                    std::shared_ptr<const Interleaver> intlv = nullptr,
                                                    int topDie = -1);

} // namespace memsim

#endif
