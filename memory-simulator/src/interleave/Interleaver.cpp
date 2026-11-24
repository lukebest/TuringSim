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
    if ((lin >> cfg_->msdSizeMsb) != 0) {
        char hex[32];
        std::snprintf(hex, sizeof hex, "%llx", static_cast<unsigned long long>(pa));
        throw std::out_of_range(std::string("interleaver: address 0x") + hex +
                                " is outside the MSD window (msd_size_msb=" + std::to_string(cfg_->msdSizeMsb) + ")");
    }
    switch (cfg_->mode) {
    case 1: return intlv::dawMode1(*cfg_, lin);
    case 3: return intlv::dawMode3(*cfg_, lin);
    default: return intlv::dawMode4(*cfg_, lin);
    }
}

std::shared_ptr<const Interleaver> makeInterleaver(const MemParams &params, int hhaNum) {
    return std::make_shared<const Interleaver>(params, hhaNum);
}

} // namespace memsim
