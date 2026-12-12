#ifndef FABRIC_CALIB_TRACE_H
#define FABRIC_CALIB_TRACE_H

#include "fabric/Time.h"
#include "fabric/Transaction.h"
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace fabric {

/**
 * Lightweight 7-stage boundary event logger for SoC vs ESL calibration.
 * Off by default; activates only for the lifetime of a CalibTrace instance
 * via a thread-local pointer so parallel simulator repeats remain isolated.
 */
class CalibTrace {
  public:
    CalibTrace(const std::string &dir, double winStartNs = -1.0, double winEndNs = -1.0);
    ~CalibTrace();
    CalibTrace(const CalibTrace &) = delete;
    CalibTrace &operator=(const CalibTrace &) = delete;

    static CalibTrace *active() { return current_; }

    void record(Tick now, const char *stage, int die, std::uint32_t modId,
                std::uint64_t txId, std::uint64_t downId, Channel ch,
                std::uint16_t op, std::uint64_t addr, std::uint32_t bytes,
                std::int64_t aux = 0);

    void flush();

  private:
    bool inWindow(double ns) const {
        if (winStartNs_ >= 0.0 && ns < winStartNs_) return false;
        if (winEndNs_ >= 0.0 && ns > winEndNs_) return false;
        return true;
    }

    static thread_local CalibTrace *current_;
    CalibTrace *prev_ = nullptr;
    double winStartNs_ = -1.0;
    double winEndNs_ = -1.0;
    std::FILE *fp_ = nullptr;
    std::vector<char> buf_;
};

} // namespace fabric

#endif
