#ifndef MEMSIM_HOMEAGENT_HA_TAG_DIR_H
#define MEMSIM_HOMEAGENT_HA_TAG_DIR_H

#include <cstdint>
#include <vector>

namespace memsim {
namespace ha {

// L2 tag / directory of one HHA: p_l2_cnt_per_hha L2s, each
// p_dirSetCntPerL2 sets x p_l2CacheTagWayCnt ways, LRU, with per-sector valid
// and dirty bits (p_sectorNumPerCacheLine). Lines are spread over L2s and
// sets by a hash of the line index: the addresses an HA sees are already
// interleaved over all HAs, so plain modulo indexing would alias.
// The directory (snoop filter) state is not kept: CHI-lite has no snoopers.
class TagDir {
  public:
    struct Victim {
        bool valid = false;
        std::uint64_t line = 0;
        std::uint32_t dirtyMask = 0;
    };

    // `deintlvWays` > 0: lines are placed by their HHA-local index (the PA
    // de-interleaved over the HHAs, docs/external_impl/08_interleaving.md 3.7)
    // instead of a hash of the line.
    TagDir(int l2Count, int sets, int ways, int sectors, int deintlvWays = 0, int intlvLog = 9,
           int lineLog = 8);

    // Sectors of `mask` not valid in `line` (all of them if the line is not
    // present). A present line becomes most recently used.
    std::uint32_t missing(std::uint64_t line, std::uint32_t mask);
    // Marks `mask` valid (and dirty if `dirty`) in `line`, allocating it in
    // the LRU way of its set if absent. Returns the line it evicted.
    Victim fill(std::uint64_t line, std::uint32_t mask, bool dirty);
    // Invalidates a cached line if present; returns true if found.
    bool invalidate(std::uint64_t line);
    bool contains(std::uint64_t line) const;
    std::uint32_t dirtyMask(std::uint64_t line) const;

  private:
    struct Way {
        bool valid = false;
        std::uint64_t line = 0;
        std::uint32_t validMask = 0, dirtyMask = 0;
        std::uint64_t lru = 0;
    };
    int l2Count_, sets_, ways_;
    int deintlv_, intlvLog_, lineLog_;
    std::uint64_t stamp_ = 0;
    std::vector<Way> w_; // [l2][set][way]

    std::size_t setBase(std::uint64_t line) const;
    Way *find(std::uint64_t line);
    const Way *find(std::uint64_t line) const;
};

} // namespace ha
} // namespace memsim

#endif
