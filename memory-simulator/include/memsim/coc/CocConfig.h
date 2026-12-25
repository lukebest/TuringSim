#ifndef MEMSIM_COC_COC_CONFIG_H
#define MEMSIM_COC_COC_CONFIG_H

#include "memsim/api/MemParams.h"
#include <cstdint>

namespace memsim {

// Typed parameters of the TLM COC (coalesce buffer). Keys use the ESL names of
// parameter_AI_top/coalesce_buffer.cfg; defaults are the DV200 values of
// docs/external_impl/03_coc_coalesce_buffer.md 3.2. All latencies are COC
// cycles.
struct CocConfig {
    double ghz = 2.5;                  // p_frequency
    int ringPorts = 2;                 // p_ring_port_cnt
    int ioPorts = 1;                   // p_io_port_cnt (only 1 is supported)
    int pipeLanes = 4;                 // p_local_pipeline_cnt (power of two)
    int scheduleBuffer = 32;           // p_schedule_buffer_size
    int lockTable = 96;                // p_lock_table_capacity: per local pipe (4 pipes = 384 total)
    int txReqBuffer = 8;               // p_tx_req_buf_capacity
    int bypassFifo = 2;                // p_bypass_fifo_size
    std::uint32_t busBits = 512;       // p_bus_size_in_bit (DAT flit = busBits / 8 bytes)
    std::uint32_t cachelineBytes = 256; // p_cacheline_size
    std::uint32_t interleaveBytes = 512; // p_interleave_size (pipe lane selection)
    int sectors = 4;                   // p_sector_cnt (per cache line)
    int maxCoalesce = 10;              // p_coalesce_buffer_max_coalesce_number (members per entry)
    int coalesceDomainCores = 20;      // p_coalesce_domain_core_cnt (informational: the ring topology decides)
    int datFlitsPerCycle = 2;          // p_dat_flit_throughput (per direction)
    int schdBufFullPolicy = 0;         // p_schdbuf_full_policy: 0 bypass, 1 back-pressure the ring
    bool dozeBypass = true;            // p_doze_req_bypass_en: lock table full -> bypass FIFO
    bool dozeDirectBypass = false;     // p_doze_direct_bypass: opt-in direct lockWaiters_ -> bypass promotion (default legacy wake)
    // Downstream read REQ limiter (accumulator decay, doc 4.3).
    bool rdReqLimit = true;            // p_coalesce_buffer_rd_txreq_limit_en
    double rdReqLimitBytesPerCycle = 62; // p_coalesce_buffer_rd_txreq_limit_bytes_per_cycle
    double rdReqLimitThreshold = 4096; // p_coalesce_buffer_rd_txreq_limit_threshold
    // Rx / tx buffer latencies (p_rx_*_buffer_lat / p_tx_*_buffer_lat).
    int rxReqLat = 1, rxRspLat = 1, rxDatLat = 1;
    int txReqLat = 1, txRspLat = 1, txDatLat = 1;
    // IO port send window: requests are held in the tx request buffer while
    // this many transactions already wait for the 3DIO (p_tx_req_buffer_size).
    // 14 per channel, 2 channels per COC.
    int ioSendWindow = 28;
    // Optional L1.5 tag always-hit mode (docs/external_impl/tc_spec.md bl* cases).
    // Full L1.5 tag SRAM is not modelled: p_tag_enable=1 requires p_tag_always_hit=1.
    bool tagEnable = false;            // p_tag_enable
    bool tagAlwaysHit = false;         // p_tag_always_hit
    int cacheRdLat = 9;                // p_cache_rd_lat (cycles)
    // ESL CHI alignment options (docs/external_impl/03_coc_coalesce_buffer.md 4.5).
    bool topUseSnpForReq = false;      // p_top_use_snp_channel_for_req
    int channelIntlvBit = 10;          // p_channel_interleave_bit
    int xorIntlvLoopCnt = 3;           // p_xor_interleave_loop_cnt
    bool strictOrderEn = false;        // p_strict_order_en (CompDBIDResp, CompAck, WriteNoSnpFull)
    bool writeBypass = true;           // p_write_bypass_en (WriteNoSnpFull bypasses SchdBuf/LockTable)

    std::uint32_t datFlitBytes() const { return busBits / 8; }
    std::uint32_t sectorBytes() const { return cachelineBytes / static_cast<std::uint32_t>(sectors); }

    // Throws std::runtime_error on unknown keys, invalid values, or keys of
    // features that are not modelled (tag / L1.5 cache, CACHE_PORT, DIDT,
    // timeouts, SNP-for-REQ, parallel coalescing) set to an enabling value.
    static CocConfig from(const MemParams &p);
};

} // namespace memsim

#endif
