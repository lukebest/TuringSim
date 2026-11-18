#ifndef CORESIM_API_ADDRESS_MAP_H
#define CORESIM_API_ADDRESS_MAP_H

#include "fabric/Transaction.h"
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace coresim {

// Global address -> home agent (memory port). Stands in for the DAW: the
// address space is interleaved over all memory ports with a fixed granule.
class AddressMap {
  public:
    AddressMap(std::vector<fabric::GlobalPortId> memories, std::uint64_t interleave)
        : mems_(std::move(memories)), interleave_(interleave) {
        if (mems_.empty()) throw std::runtime_error("AddressMap: no memory ports");
        if (interleave_ == 0) throw std::runtime_error("AddressMap: interleave must be positive");
    }
    const fabric::GlobalPortId &target(std::uint64_t addr) const { return mems_[(addr / interleave_) % mems_.size()]; }
    std::uint64_t interleave() const { return interleave_; }
    std::size_t size() const { return mems_.size(); }

  private:
    std::vector<fabric::GlobalPortId> mems_;
    std::uint64_t interleave_;
};

} // namespace coresim

#endif
