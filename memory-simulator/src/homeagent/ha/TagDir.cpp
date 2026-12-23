#include "memsim/homeagent/ha/TagDir.h"
#include "memsim/api/Interleave.h"
#include <algorithm>
#include <stdexcept>

namespace memsim {
namespace ha {

namespace {
[[maybe_unused]] std::uint64_t mix(std::uint64_t x) {
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return x;
}
} // namespace

TagDir::TagDir(int l2Count, int sets, int ways, int, int deintlvWays, int intlvLog, int lineLog,
               bool globalSets, const Interleaver *intlv, int setMode, int setMsbBit, int dmcCount)
    : l2Count_(l2Count), sets_(sets), ways_(ways), deintlv_(deintlvWays), intlvLog_(intlvLog), lineLog_(lineLog),
      globalSets_(globalSets), intlv_(intlv), setMode_(setMode), setMsbBit_(setMsbBit), dmcCount_(dmcCount),
      w_(static_cast<std::size_t>(globalSets ? 1 : l2Count) * static_cast<std::size_t>(sets) *
         static_cast<std::size_t>(ways)) {
    if (setMode_ < 0 || setMode_ > 7)
        throw std::invalid_argument("TagDir set mode must be in 0..7");
    if (setMsbBit_ < 0 || setMsbBit_ > 63)
        throw std::invalid_argument("TagDir set MSB bit must be in 0..63");
    if ((setMode_ == 2 || setMode_ == 3 || setMode_ == 6) && (intlv_ == nullptr || deintlv_ <= 0))
        throw std::invalid_argument("TagDir modes 2/3/6 require an interleaver and positive deinterleave ways");
    if (dmcCount_ < 1) throw std::invalid_argument("TagDir DMC count must be positive");
}

std::size_t TagDir::setBase(std::uint64_t line) const {
    if (globalSets_) {
        if (sets_ <= 1) return 0;
        const std::uint64_t pa = line << lineLog_;
        const std::uint64_t lin = intlv_ ? intlv_->linearize(pa) : pa;
        std::uint64_t x = lin;
        if (setMode_ == 2) {
            x = deinterleaveAddr(lin, static_cast<std::uint64_t>(deintlv_), intlvLog_);
        } else if (setMode_ == 3) {
            x = deinterleaveAddr(lin, static_cast<std::uint64_t>(deintlv_) * static_cast<std::uint64_t>(dmcCount_),
                                 intlvLog_);
        } else if (setMode_ == 4) {
            x = (lin & 0x1ffULL) | ((lin >> 10) << 9);
        } else if (setMode_ == 5) {
            x = (lin & ~(1ULL << 9)) | (((lin >> setMsbBit_) & 1ULL) << 9);
        } else if (setMode_ == 6) {
            x = deinterleaveAddr(lin, std::max<std::uint64_t>(1, static_cast<std::uint64_t>(deintlv_) / 2),
                                 intlvLog_);
        } else if (setMode_ == 7) {
            const int b0 = setMsbBit_;
            const int b1 = (b0 + 1 < 64) ? (b0 + 1) : b0;
            const std::uint64_t repl = (((lin >> b0) & 1ULL) << 9) | (((lin >> b1) & 1ULL) << 10);
            const std::uint64_t t = (lin & ~(3ULL << 9)) | repl;
            x = (t & 0x7ffULL) | ((t >> 12) << 11);
        }
        const std::uint64_t p = x >> lineLog_;
        std::uint64_t localSet = 0;
        for (int b = 0; b < 8; ++b) {
            std::uint64_t bit = ((p >> b) ^ (p >> (b + 8))) & 1ULL;
            if (b < 4) bit ^= (p >> (b + 16)) & 1ULL;
            localSet |= (bit << b);
        }
        int pipeBit = static_cast<int>((p >> 1) & 1ULL);
        if (intlv_ && setMode_ != 1) {
            try {
                pipeBit = intlv_->daw(pa).haPipId & 1;
            } catch (const std::exception &) {
            }
        }
        const std::uint64_t gset =
            ((localSet << 1) | static_cast<std::uint64_t>(pipeBit)) % static_cast<std::uint64_t>(sets_);
        return static_cast<std::size_t>(gset * static_cast<std::uint64_t>(ways_));
    }
    // Internal 3-slice L2 directory (Round 27): per-slice set index is the
    // 9-bit fold of line-address bits 0..8 (256B line => PA bits 8..16),
    // slice = (line >> log2(sets)) % l2Count, no pipe bit in the set index.
    const auto bit = [line](int i) { return (line >> i) & 1ULL; };
    std::uint64_t folded = 0;
    folded |= (bit(0) ^ bit(4) ^ bit(8)) << 0;
    folded |= (bit(1) ^ bit(5)) << 1;
    folded |= (bit(2) ^ bit(6)) << 2;
    folded |= (bit(3) ^ bit(7)) << 3;
    folded |= bit(4) << 4;
    folded |= bit(5) << 5;
    folded |= bit(6) << 6;
    folded |= bit(7) << 7;
    folded |= bit(8) << 8;
    int setShift = 0;
    while ((std::uint64_t(1) << setShift) < static_cast<std::uint64_t>(sets_)) ++setShift;
    const std::uint64_t set = sets_ > 0 ? (folded % static_cast<std::uint64_t>(sets_)) : 0;
    const std::uint64_t slice = l2Count_ > 0 ? ((line >> setShift) % static_cast<std::uint64_t>(l2Count_)) : 0;
    return static_cast<std::size_t>((slice * static_cast<std::uint64_t>(sets_) + set) *
                                    static_cast<std::uint64_t>(ways_));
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

TagDir::Victim TagDir::fill(std::uint64_t line, std::uint32_t mask, bool dirty, int homeDie, std::uint32_t homePort) {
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
            v.homeDie = w->homeDie;
            v.homePort = w->homePort;
        }
        *w = Way{};
        w->valid = true;
        w->line = line;
    }
    w->homeDie = homeDie;
    w->homePort = homePort;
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
