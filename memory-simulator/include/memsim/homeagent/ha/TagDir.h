#ifndef MEMSIM_HOMEAGENT_HA_TAG_DIR_H
#define MEMSIM_HOMEAGENT_HA_TAG_DIR_H

#include <cstdint>
#include <vector>

namespace memsim {
class Interleaver;
namespace ha {

// L2 tag / directory of one HHA: p_l2_cnt_per_hha L2s sharing
// p_dirSetCntPerL2 global sets (or dirSets per slice when globalSets=false) x
// p_l2CacheTagWayCnt ways, LRU, with per-sector valid and dirty bits
// (p_sectorNumPerCacheLine).
class TagDir {
  public:
    struct Victim {
        bool valid = false;
        std::uint64_t line = 0;
        std::uint32_t dirtyMask = 0;
        int homeDie = -1;
        std::uint32_t homePort = 0;
    };

    // `deintlvWays` > 0: lines are placed by their HHA-local index (the PA
    // de-interleaved over the HHAs, docs/external_impl/08_interleaving.md 3.7)
    // instead of a hash of the line.
    // `globalSets`: global_set = local_set*2 + haPipId in [0, sets) across slices.
    TagDir(int l2Count, int sets, int ways, int sectors, int deintlvWays = 0, int intlvLog = 9,
           int lineLog = 8, bool globalSets = false, const Interleaver *intlv = nullptr,
           int setMode = 0, int setMsbBit = 37, int dmcCount = 1);

    // Sectors of `mask` not valid in `line` (all of them if the line is not
    // present). A present line becomes most recently used.
    std::uint32_t missing(std::uint64_t line, std::uint32_t mask);
    // Marks `mask` valid (and dirty if `dirty`) in `line`, allocating it in
    // the LRU way of its set if absent. Returns the line it evicted.
    Victim fill(std::uint64_t line, std::uint32_t mask, bool dirty,
                int homeDie = -1, std::uint32_t homePort = 0);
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
        int homeDie = -1;
        std::uint32_t homePort = 0;
    };
    int l2Count_, sets_, ways_;
    int deintlv_, intlvLog_, lineLog_;
    bool globalSets_ = false;
    const Interleaver *intlv_ = nullptr;
    int setMode_ = 0;
    int setMsbBit_ = 37;
    int dmcCount_ = 1;
    std::uint64_t stamp_ = 0;
    std::vector<Way> w_; // [set][way] or [l2][set][way]

    std::size_t setBase(std::uint64_t line) const;
    Way *find(std::uint64_t line);
    const Way *find(std::uint64_t line) const;
};

} // namespace ha
} // namespace memsim

#endif
