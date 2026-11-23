#ifndef MEMSIM_L2BUFFER_L2B_BANK_MAP_H
#define MEMSIM_L2BUFFER_L2B_BANK_MAP_H

#include <cstdint>

namespace memsim {
namespace l2b {

struct BankId {
    int group = 0, bank = 0;
    bool operator==(const BankId &o) const { return group == o.group && bank == o.bank; }
};

// peekAddrBank() (doc 4.4): one bank command per 2^bank_log_size bytes. With
// bank_intlv_correlate_pq_en the unit index is xor-folded (pq interleave +
// bit xor hash) so consecutive and strided units spread over groups and
// banks; without it the low unit bits pick the bank directly. The addresses
// an L2Buffer sees are already interleaved over the HHAs, hence the hash.
class BankMap {
  public:
    BankMap(int groups, int banksPerGroup, int unitLog, bool hash)
        : groups_(static_cast<std::uint64_t>(groups)), banks_(static_cast<std::uint64_t>(banksPerGroup)),
          unitLog_(unitLog), hash_(hash) {}

    BankId of(std::uint64_t addr) const {
        std::uint64_t u = addr >> unitLog_;
        if (hash_) u ^= (u >> 5) ^ (u >> 11) ^ (u >> 17) ^ (u >> 23);
        BankId b;
        b.group = static_cast<int>(u % groups_);
        b.bank = static_cast<int>((u / groups_) % banks_);
        return b;
    }
    int groups() const { return static_cast<int>(groups_); }
    int banksPerGroup() const { return static_cast<int>(banks_); }

  private:
    std::uint64_t groups_, banks_;
    int unitLog_;
    bool hash_;
};

} // namespace l2b
} // namespace memsim

#endif
