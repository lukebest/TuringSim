#ifndef RING_POLICIES_LEAF_TAG_H
#define RING_POLICIES_LEAF_TAG_H

#include "graphs/ring/Ring.h"
#include <array>
#include <cstdint>
#include <deque>

namespace ring {

// Dynamic leaf tag of one CS (reference updateLeafTagStatus): monitors the
// injection-failure rate per direction over a sliding window and keeps up to
// dyn_leaf_tag_num[level] passing slots tagged; a tagged slot becomes a
// placeholder reserved for COC injection once its flit ejects.
// Static leaf tags are placeholder slots seeded once at start-up.
struct DynLeafTagState {
    std::array<std::deque<std::int64_t>, 2> failCycles;
    std::array<int, 2> level{{0, 0}};
    std::array<int, 2> issued{{0, 0}};
    std::uint64_t tagsSet = 0, tagsCleared = 0;

    // Returns the target number of tags for direction d after recording
    // whether injection failed this cycle.
    int update(const RingParams &rp, int d, bool injectFailed, std::int64_t now) {
        if (injectFailed) failCycles[d].push_back(now);
        if (!failCycles[d].empty() && failCycles[d].front() < now - rp.dynLeafTagWindow)
            failCycles[d].pop_front();
        int window = rp.dynLeafTagWindow > 0 ? rp.dynLeafTagWindow : 1;
        int rate = static_cast<int>(failCycles[d].size() * 100 / window);
        // thresholds/nums are 1-based in the reference (index 0 = level 0)
        int nLevels = static_cast<int>(rp.dynLeafTagTh.size());
        if (level[d] < nLevels && rate >= rp.dynLeafTagTh[level[d]])
            level[d]++;
        else if (level[d] > 0 && rate < rp.dynLeafTagTh[level[d] - 1])
            level[d]--;
        return level[d] == 0 ? 0 : rp.dynLeafTagNum[level[d] - 1];
    }
};

} // namespace ring

#endif
