#include "memsim/l2buffer/l2b/BankScheduler.h"

namespace memsim {
namespace l2b {

BankScheduler::BankScheduler(int groups, int banksPerGroup, int busyCycles, bool conflict, int strategy)
    : banks_(banksPerGroup), busy_(busyCycles), conflict_(conflict), strategy_(strategy),
      freeAt_(static_cast<std::size_t>(groups * banksPerGroup), 0), preferWrite_(static_cast<std::size_t>(groups), false) {}

bool BankScheduler::idle(const BankId &b, fabric::Cycle c) const {
    return !conflict_ || freeAt_[static_cast<std::size_t>(b.group * banks_ + b.bank)] <= c;
}

void BankScheduler::issue(const BankId &b, fabric::Cycle c) {
    freeAt_[static_cast<std::size_t>(b.group * banks_ + b.bank)] = c + busy_;
}

int BankScheduler::first(fabric::Cycle c, const std::vector<BankId> &cands, const BankId *avoid, bool &bankFail) const {
    for (std::size_t i = 0; i < cands.size(); i++) {
        if (avoid && cands[i] == *avoid) continue;
        if (idle(cands[i], c)) return static_cast<int>(i);
        bankFail = true;
    }
    return -1;
}

BankScheduler::Pick BankScheduler::pick(int group, fabric::Cycle c, const std::vector<BankId> &reads,
                                        const std::vector<BankId> &writes) {
    Pick p;
    p.read = first(c, reads, nullptr, p.readBankFail);
    p.write = first(c, writes, nullptr, p.writeBankFail);
    if (p.read < 0 || p.write < 0 || !(reads[static_cast<std::size_t>(p.read)] == writes[static_cast<std::size_t>(p.write)]))
        return p;
    // Read and write want the same bank this cycle.
    auto g = static_cast<std::size_t>(group);
    const bool writeWins = strategy_ == 1 || preferWrite_[g];
    if (strategy_ == 0) preferWrite_[g] = !preferWrite_[g];
    const BankId shared = reads[static_cast<std::size_t>(p.read)];
    if (writeWins) {
        p.readBankFail = true;
        p.read = first(c, reads, &shared, p.readBankFail);
    } else {
        p.writeBankFail = true;
        p.write = first(c, writes, &shared, p.writeBankFail);
    }
    return p;
}

} // namespace l2b
} // namespace memsim
