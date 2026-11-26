#include "memsim/api/Interleave.h"
#include "memsim/interleave/DawModes.h"
#include "memsim/interleave/InterleaveConfig.h"
#include <cstdio>
#include <stdexcept>
#include <string>

namespace memsim {

Interleaver::Interleaver(const MemParams &params, int hhaNum)
    : cfg_(std::make_unique<InterleaveConfig>(InterleaveConfig::from(params, hhaNum))), hhaNum_(hhaNum),
      intlvLog_(cfg_->intlvLog), msdWindowBase_(cfg_->msdWindowBase) {}

Interleaver::~Interleaver() = default;

int Interleaver::mode() const { return cfg_->mode; }

int Interleaver::memDieNum() const { return cfg_->memDieNum; }

// Every mode builds the COC local pipe from two bits ({symIdDMC&1, ioPortId}
// or symIdBA&3 or two address XORs), so it never exceeds 3.
int Interleaver::maxCobLocalPipeId() const { return 3; }

DawResult Interleaver::daw(std::uint64_t pa) const {
    if (pa < cfg_->msdWindowBase) {
        char hex[32];
        std::snprintf(hex, sizeof hex, "%llx", static_cast<unsigned long long>(pa));
        throw std::out_of_range(std::string("interleaver: address 0x") + hex + " is below msd_window_base");
    }
    const std::uint64_t lin = pa - cfg_->msdWindowBase;
    const int limitShift = cfg_->ipolyClip ? (cfg_->msdSizeMsb + 1) : cfg_->msdSizeMsb;
    if (limitShift < 64 && (lin >> limitShift) != 0) {
        char hex[32];
        std::snprintf(hex, sizeof hex, "%llx", static_cast<unsigned long long>(pa));
        throw std::out_of_range(std::string("interleaver: address 0x") + hex +
                                " is outside the MSD window (msd_size_msb=" + std::to_string(cfg_->msdSizeMsb) + ")");
    }
    DawResult d;
    switch (cfg_->mode) {
    case 1: d = intlv::dawMode1(*cfg_, lin); break;
    case 3: d = intlv::dawMode3(*cfg_, lin); break;
    default: d = intlv::dawMode4(*cfg_, lin); break;
    }
    // COC local set id (0..63, invariant within a 512 B block, doc 08 §3.9).
    int cocSet = 0;
    for (int b = 0; b < 6; ++b) {
        const int v = static_cast<int>(((pa >> (14 + b)) ^ (pa >> (20 + b)) ^ (pa >> (26 + b))) & 1ULL);
        cocSet |= v << b;
    }
    d.cocLocalSetId = cocSet;
    // HHA peekAddrBank (0..7, doc 08 §3.7): remove pipe bit (bit 9) before computing
    // X = currInterAddr >> 6 so bankLo is independent of pqId = (pa >> 9) & 1.
    const std::uint64_t pipeRemoved = (((pa >> cfg_->intlvLog) >> 1) << cfg_->intlvLog) |
                                      (pa & ((std::uint64_t(1) << cfg_->intlvLog) - 1));
    const std::uint64_t x = pipeRemoved >> 6;
    const int bankLo = static_cast<int>((x ^ (x >> 1) ^ (x >> 2) ^ (x >> 3)) & 3ULL);
    const int pqId = static_cast<int>((pa >> cfg_->intlvLog) & 1ULL);
    d.hhaBank = (pqId << 2) | bankLo;
    // L3T SelectCQ mode 1 (0..3, doc 08 §3.10): even/odd bit parity over pa[47:7].
    int evenP = 0, oddP = 0;
    for (int b = 7; b < 48; b += 2) evenP ^= static_cast<int>((pa >> b) & 1ULL);
    for (int b = 8; b < 48; b += 2) oddP ^= static_cast<int>((pa >> b) & 1ULL);
    d.l3tCqId = (evenP << 1) | oddP;
    return d;
}

std::shared_ptr<const Interleaver> makeInterleaver(const MemParams &params, int hhaNum) {
    return std::make_shared<const Interleaver>(params, hhaNum);
}

} // namespace memsim
