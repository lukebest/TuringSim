#ifndef CORESIM_API_DISPATCHER_H
#define CORESIM_API_DISPATCHER_H

#include "coresim/api/CoreNodeIf.h"
#include "coresim/api/TaskTable.h"
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

namespace coresim {

// Minimal stand-in for STARS: every block of every task (table order, block
// 0..block_dim-1) goes into one FIFO. start() fills each core in core order
// up to its canKickstart() limit; afterwards a core gets the next block from
// its own block-end callback. Event driven (no clock), deterministic.
class RoundRobinDispatcher {
  public:
    RoundRobinDispatcher(const TaskTable &table, std::vector<ICoreNode *> cores);
    // Call once after the cores are attached to the kernel.
    void start();
    bool done() const { return completed_ == total_; }
    std::uint64_t total() const { return total_; }
    std::uint64_t dispatched() const { return dispatched_; }
    std::uint64_t completed() const { return completed_; }
    // Every finished block, in completion order.
    const std::vector<BlockEnd> &ends() const { return ends_; }

  private:
    void feed(ICoreNode *core);
    void onEnd(const BlockEnd &e);

    TaskTable table_; // BlockDispatch::task points into this copy
    std::vector<ICoreNode *> cores_;
    std::map<std::uint32_t, ICoreNode *> byId_;
    std::deque<BlockDispatch> queue_;
    std::vector<BlockEnd> ends_;
    std::uint64_t total_ = 0, dispatched_ = 0, completed_ = 0;
};

} // namespace coresim

#endif
