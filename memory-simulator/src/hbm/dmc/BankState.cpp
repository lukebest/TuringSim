#include "memsim/hbm/dmc/BankState.h"
#include <algorithm>

namespace memsim {
namespace hbm {

namespace {
constexpr fabric::Cycle kNever = -1000000;
}

BankState::BankState(const HbmConfig &cfg, HbmCounters &ctr)
    : cfg_(cfg), ctr_(ctr), groups_(cfg.banks / cfg.banksPerBg), banks_(static_cast<std::size_t>(cfg.banks)),
      bgLastAct_(static_cast<std::size_t>(cfg.banks / cfg.banksPerBg), kNever),
      bgLastCas_(bgLastAct_.size(), kNever), bgWrEnd_(bgLastAct_.size(), kNever), lastAct_(kNever),
      lastCas_(kNever), lastRdCas_(kNever), wrEnd_(kNever) {
    faw_.fill(kNever);
    bus_.fill(-1);
}

bool BankState::canAct(int b, fabric::Cycle c) const {
    const Bank &k = bank(b);
    const auto g = static_cast<std::size_t>(bgOf(b));
    return !k.open && c >= k.nextAct && c >= lastAct_ + cfg_.tRRD_S && c >= bgLastAct_[g] + cfg_.tRRD_L &&
           c >= faw_[static_cast<std::size_t>(fawIdx_)] + cfg_.tFAW;
}

void BankState::act(int b, std::uint64_t row, fabric::Cycle c) {
    Bank &k = banks_[static_cast<std::size_t>(b)];
    k.open = true;
    k.row = row;
    k.casSinceAct = 0;
    k.actAfterConflict = k.conflictPre;
    k.conflictPre = false;
    k.nextCas = c + cfg_.tRCD;
    k.nextPre = c + cfg_.tRAS;
    lastAct_ = c;
    bgLastAct_[static_cast<std::size_t>(bgOf(b))] = c;
    faw_[static_cast<std::size_t>(fawIdx_)] = c;
    fawIdx_ = (fawIdx_ + 1) % 4;
    ctr_.act++;
}

bool BankState::canPre(int b, fabric::Cycle c) const {
    const Bank &k = bank(b);
    return k.open && c >= k.nextPre;
}

void BankState::pre(int b, fabric::Cycle c, bool conflict) {
    Bank &k = banks_[static_cast<std::size_t>(b)];
    k.open = false;
    k.conflictPre = conflict;
    k.nextAct = std::max(k.nextAct, c + cfg_.tRPpb);
    ctr_.pre++;
}

bool BankState::casCommon(int b, fabric::Cycle c) const {
    if (c < lastCas_ + cfg_.tCCD_S) return false;
    if (cfg_.perfectDmc) return true;
    const Bank &k = bank(b);
    return k.open && c >= k.nextCas && c >= bgLastCas_[static_cast<std::size_t>(bgOf(b))] + cfg_.tCCD_L;
}

bool BankState::canRead(int b, fabric::Cycle c) const {
    if (!casCommon(b, c) || !busFree(c + cfg_.rl)) return false;
    if (cfg_.perfectDmc) return true;
    return c >= wrEnd_ + cfg_.tWTR_S && c >= bgWrEnd_[static_cast<std::size_t>(bgOf(b))] + cfg_.tWTR_L;
}

void BankState::classify(Bank &k) {
    if (cfg_.perfectDmc || k.casSinceAct++ > 0) ctr_.rowHit++;
    else if (k.actAfterConflict) ctr_.rowConflict++;
    else ctr_.rowMiss++;
}

fabric::Cycle BankState::read(int b, fabric::Cycle c, bool autoPre) {
    Bank &k = banks_[static_cast<std::size_t>(b)];
    classify(k);
    lastCas_ = c;
    lastRdCas_ = c;
    bgLastCas_[static_cast<std::size_t>(bgOf(b))] = c;
    k.nextPre = std::max(k.nextPre, c + cfg_.tRTP);
    if (autoPre) {
        k.open = false;
        k.conflictPre = false;
        k.nextAct = std::max(k.nextAct, k.nextPre + cfg_.tRPpb);
    }
    useBus(c + cfg_.rl);
    ctr_.rd++;
    ctr_.dataCycles++;
    return c + cfg_.rl + 1;
}

bool BankState::canWrite(int b, fabric::Cycle c) const {
    if (!casCommon(b, c) || !busFree(c + cfg_.wl)) return false;
    return cfg_.perfectDmc || c >= lastRdCas_ + cfg_.tRTW;
}

void BankState::write(int b, fabric::Cycle c, bool autoPre) {
    Bank &k = banks_[static_cast<std::size_t>(b)];
    classify(k);
    const fabric::Cycle end = c + cfg_.wl + 1;
    lastCas_ = c;
    bgLastCas_[static_cast<std::size_t>(bgOf(b))] = c;
    wrEnd_ = end;
    bgWrEnd_[static_cast<std::size_t>(bgOf(b))] = end;
    k.nextPre = std::max(k.nextPre, end + cfg_.tWR);
    if (autoPre) {
        k.open = false;
        k.conflictPre = false;
        k.nextAct = std::max(k.nextAct, k.nextPre + cfg_.tRPpb);
    }
    useBus(c + cfg_.wl);
    ctr_.wr++;
    ctr_.dataCycles++;
}

void BankState::block(int b, fabric::Cycle until) {
    Bank &k = banks_[static_cast<std::size_t>(b)];
    k.nextAct = std::max(k.nextAct, until);
}

} // namespace hbm
} // namespace memsim
