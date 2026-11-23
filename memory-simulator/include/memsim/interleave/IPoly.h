#ifndef MEMSIM_INTERLEAVE_IPOLY_H
#define MEMSIM_INTERLEAVE_IPOLY_H

#include <cstdint>
#include <vector>

namespace memsim {
namespace intlv {

// IPoly permutation of the DAW (permute12BitsIPoly_level2, doc 3.4 / 4.2).
// Row i of ipoly_bit_config lists the input bits of output bit i, written
// like daw.cfg: the first number is the output bit, the rest the bits XORed
// into it. The output bit is XORed too (the row keeps its own bit), which
// makes the permutation invertible (to be confirmed against TDaw). Bits of
// A without a row pass through unchanged. Precompiled to one mask per
// output bit; each output is a parity.
class IPoly {
  public:
    // `rows[i]` = daw.cfg row of output bit i (first element == i).
    explicit IPoly(const std::vector<std::vector<int>> &rows);

    std::uint64_t permute(std::uint64_t a) const;
    int rows() const { return static_cast<int>(mask_.size()); }
    int maxInputBit() const { return maxBit_; }
    std::uint64_t mask(int out) const { return mask_[static_cast<std::size_t>(out)]; }

  private:
    std::vector<std::uint64_t> mask_;
    int maxBit_ = -1;
};

} // namespace intlv
} // namespace memsim

#endif
