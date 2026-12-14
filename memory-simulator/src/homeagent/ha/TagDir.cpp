#include "memsim/homeagent/ha/TagDir.h"
#include "memsim/api/Interleave.h"

namespace memsim {
namespace ha {

namespace {
std::uint64_t mix(std::uint64_t x) {
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return x;
}
} // namespace

TagDir::TagDir(int l2Count, int sets, int ways, int, int deintlvWays, int intlvLog, int lineLog)
    : l2Count_(l2Count), sets_(sets), ways_(ways), deintlv_(deintlvWays), intlvLog_(intlvLog), lineLog_(lineLog),
      w_(static_cast<std::size_t>(l2Count) * static_cast<std::size_t>(sets) * static_cast<std::size_t>(ways)) {}

std::size_t TagDir::setBase(std::uint64_t line) const {
    const std::uint64_t h =
        deintlv_ > 0
            ? deinterleaveAddr(line << lineLog_, static_cast<std::uint64_t>(deintlv_), intlvLog_) >> lineLog_
            : mix(line);
    const std::uint64_t l2 = h % static_cast<std::uint64_t>(l2Count_);
    const std::uint64_t set = (h / static_cast<std::uint64_t>(l2Count_)) % static_cast<std::uint64_t>(sets_);
    return static_cast<std::size_t>((l2 * static_cast<std::uint64_t>(sets_) + set) * static_cast<std::uint64_t>(ways_));
}

TagDir::Way *TagDir::find(std::uint64_t line) {
    const std::size_t b = setBase(line);
    for (int i = 0; i < ways_; i++) {
        Way &w = w_[b + static_cast<std::size_t>(i)];
        if (w.valid && w.line == line) return &w;
    }
    return nullptr;
}

const TagDir::Way *TagDir::find(std::uint64_t line) const { return const_cast<TagDir *>(this)->find(line); }

bool TagDir::contains(std::uint64_t line) const { return find(line) != nullptr; }

std::uint32_t TagDir::dirtyMask(std::uint64_t line) const {
    const Way *w = find(line);
    return w ? w->dirtyMask : 0;
}

std::uint32_t TagDir::missing(std::uint64_t line, std::uint32_t mask) {
    Way *w = find(line);
    if (!w) return mask;
    w->lru = ++stamp_;
    return mask & ~w->validMask;
}

TagDir::Victim TagDir::fill(std::uint64_t line, std::uint32_t mask, bool dirty) {
    Victim v;
    Way *w = find(line);
    if (!w) {
        const std::size_t b = setBase(line);
        w = &w_[b];
        for (int i = 0; i < ways_ && w->valid; i++) {
            Way &c = w_[b + static_cast<std::size_t>(i)];
            if (!c.valid || c.lru < w->lru) w = &c;
        }
        if (w->valid) {
            v.valid = true;
            v.line = w->line;
            v.dirtyMask = w->dirtyMask;
        }
        *w = Way{};
        w->valid = true;
        w->line = line;
    }
    w->validMask |= mask;
    if (dirty) w->dirtyMask |= mask;
    w->lru = ++stamp_;
    return v;
}

bool TagDir::invalidate(std::uint64_t line) {
    Way *w = find(line);
    if (!w) return false;
    *w = Way{};
    return true;
}

} // namespace ha
} // namespace memsim
