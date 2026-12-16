#include "fabric/CalibTrace.h"
#include "fabric/FlitTrace.h"
#include <filesystem>
#include <stdexcept>

namespace fabric {

namespace {
constexpr std::size_t kCalibIoBufBytes = 1 << 20;
} // namespace

thread_local CalibTrace *CalibTrace::current_ = nullptr;

CalibTrace::CalibTrace(const std::string &dir, double winStartNs, double winEndNs)
    : prev_(current_), winStartNs_(winStartNs), winEndNs_(winEndNs) {
    std::filesystem::path root(dir);
    std::filesystem::create_directories(root);
    const std::filesystem::path p = root / "calib_events.csv";
    fp_ = std::fopen(p.c_str(), "wb");
    if (!fp_) throw std::runtime_error("CalibTrace: cannot open " + p.string());
    buf_.resize(kCalibIoBufBytes);
    std::setvbuf(fp_, buf_.data(), _IOFBF, buf_.size());
    std::fputs("time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n", fp_);
    current_ = this;
}

CalibTrace::~CalibTrace() {
    current_ = prev_;
    flush();
    if (fp_) std::fclose(fp_);
}

void CalibTrace::flush() {
    if (fp_) std::fflush(fp_);
}

void CalibTrace::record(Tick now, const char *stage, int die, std::uint32_t modId,
                        std::uint64_t txId, std::uint64_t downId, Channel ch,
                        std::uint16_t op, std::uint64_t addr, std::uint32_t bytes,
                        std::int64_t aux) {
    if (!fp_) return;
    const double ns = ticksToNs(now);
    if (!inWindow(ns)) return;
    char line[256];
    const int n = std::snprintf(
        line, sizeof(line), "%.2f,%s,%d,%u,%llu,%llu,%s,%d,0x%llx,%u,%lld\n",
        ns, stage, die, modId,
        static_cast<unsigned long long>(txId),
        static_cast<unsigned long long>(downId),
        FlitTrace::lowerChannel(ch),
        FlitTrace::eslOpcode(ch, op),
        static_cast<unsigned long long>(addr),
        bytes,
        static_cast<long long>(aux));
    if (n > 0) std::fwrite(line, 1, static_cast<std::size_t>(n), fp_);
}

} // namespace fabric
