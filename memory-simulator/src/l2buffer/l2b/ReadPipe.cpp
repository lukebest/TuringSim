#include "memsim/l2buffer/l2b/ReadPipe.h"

namespace memsim {
namespace l2b {

void ReadPipe::issue(std::uint64_t unit, std::uint64_t txn, std::uint32_t bytes, fabric::Cycle exit) {
    Entry e;
    e.unit = unit;
    e.exit = exit;
    e.txns.push_back({txn, bytes});
    q_.push_back(std::move(e));
    live_[unit] = seq_++;
}

bool ReadPipe::correlate(std::uint64_t unit, std::uint64_t txn, std::uint32_t bytes) {
    if (corrUsed_ >= corrCap_) return false;
    auto it = live_.find(unit);
    if (it == live_.end() || it->second < popped_) return false;
    Entry &e = q_[static_cast<std::size_t>(it->second - popped_)];
    e.txns.push_back({txn, bytes});
    corrUsed_++;
    return true;
}

void ReadPipe::pop() {
    Entry &e = q_.front();
    corrUsed_ -= static_cast<int>(e.txns.size()) - 1;
    auto it = live_.find(e.unit);
    if (it != live_.end() && it->second == popped_) live_.erase(it);
    q_.pop_front();
    popped_++;
}

} // namespace l2b
} // namespace memsim
