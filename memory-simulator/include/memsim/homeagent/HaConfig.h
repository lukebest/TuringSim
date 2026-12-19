#ifndef MEMSIM_HOMEAGENT_HA_CONFIG_H
#define MEMSIM_HOMEAGENT_HA_CONFIG_H

#include "memsim/api/MemParams.h"
#include "memsim/hbm/HbmConfig.h"
#include "memsim/l2buffer/L2BufferConfig.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace memsim {

// Typed parameters of the TLM Home Agent. hha.conf keys keep their ESL names
// (parameter_AI_bottom/hha.conf, docs/external_impl/02_ha_node.md 3.4) and
// default to the DV200 values; clocks follow TopologyAndIDMap.cfg (doc 2.3).
// Keys without a p_ prefix belong to this model only (stand-ins for the
// L2Buffer / HBM that are not modelled yet; values to be confirmed).
// Latencies are HHA cycles unless the name says otherwise.
struct HaConfig {
    // Clocks (doc 2.3). The NoC clock comes from the bound port.
    double ghz = 1.8;                  // hha_frequency
    double dmcGhz = 1.6;               // dmc_frequency (hbm_dmc)

    // hha.conf
    int dataDelay = 2;                 // p_hha_data_delay: data ready -> DAT tx
    std::array<int, 4> subPorts{{1, 2, 1, 2}}; // p_sub_port_cnt_list (REQ, RSP, SNP, DAT)
    int ingressQueues = 1;             // p_ingress_queue_num (rx -> protocol queue per cycle)
    int reqMemSize = 512;              // p_req_mem_size (informational; unit to be confirmed)
    int rxReqDepth = 10;               // p_rx_req_buffer_depth (full -> NoC back-pressure)
    int txReqDepth = 17;               // p_tx_req_buffer_depth (informational: the HA sends no REQ)
    int txDatBufDepth = 0;             // p_tx_dat_buffer_depth (0 = unlimited; calibrated: 20 choked HA egress on ll17)
    int l2Count = 3;                   // p_l2_cnt_per_hha
    int pipelines = 2;                 // p_pipelineCnt
    int hardens = 1;                   // p_hardenCnt (informational)
    std::uint32_t dmcBusBits = 256;    // p_dmcDatBusWidthInBit
    std::uint32_t dmcBurstBytes = 32;  // p_dmcBusrtSizeInByte
    int sectors = 4;                   // p_sectorNumPerCacheLine
    int dirSets = 512;                 // p_dirSetCntPerL2
    int dirWays = 10;                  // p_l2CacheDirWayCnt (informational: no snoopers in CHI-lite)
    int tagWays = 10;                  // p_l2CacheTagWayCnt
    int protocolQueue = 88;            // p_protocol_que_depth (per HHA, shared by pipelines)
    int lockTable = 192;               // p_lock_table_capacity (per HHA, shared by pipelines)
    int lockCapacity = 128;            // p_ha_lock_capacity: effective shared-pool cap (0 = use lockTable)
    int lockTablePerPipe = 0;          // p_lock_table_per_pipe: direct per-pipeline override (0 = lockTable)
    int mergeBuffer = 62;              // p_merge_buffer_capacity (per HHA, shared by pipelines)
    // Round 20: the hha.conf capacities are per HHA and shared by all pipelines
    // (06_hha_l2buf.md 3.3, Round 12 semantics). Set p_ha_shared_pools=0 for the
    // Round 19 split capacity behaviour (useful for A/B ablations).
    bool sharedPools = true;           // p_ha_shared_pools
    double dmcPerPipe = 1.0;           // p_dmc_cnt_per_pipe
    bool txDatLimit = true;            // p_txdat_limit_en
    double txDatLimitBytesPerCycle = 44; // p_txdat_limit_byte_per_cycle (per DAT flit period)
    double txDatLimitThreshold = 1024; // p_txdat_limit_threshold
    int retryManyCnt = 5;              // p_retry_many_cnt_threshold
    int retryManyTimeoutCycles = 10000; // p_retry_many_timeout_cycle_threshold

    // Model parameters (not in hha.conf).
    std::uint32_t cachelineBytes = 256; // cacheline_size
    int tagLatency = 2;                // tag_latency: tag/dir lookup
    // L2 data store: the L2Buffer model, configured by the l2b.<key> params
    // (L2Buf.csv names), or the simple stub (l2_latency / l2_bus_bytes).
    enum class L2Model { L2Buffer, Stub };
    L2Model l2Model = L2Model::L2Buffer; // l2_model: l2buffer | stub
    L2BufferConfig l2b;                // l2b.<key>
    int l2Latency = 16;                // l2_latency: stub access (~ l2_pipe_depth 12 + rx/correlation)
    std::uint32_t l2BusBytes = 128;    // l2_bus_bytes: stub bytes per HHA cycle per direction
    // DRAM behind the DMCs: the HBM model, configured by the hbm.<key> params
    // (public.ini / pi_tdm.ini / hbmsystem.ini / hbm3_9600M.ini names), one
    // channel per DMC; or the stub (the hbm.<key> pin rate of 38.4 GB/s per
    // channel at dmc_latency_ns).
    enum class DmcModel { Hbm, Stub };
    DmcModel dmcModel = DmcModel::Hbm; // dmc_model: hbm | stub
    HbmConfig hbm;                     // hbm.<key>
    double dmcLatencyNs = 60;          // dmc_latency_ns: stub read latency
    bool l2AllocOnReadMiss = true;     // l2_alloc_on_read_miss
    // ESL CHI alignment options (DMT/DCT proxy + strict-order CompDBIDResp/CompAck).
    bool strictOrderEn = false;        // p_strict_order_en
    bool d2dUseSnpChannel = true;      // p_d2d_use_snp_channel
    bool proxyL2Cache = true;          // p_proxy_l2_cache_en
    bool dirGlobalSets = true;         // p_dir_global_set_en (true = global sets 0..dirSets-1; false = dirSets per L2 slice, 3 slices total)
    // Round 23 experimental TagDir set mapping (0 = Round 22 behavior).
    int dirSetMode = 0;                // p_dir_set_mode (0..5)
    int dirSetMsbBit = 37;             // p_dir_set_msb_bit (0..63, used by mode 5)
    // The remote HA drops the CompAck a proxy HA would send back on RespSepData, so by
    // default it is not emitted at all (it would only burn SLLC RSP bandwidth).
    bool d2dRespCompAck = false;       // p_d2d_resp_comp_ack

    // Spec 06 §3.3-3.4 fixed-stage latencies (HHA cycles, default 0 = legacy)
    // and optional buffer capacity caps (0 = unlimited).
    int reqLatRingToRx = 0;            // p_req_lat_ring_to_rxReqBuf (spec 9)
    int datLatRingToRx = 0;            // p_dat_lat_ring_to_rxDatBuf (spec 2)
    int pipelineDepth = 0;             // p_pipelineDepth (spec 5)
    int pipeline2Delay = 0;            // p_pipeline2_delay (spec 12)
    int txLatDirectL2 = 0;             // p_tx_lat_direct_l2 (spec 5)
    int ingressBufDepth = 0;           // p_ingress_buf_depth (spec 31; 0 = unlimited)
    int missBufCapacity = 0;           // p_miss_buf_capacity (spec 88) per HHA: split across pipelines
    int missBufPerPipe = 0;            // p_miss_buf_per_pipe: direct per-pipeline override (0 = derive)
    int datBufSize = 0;                // p_datbuf_size (spec 256; 0 = unlimited)
    // Model knob: besides holding a response in the TX DAT buffer (ESL behaviour), also
    // pause read dispatch while the buffer is full. Off = only the response stage stalls.
    bool txDatDispatchGate = false;     // p_tx_dat_dispatch_gate

    std::uint32_t sectorBytes() const { return cachelineBytes / static_cast<std::uint32_t>(sectors); }
    // Protocol-queue slots one pipeline owns in split mode (Round 19). Round 20 uses
    // one shared per-HHA pool (protocolQueue slots) by default.
    int protocolQueuePerPipeCount() const {
        const int p = std::max(1, pipelines);
        return std::max(1, (protocolQueue + p - 1) / p);
    }
    // Miss-buffer credits one pipeline owns in split mode.
    int missBufPerPipeCount() const {
        if (missBufPerPipe > 0) return missBufPerPipe;
        if (missBufCapacity <= 0) return 0;
        const int p = std::max(1, pipelines);
        return std::max(1, (missBufCapacity + p - 1) / p);
    }
    // Line-lock entries one pipeline owns in split mode.
    int lockTablePerPipeCount() const {
        if (lockTablePerPipe > 0) return lockTablePerPipe;
        const int p = std::max(1, pipelines);
        return std::max(1, (lockTable + p - 1) / p);
    }
    // Effective pool capacities after Round 20 shared-pool selection. A direct
    // p_*_per_pipe override keeps that resource split per pipeline so existing
    // per-pipeline A/B knobs and tests stay meaningful.
    bool lockPoolsShared() const { return sharedPools && lockTablePerPipe <= 0; }
    bool missPoolsShared() const { return sharedPools && missBufPerPipe <= 0; }
    int protocolQueuePoolCount() const {
        return sharedPools ? std::max(1, protocolQueue) : protocolQueuePerPipeCount();
    }
    int lockTablePoolCount() const {
        if (!lockPoolsShared()) return lockTablePerPipeCount();
        const int cap = lockCapacity > 0 ? lockCapacity : lockTable;
        return std::max(1, cap);
    }
    int missBufPoolCount() const {
        return missPoolsShared() ? missBufCapacity : missBufPerPipeCount();
    }
    std::uint32_t dmcBytesPerCycle() const { return dmcBusBits / 8; }
    // Total DMCs of the HA (pipelines * p_dmc_cnt_per_pipe, at least 1).
    int dmcCount() const;

    // Throws std::runtime_error on unknown keys, invalid values, or keys of
    // features that are not modelled (compression / TMetaMem, PV side band,
    // SDMA, DIDT, multi-die split) set to an enabling value.
    static HaConfig from(const MemParams &p);
};

} // namespace memsim

#endif
