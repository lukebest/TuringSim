#ifndef RING_POLICIES_ETAG_H
#define RING_POLICIES_ETAG_H

#include <array>
#include <cstdint>

namespace ring {

// E-tag: ejection-side slot reservation, one per NI output (reference
// TReserveState). A flit that cannot eject because the NI output buffer is
// full tags its input direction; when the NI frees a slot the tag may be
// granted a reserved slot, which only a flit tagged by this CS can use.
class ReserveState {
  public:
    int maxSlots = 1;
    bool halfRing = false;

    int reserved() const { return reserved_; }
    int tagNum() const { return tagNum_; }
    bool tagged(int in) const { return inputsTag_[in]; }

    // Returns true if `in` got a new tag.
    bool tryToTag(int in, std::int64_t now) {
        if (halfRing) {
            if (prevTaggedDrop_ != in) return false;
            in = 0;
        }
        if (inputsTag_[in]) return false;
        tagNum_++;
        inputsTag_[in] = true;
        tagTime_[in] = now;
        tagsIssued++;
        return true;
    }

    // Refreshes the tag time; true if the tagged input owns a reserved slot.
    bool checkSlotReserved(int in, std::int64_t now) {
        if (halfRing) in = 0;
        tagTime_[in] = now;
        return slotReserved_[in];
    }

    // Called when the NI output frees an entry (not during L1 swap).
    bool grant(std::int64_t now, int oneCycleLatency, int etagReserveCycle) {
        if (reserved_ < tagNum_ && reserved_ < maxSlots) {
            int in = preGrant_;
            for (int i = 0; i < 2; i++) {
                in = (in + 1) % 2;
                std::int64_t rc = tagTime_[in] + oneCycleLatency - now;
                if (inputsTag_[in] && !slotReserved_[in] && rc >= 0 && rc <= etagReserveCycle) {
                    slotReserved_[in] = true;
                    reserved_++;
                    preGrant_ = in;
                    grants++;
                    return true;
                }
            }
        }
        return false;
    }

    void clear(int in) {
        prevTaggedDrop_ = in;
        if (halfRing) in = 0;
        tagNum_--;
        inputsTag_[in] = false;
        if (slotReserved_[in]) {
            slotReserved_[in] = false;
            reserved_--;
        }
    }

    // Reference tryClearEtag: drop tags whose flit went another way.
    void clearTimeouts(std::int64_t now, int oneCycleLatency) {
        for (int i = 0; i < 2; i++)
            if (inputsTag_[i] && tagTime_[i] + oneCycleLatency + 3 < now) {
                clear(i);
                timeouts++;
            }
    }

    std::uint64_t tagsIssued = 0, grants = 0, timeouts = 0, hits = 0;

  private:
    int reserved_ = 0, tagNum_ = 0, preGrant_ = 0, prevTaggedDrop_ = 0;
    std::array<bool, 2> inputsTag_{{false, false}}, slotReserved_{{false, false}};
    std::array<std::int64_t, 2> tagTime_{{0, 0}};
};

} // namespace ring

#endif
