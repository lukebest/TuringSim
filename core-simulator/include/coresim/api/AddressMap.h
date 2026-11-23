#ifndef CORESIM_API_ADDRESS_MAP_H
#define CORESIM_API_ADDRESS_MAP_H

#include "fabric/Transaction.h"
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <vector>

namespace coresim {

// Global address -> home agent (memory port). Either the plain modulo
// interleave over all memory ports with a fixed granule, or an external home
// function (the DAW of memsim/api/Interleave.h, wired by the driver; the core
// model does not depend on memsim). The function returns an index into
// `memories`.
class AddressMap {
  public:
    using HomeFn = std::function<std::size_t(std::uint64_t)>;

    AddressMap(std::vector<fabric::GlobalPortId> memories, std::uint64_t interleave)
        : mems_(std::move(memories)), interleave_(interleave) {
        if (mems_.empty()) throw std::runtime_error("AddressMap: no memory ports");
        if (interleave_ == 0) throw std::runtime_error("AddressMap: interleave must be positive");
    }
    AddressMap(std::vector<fabric::GlobalPortId> memories, std::uint64_t interleave, HomeFn home)
        : AddressMap(std::move(memories), interleave) {
        home_ = std::move(home);
    }
    const fabric::GlobalPortId &target(std::uint64_t addr) const {
        if (!home_) return mems_[(addr / interleave_) % mems_.size()];
        const std::size_t i = home_(addr);
        if (i >= mems_.size()) throw std::out_of_range("AddressMap: home index out of range");
        return mems_[i];
    }
    std::uint64_t interleave() const { return interleave_; }
    std::size_t size() const { return mems_.size(); }

  private:
    std::vector<fabric::GlobalPortId> mems_;
    std::uint64_t interleave_;
    HomeFn home_;
};

} // namespace coresim

#endif
