#include "memsim/interleave/IPoly.h"
#include <stdexcept>
#include <string>

namespace memsim {
namespace intlv {

IPoly::IPoly(const std::vector<std::vector<int>> &rows) {
    for (std::size_t i = 0; i < rows.size(); i++) {
        const auto &r = rows[i];
        if (r.empty() || r[0] != static_cast<int>(i))
            throw std::runtime_error("daw param 'ipoly_bit_config_" + std::to_string(i) +
                                     "' must start with its output bit " + std::to_string(i));
        std::uint64_t m = 0;
        for (int b : r) {
            if (b < 0 || b >= 64) throw std::runtime_error("daw param ipoly_bit_config: bit out of range");
            if (m & (std::uint64_t(1) << b))
                throw std::runtime_error("daw param 'ipoly_bit_config_" + std::to_string(i) + "' lists bit " +
                                         std::to_string(b) + " twice");
            m |= std::uint64_t(1) << b;
            if (b > maxBit_) maxBit_ = b;
        }
        mask_.push_back(m);
    }
}

std::uint64_t IPoly::permute(std::uint64_t a) const {
    const std::size_t n = mask_.size();
    std::uint64_t out = n >= 64 ? 0 : a & ~((std::uint64_t(1) << n) - 1);
    for (std::size_t i = 0; i < n; i++)
        out |= static_cast<std::uint64_t>(__builtin_parityll(a & mask_[i])) << i;
    return out;
}

} // namespace intlv
} // namespace memsim
