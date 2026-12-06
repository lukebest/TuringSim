#ifndef FABRIC_FLIT_TRACE_H
#define FABRIC_FLIT_TRACE_H

#include "fabric/Time.h"
#include "fabric/Transaction.h"
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace fabric {

// Nine ESL DEV_IN routing fields decoded from PA via DAW.
struct TraceRouteInfo {
    bool valid = false;
    int haId = -1;
    int haPipeId = -1;
    int partitionId = -1;
    int cobSuperPipeId = -1;
    int cobRingPortIdx = -1;
    int cocLocalSetId = -1;
    int hhaBank = -1;
    int l3tCqId = -1;
    int ioPortId = -1;
};

using RouteLookupFn = std::function<TraceRouteInfo(std::uint64_t addr)>;

// ESL-compatible devType ids used in exc.csv.
namespace exc_dev {
constexpr int SLLC_D2D = 2;
constexpr int RBRG = 4;
constexpr int T_3DIO = 7;
constexpr int AIC = 8;
constexpr int COC = 9;
constexpr int HA = 10;
constexpr int STARS = 11;
} // namespace exc_dev

// Buffered CSV writer producing flit.csv, pkg.csv, and exc.csv in a schema
// compatible with tools/trace_perf.py and ESL trace/log/trace_af01/report.json.gz.
class FlitTrace {
  public:
    FlitTrace(const std::string &dir, double winStartNs = -1.0, double winEndNs = -1.0);
    ~FlitTrace();
    FlitTrace(const FlitTrace &) = delete;
    FlitTrace &operator=(const FlitTrace &) = delete;

    void setRouteLookup(RouteLookupFn fn) { routeLookup_ = std::move(fn); }
    std::uint64_t nextFlitId() { return ++flitSeq_; }

    bool inWindow(double ns) const {
        if (winStartNs_ >= 0.0 && ns < winStartNs_) return false;
        if (winEndNs_ >= 0.0 && ns > winEndNs_) return false;
        return true;
    }

    static std::uint32_t eslNodeId(const GlobalPortId &p) {
        return (static_cast<std::uint32_t>(p.die) << 16) | (p.port & 0xFFFFu);
    }
    static int eslOpcode(Channel ch, std::uint16_t rawOp);
    static const char *lowerChannel(Channel ch);

    void recordDevIn(Tick now, int die, int bridgeLegs, std::uint32_t bridgePort,
                     const Transaction &txn, std::uint64_t flitId);
    void recordRingEvent(Tick now, int die, int ring, const char *kind,
                         const Transaction &txn, std::uint64_t flitId);
    // One row per cross-station hop. The ESL per-flit log records every ring hop, so
    // hop-level latency cannot be compared without this.
    void recordHop(Tick now, int die, int ring, int cs, int dir,
                   const Transaction &txn, std::uint64_t flitId);
    void recordExc(Tick now, int devType, int die, std::uint32_t port,
                   const Transaction &txn, std::uint32_t bytes);

    void flush();

  private:
    double winStartNs_ = -1.0;
    double winEndNs_ = -1.0;
    std::uint64_t flitSeq_ = 0;
    RouteLookupFn routeLookup_;
    std::FILE *flitFp_ = nullptr;
    std::FILE *pkgFp_ = nullptr;
    std::FILE *excFp_ = nullptr;
    std::FILE *hopFp_ = nullptr;
    std::vector<char> flitBuf_, pkgBuf_, excBuf_, hopBuf_;
};

} // namespace fabric

#endif
