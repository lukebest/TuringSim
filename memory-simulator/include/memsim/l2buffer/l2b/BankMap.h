#ifndef MEMSIM_L2BUFFER_L2B_BANK_MAP_H
#define MEMSIM_L2BUFFER_L2B_BANK_MAP_H

#include "memsim/api/Interleave.h"
#include <cstdint>

namespace memsim {
namespace l2b {

struct BankId {
    int group = 0, bank = 0;
    bool operator==(const BankId &o) const { return group == o.group && bank == o.bank; }
};

// L2Buffer bank of an address (docs/external_impl/08_interleaving.md 3.7,
// TL2Txn.cpp:37-44 / 108-121), using the shared interleave functions:
//   ram  = PA de-interleaved over l2_buf_num L2Buffers (m_ramAddr)
//   bank = (X ^ X / phyBankCnt) % phyBankCnt, X = ram >> bank_log_size
//          (bank_intlv_correlate_pq_en; else the plain slice X % phyBankCnt)
// over phyBankCnt = bank_cnt physical banks (groups x banksPerGroup); consecutive
// banks alternate groups (group = bank % groups).
class BankMap {
  public:
    BankMap(int groups, int banksPerGroup, int unitLog, bool interleave, int l2BufNum = 1, int intlvLog = 9)
        : groups_(groups), banks_(banksPerGroup), unitLog_(unitLog), interleave_(interleave),
          ways_(static_cast<std::uint64_t>(l2BufNum)), intlvLog_(intlvLog) {}

    BankId of(std::uint64_t addr) const {
        const std::uint64_t ram = deinterleaveAddr(addr, ways_, intlvLog_);
        const int phy = Interleaver::l2Bank(ram, unitLog_, groups_ * banks_, interleave_);
        BankId b;
        b.group = phy % groups_;
        b.bank = phy / groups_;
        return b;
    }
    int groups() const { return groups_; }
    int banksPerGroup() const { return banks_; }

  private:
    int groups_, banks_, unitLog_;
    bool interleave_;
    std::uint64_t ways_;
    int intlvLog_;
};

} // namespace l2b
} // namespace memsim

#endif
