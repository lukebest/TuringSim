#ifndef CORESIM_API_DISPATCHER_H
#define CORESIM_API_DISPATCHER_H

#include "coresim/api/CoreNodeIf.h"
#include "coresim/api/TaskTable.h"
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

namespace coresim {

// Minimal stand-in for STARS: tasks are grouped into barrier-separated waves
// (all consecutive non-barrier tasks share one wave). Warmup tasks always form
// leading waves; when `pauseAfterWarmup` is true, dispatch pauses once all
// warmup waves finish until `startMeasured()` is called. Event driven (no
// clock), deterministic.
class RoundRobinDispatcher {
  public:
    RoundRobinDispatcher(const TaskTable &table, std::vector<ICoreNode *> cores, bool pauseAfterWarmup = false);
    // Call once after the cores are attached to the kernel.
    void start();
    // Resume into measured waves after warmup has drained and counters reset.
    void startMeasured();
    bool hasWarmup() const { return warmupTotal_ > 0; }
    bool warmupDone() const { return warmupCompleted_ == warmupTotal_; }
    bool done() const { return completed_ == total_; }
    std::uint64_t total() const { return total_; }
    std::uint64_t warmupTotal() const { return warmupTotal_; }
    std::uint64_t measuredTotal() const { return total_ - warmupTotal_; }
    std::uint64_t dispatched() const { return dispatched_; }
    std::uint64_t completed() const { return completed_; }
    // Every finished block, in completion order.
    const std::vector<BlockEnd> &ends() const { return ends_; }

  private:
    struct Wave {
        std::deque<BlockDispatch> blocks;
        bool warmup = false;
        std::uint64_t total = 0;
        std::uint64_t completed = 0;
    };
    void fillAll();
    void feed(ICoreNode *core);
    void onEnd(const BlockEnd &e);

    TaskTable table_; // BlockDispatch::task points into this copy
    std::vector<ICoreNode *> cores_;
    std::map<std::uint32_t, ICoreNode *> byId_;
    std::vector<Wave> waves_;
    std::size_t curWave_ = 0;
    bool pauseAfterWarmup_ = false;
    bool pausedAfterWarmup_ = false;
    std::vector<BlockEnd> ends_;
    std::uint64_t total_ = 0, warmupTotal_ = 0, warmupCompleted_ = 0, dispatched_ = 0, completed_ = 0;
};

} // namespace coresim

#endif
