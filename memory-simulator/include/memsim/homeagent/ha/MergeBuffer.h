#ifndef MEMSIM_HOMEAGENT_HA_MERGE_BUFFER_H
#define MEMSIM_HOMEAGENT_HA_MERGE_BUFFER_H

#include <algorithm>

namespace memsim {
namespace ha {

// p_merge_buffer_capacity write data entries. A write / atomic needs an entry
// before the HA answers DBIDResp; the entry holds the NCBWrData until the L2
// write completes. A full buffer therefore delays DBIDResp.
class MergeBuffer {
  public:
    explicit MergeBuffer(int capacity) : cap_(capacity) {}
    bool full() const { return used_ >= cap_; }
    int size() const { return used_; }
    int peak() const { return peak_; }
    void alloc() {
        used_++;
        peak_ = std::max(peak_, used_);
    }
    void free() { used_--; }

  private:
    int cap_;
    int used_ = 0, peak_ = 0;
};

} // namespace ha
} // namespace memsim

#endif
