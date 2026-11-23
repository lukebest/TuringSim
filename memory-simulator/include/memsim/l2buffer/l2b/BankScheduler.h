#ifndef MEMSIM_L2BUFFER_L2B_BANK_SCHEDULER_H
#define MEMSIM_L2BUFFER_L2B_BANK_SCHEDULER_H

#include "fabric/Time.h"
#include "memsim/l2buffer/l2b/BankMap.h"
#include <vector>

namespace memsim {
namespace l2b {

// schdSram() (doc 4.4): every L2 cycle each bank group picks at most one read
// and one write command. A command needs its bank idle (bank_conflict_en);
// an access keeps the bank busy for bank_frequency_ratio cycles. When the
// chosen read and write hit the same bank, bank_schd_strategy decides:
// 0 alternates (round robin), 1 lets the write go first.
class BankScheduler {
  public:
    struct Pick {
        int read = -1, write = -1; // index into the candidate lists, -1: none
        bool readBankFail = false, writeBankFail = false;
    };

    BankScheduler(int groups, int banksPerGroup, int busyCycles, bool conflict, int strategy);

    // Candidates are bank ids in age order (oldest first).
    Pick pick(int group, fabric::Cycle c, const std::vector<BankId> &reads, const std::vector<BankId> &writes);
    // Marks the bank of a picked command busy from cycle c.
    void issue(const BankId &b, fabric::Cycle c);
    bool idle(const BankId &b, fabric::Cycle c) const;
    int busyCycles() const { return busy_; }

  private:
    int banks_, busy_;
    bool conflict_;
    int strategy_;
    std::vector<fabric::Cycle> freeAt_;  // [group * banks + bank]
    std::vector<bool> preferWrite_;      // RR state per group

    int first(fabric::Cycle c, const std::vector<BankId> &cands, const BankId *avoid, bool &bankFail) const;
};

} // namespace l2b
} // namespace memsim

#endif
