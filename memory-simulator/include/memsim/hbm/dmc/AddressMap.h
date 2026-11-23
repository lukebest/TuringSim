#ifndef MEMSIM_HBM_DMC_ADDRESS_MAP_H
#define MEMSIM_HBM_DMC_ADDRESS_MAP_H

#include "memsim/api/Interleave.h"
#include <cstdint>

namespace memsim {
namespace hbm {

struct DramAddr {
    int bank = 0, bg = 0;
    std::uint64_t row = 0;
};

// DMC address map of one channel: 2^INTLV_LOG_SIZE blocks stay in one bank
// and row (row hits for a 512B stream); blocks are spread over the
// ZHUQUE_BA_MODE banks by an xor hash (the HHA already interleaves lines
// over channels, so the low block bits are not uniform). A row holds
// row_bytes of every bank: consecutive banks x row_bytes share a row index.
// The map works on the channel-local address: the PA de-interleaved over
// deintlv_ways (HHAs x channels) by the shared interleave function.
class AddressMap {
  public:
    AddressMap(int banks, int banksPerBg, int intlvLog, std::uint32_t rowBytes, int deintlvWays = 1)
        : banks_(static_cast<std::uint64_t>(banks)), groups_(banks / banksPerBg), intlvLog_(intlvLog),
          blocksPerRow_(rowBytes >> intlvLog), ways_(static_cast<std::uint64_t>(deintlvWays)) {}

    DramAddr of(std::uint64_t addr) const {
        const std::uint64_t block = deinterleaveAddr(addr, ways_, intlvLog_) >> intlvLog_;
        const std::uint64_t h = block ^ (block >> 7) ^ (block >> 13) ^ (block >> 19);
        DramAddr a;
        a.bank = static_cast<int>(h % banks_);
        a.bg = a.bank % groups_; // same rule as BankState::bgOf
        a.row = block / (banks_ * blocksPerRow_);
        return a;
    }

  private:
    std::uint64_t banks_;
    int groups_, intlvLog_;
    std::uint64_t blocksPerRow_, ways_;
};

} // namespace hbm
} // namespace memsim

#endif
