#ifndef FABRIC_DIE_LINK_H
#define FABRIC_DIE_LINK_H

#include "fabric/Kernel.h"
#include "fabric/Stats.h"
#include "fabric/Transaction.h"
#include <ostream>
#include <string>

namespace fabric {

// One CHI flit on a die-to-die link. A transaction crosses as `total` flits
// (DAT: ceil(sizeBytes / link flit bytes), every other channel 1), sent in
// seq order on the transaction's (channel, subChannel). `bytes` is the DAT
// payload carried by this flit (0 for the other channels).
struct LinkFlit {
    TxnPtr txn;
    std::uint32_t seq = 0, total = 1;
    std::uint32_t bytes = 0;
    std::uint8_t cbusy = 0;    // 0..3, raised by the link, never lowered
    std::uint8_t dfwLevel = 0; // 0..3, independent srcfc_dfw level from 3DIO DioMonitor
};

// NoC side of one link port (implemented by the fabric). Only called from
// the link's evaluate() phase.
class LinkPeer {
  public:
    virtual ~LinkPeer() = default;
    // Flits the NoC side can take right now on (ch, sub).
    virtual int credits(Channel ch, int sub) const = 0;
    // Hand over one flit; only allowed while credits(ch, sub) > 0.
    virtual void accept(LinkFlit f, Tick now) = 0;
    // Static cost from this port into the NoC towards dst; < 0 = unreachable.
    virtual double costTo(const GlobalPortId &dst, Channel ch) const = 0;
};

// Link side of one link port. Only called from the NoC's commit() phase.
// Credit semantics as NocPort: send() consumes one credit of (ch, sub), the
// flit becomes visible to the link on its first clock edge strictly after
// `now`; the link returns the credit once the flit has left its rx buffer.
class LinkPort {
  public:
    virtual ~LinkPort() = default;
    virtual int credits(Channel ch, int sub) const = 0;
    virtual void send(LinkFlit f, Tick now) = 0;
    virtual void bind(LinkPeer *peer) = 0;
};

// A die-to-die link (3DIO or SLLC). Ports 0..srcPorts()-1 are side A (e.g.
// TOP die for 3DIO), srcPorts()..portCount()-1 are side B (e.g. BOTTOM die
// for 3DIO). Every port must be bound to a LinkPeer before elaborate().
class DieLink {
  public:
    virtual ~DieLink() = default;
    virtual const std::string &name() const = 0;
    virtual int portCount() const = 0;
    virtual int srcPorts() const = 0;
    virtual LinkPort &port(int i) = 0;
    virtual void elaborate(SimKernel &k) = 0;
    // No flit buffered and no credit still to be returned.
    virtual bool idle() const = 0;
    // Zero-load cycles from receiving a flit to handing it on, in link clocks.
    virtual int transitCycles(Channel ch) const = 0;
    virtual double ghz() const = 0;
    // Adds this link's counters to `s` (keys are shared by all links of one
    // implementation, so a fabric with many links gets totals).
    virtual void collectStats(Stats &s) const = 0;
    virtual void resetStats() {}
    // CSV rows for one detail file; the header is the same for every link
    // of one implementation.
    virtual std::string detailHeader() const = 0;
    virtual void writeDetail(std::ostream &out) const = 0;
};

} // namespace fabric

#endif
