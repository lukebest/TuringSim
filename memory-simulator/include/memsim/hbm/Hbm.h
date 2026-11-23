#ifndef MEMSIM_HBM_HBM_H
#define MEMSIM_HBM_HBM_H

// TLM HBM memory subsystem (docs/external_impl/05_memory_subsystem.md), the
// default timing path HBM_121: HHA -> TDdrInt (AXI) -> LPSystemTop -> LPINTF
// -> DRAMSim. One Hbm per HHA (LPSystemTop), one channel per HHA DMC
// (mbridge_channels), each channel an IDmc for the HomeAgent:
//
//   IDmc::issue ─▶ TDM wake-up (Tdm) ─▶ AXI AR / AW + W (DdrInterface, DMC clock)
//     ─▶ ctrl_latency ─▶ Dmc: burst queues, FR-FCFS, bank timing, refresh (DFI clock)
//     ─▶ read data ─▶ AXI R ─▶ done | write taken into the queue ─▶ AXI B ─▶ done
//
// Peak per channel: one BL8 burst (JEDEC_DATA_BUS_BITS x BL = 32B) per DFI
// cycle = 32B / 0.834 ns = 38.4 GB/s. (Doc 5.1 writes 256 bit x 9600 Mbps
// = 307.2 GB/s, counting the data rate twice: 256 bit is per DFI beat at
// 1.2 GHz, 9600 Mbps is per pin of the 32-bit JEDEC bus.)
//
// The functional layer (MemoryModule, PV / TLM sparse page memory) is not
// modelled: CHI-lite transactions carry no data.
#include "fabric/Kernel.h"
#include "memsim/api/HbmIf.h"
#include "memsim/hbm/DdrInterface.h"
#include "memsim/hbm/HbmConfig.h"
#include "memsim/hbm/Tdm.h"
#include "memsim/hbm/dmc/Dmc.h"
#include <memory>
#include <vector>

namespace memsim {

class Hbm {
  public:
    Hbm(const HbmConfig &cfg, fabric::SimKernel &k, HbmCounters &ctr, int channels);
    ~Hbm();

    IDmc &channel(int i);
    int channels() const { return static_cast<int>(ch_.size()); }
    bool busy() const;
    const HbmConfig &config() const { return cfg_; }

  private:
    class Channel;
    const HbmConfig cfg_;
    hbm::Tdm tdm_;
    std::vector<std::unique_ptr<Channel>> ch_;
};

std::unique_ptr<Hbm> makeHbm(const HbmConfig &cfg, fabric::SimKernel &k, HbmCounters &ctr, int channels);

} // namespace memsim

#endif
