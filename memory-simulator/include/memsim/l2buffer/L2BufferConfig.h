#ifndef MEMSIM_L2BUFFER_L2_BUFFER_CONFIG_H
#define MEMSIM_L2BUFFER_L2_BUFFER_CONFIG_H

#include "memsim/api/MemParams.h"
#include <array>
#include <cstdint>

namespace memsim {

// Typed parameters of the TLM L2Buffer (TL2Bufless). Keys keep the ESL names
// of parameter_AI_bottom/L2Buf.csv (docs/external_impl/07_l2buffer.md 3.3)
// and default to the DV200 values. Latencies are L2 cycles.
struct L2BufferConfig {
    double ghz = 1.8;                   // l2b_clk_frequency (TopologyAndIDMap.cfg)
    std::uint32_t busBits = 512;        // bus_width: one DAT flit per L2 cycle per direction
    std::uint32_t maxReqBytes = 256;    // max_req_size (longer accesses are split; also the merge line)
    std::array<int, 4> subPorts{{1, 2, 1, 2}}; // sub_port_cnt_list (only sub-port 0 is used, doc 3.1)
    // Banks. bank_cnt is the physical total (2 groups x 4 = 8 banks, doc 08 3.7
    // / answers 一.1); banksPerGroup = bank_cnt / bank_group_cnt. bank_frequency_ratio
    // is the bank scheduling conflict window: the same physical bank is dispatched
    // at least that many L2 cycles apart (answers 一.2), not an access latency.
    int bankBusyCycles = 3;             // bank_frequency_ratio
    int bankLog = 6;                    // bank_log_size: one bank command per 64B unit
    int banksPerGroup = 4;              // bank_cnt / bank_group_cnt
    int bankGroups = 2;                 // bank_group_cnt
    bool bankHash = true;               // bank_intlv_correlate_pq_en (false: fixed bit xor)
    bool bankConflict = true;           // bank_conflict_en
    int bankStrategy = 0;               // bank_schd_strategy: 0 RR on read/write conflict, 1 write first
    // Queues.
    int reqFifo = 64;                   // req_fifo_capacity (informational: the HHA sends no REQ)
    int snpFifo = 64;                   // snp_fifo_capacity
    int mixQueue = 64;                  // mix_queue_capacity (transactions)
    int mergeBuffer = 32;               // merge_buffer_capacity (line entries)
    int rxDatBuf = 512;                 // rx_dat_buf_capacity (flits)
    int txDatBuf = 13;                  // tx_dat_buf_capacity (flits)
    int txRspBuf = 2;                   // tx_rsp_buf_capacity
    int rdBuf = 4;                      // rd_buf_depth (0: dispatch straight from the SNP FIFO)
    int corrBuf = 10;                   // correlation_buffer_capacity (per group)
    int pipeDepth = 12;                 // l2_pipe_depth (per group)
    // Latencies.
    int rxAsyncLat = 0;                 // rx_async_latency
    int wrBufLat = 5;                   // l2_wr_buf_latency
    int datLat = 0;                     // l2_dat_latency
    int txRspLat = 0;                   // tx_rsp_latency
    int creditCnt = 8;                  // chi_credit_cnt (REQ / RSP; informational)
    // Address de-interleave (docs/external_impl/08_interleaving.md 3.7): the
    // bank is computed on m_ramAddr = PA with the interleave over l2_buf_num
    // L2Buffers removed. 1 = no de-interleave (standalone); the HomeAgent sets
    // it to the HHA count when it runs with the shared Interleaver.
    int l2BufNum = 1;                   // l2_buf_num (G_L2 devCnt)
    int intlvLog = 9;                   // interleave_log_size + buffer_multiple_interleave_log_size
    // Spec 06 §4.1 direct-link concurrency (default 1 / false = legacy 1-port behavior).
    int rdLinkCnt = 1;                  // rd_link_cnt: parallel read links (spec 2: port1/port2)
    int wrLinkCnt = 1;                  // wr_link_cnt: parallel write links (spec 2: port3/port4)
    bool datSubPortEn = false;          // dat_sub_port_en: use sub_port_cnt_list[3] DAT sub-ports per link

    std::uint32_t busBytes() const { return busBits / 8; }
    std::uint32_t unitBytes() const { return 1u << bankLog; }
    int flitsPerUnit() const { return static_cast<int>((unitBytes() + busBytes() - 1) / busBytes()); }
    int txDatFlitsPerCycle() const { return rdLinkCnt * (datSubPortEn ? subPorts[3] : 1); }
    // TL2Bufless SNP / DAT seats: rx_async_latency + 3 (doc 4.2).
    int snpDatCredits() const { return (rxAsyncLat + 3) * rdLinkCnt; }

    // Throws std::runtime_error on unknown keys, invalid values, or keys of
    // features that are not modelled (compression, merge buffer cache, NUMA
    // check, fifolist, group scheduling) set to an enabling value.
    static L2BufferConfig from(const MemParams &p);
};

} // namespace memsim

#endif
