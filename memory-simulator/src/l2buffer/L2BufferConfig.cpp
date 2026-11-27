#include "memsim/l2buffer/L2BufferConfig.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>

namespace memsim {

namespace {

const std::set<std::string> kKeys = {
    "l2b_clk_frequency",
    "bus_width",
    "max_req_size",
    "sub_port_cnt_list",
    "bank_frequency_ratio",
    "bank_log_size",
    "bank_cnt",
    "bank_group_cnt",
    "bank_intlv_correlate_pq_en",
    "bank_conflict_en",
    "bank_schd_strategy",
    "req_fifo_capacity",
    "snp_fifo_capacity",
    "mix_queue_capacity",
    "merge_buffer_capacity",
    "rx_dat_buf_capacity",
    "tx_dat_buf_capacity",
    "tx_rsp_buf_capacity",
    "rd_buf_depth",
    "correlation_buffer_capacity",
    "l2_pipe_depth",
    "rx_async_latency",
    "l2_wr_buf_latency",
    "l2_dat_latency",
    "tx_rsp_latency",
    "chi_credit_cnt",
    "l2_buf_num",
    "interleave_log_size",
    "rd_link_cnt",
    "wr_link_cnt",
    "dat_sub_port_en",
};

// QoS / retry / 3DSRAM knobs of L2Buf.csv: accepted, not used (CHI-lite has no
// QoS, RETRY or PCrdGrant).
const std::set<std::string> kInformational = {
    "high_qos_req_fifo_capacity", "high_qos_threshold",      "reserve_max_cnt",
    "retry_threshold",            "pgrant_threshold",        "l2_master_qos_level_num",
    "l2_mata_qos_level_num",      "l2_pgrant_qos_wrr_ratio", "l2_low_retry_qos_threshold",
    "level1_bank_log_size",       "level1_bank_cnt",         "merge_buffer_cache_capacity",
    "l2_compression_latency",     "l2_decompression_latency",
};

const std::map<std::string, std::string> kNotModelled = {
    {"l2_compression_enable", "compression"},
    {"merge_buffer_cache_enable", "merge buffer cache"},
    {"numa_l2buffer_local_en", "NUMA locality check"},
    {"l2_fifolist_en", "fifolist transactions"},
    {"bank_group_schd_en", "bank group scheduling"},
};

int positiveInt(const MemParams &p, const std::string &k, int def) {
    double v = p.num(k, def);
    if (v < 1 || v != std::floor(v)) throw std::runtime_error("l2buffer param '" + k + "' must be a positive integer");
    return static_cast<int>(v);
}

int nonNegativeInt(const MemParams &p, const std::string &k, int def) {
    double v = p.num(k, def);
    if (v < 0 || v != std::floor(v))
        throw std::runtime_error("l2buffer param '" + k + "' must be a non-negative integer");
    return static_cast<int>(v);
}

bool powerOfTwo(std::uint64_t v) { return v && (v & (v - 1)) == 0; }

std::array<int, 4> subPortList(const std::string &text) {
    std::array<int, 4> out{};
    std::istringstream in(text);
    std::string tok;
    int n = 0;
    bool ok = true;
    while (ok && std::getline(in, tok, ',')) {
        try {
            std::size_t used = 0;
            const int v = std::stoi(tok, &used);
            ok = used == tok.size() && v >= 1 && n < 4;
            if (ok) out[n++] = v;
        } catch (const std::exception &) {
            ok = false;
        }
    }
    if (!ok || n != 4) throw std::runtime_error("l2buffer param 'sub_port_cnt_list' must be 4 positive integers");
    return out;
}

} // namespace

L2BufferConfig L2BufferConfig::from(const MemParams &p) {
    for (const auto &kv : p.values()) {
        auto nm = kNotModelled.find(kv.first);
        if (nm != kNotModelled.end()) {
            if (kv.second != "0" && kv.second != "false")
                throw std::runtime_error("l2buffer param '" + kv.first + "': " + nm->second +
                                         " is not modelled (set it to 0)");
            continue;
        }
        if (!kKeys.count(kv.first) && !kInformational.count(kv.first))
            throw std::runtime_error("unknown l2buffer param '" + kv.first + "'");
    }
    L2BufferConfig c;
    c.ghz = p.num("l2b_clk_frequency", c.ghz);
    if (!(c.ghz > 0)) throw std::runtime_error("l2buffer param 'l2b_clk_frequency' must be positive");
    c.busBits = static_cast<std::uint32_t>(positiveInt(p, "bus_width", static_cast<int>(c.busBits)));
    c.maxReqBytes = static_cast<std::uint32_t>(positiveInt(p, "max_req_size", static_cast<int>(c.maxReqBytes)));
    if (p.has("sub_port_cnt_list")) c.subPorts = subPortList(p.str("sub_port_cnt_list", ""));
    c.bankBusyCycles = positiveInt(p, "bank_frequency_ratio", c.bankBusyCycles);
    c.bankLog = nonNegativeInt(p, "bank_log_size", c.bankLog);
    // bank_cnt is the physical total over both groups (answers 一.1):
    // banksPerGroup = bank_cnt / bank_group_cnt.
    c.bankGroups = positiveInt(p, "bank_group_cnt", c.bankGroups);
    const int banksTotal = positiveInt(p, "bank_cnt", c.banksPerGroup * c.bankGroups);
    if (banksTotal % c.bankGroups != 0)
        throw std::runtime_error("l2buffer param 'bank_cnt' (physical total) must be a multiple of 'bank_group_cnt'");
    c.banksPerGroup = banksTotal / c.bankGroups;
    c.bankHash = p.flag("bank_intlv_correlate_pq_en", c.bankHash);
    c.bankConflict = p.flag("bank_conflict_en", c.bankConflict);
    c.bankStrategy = nonNegativeInt(p, "bank_schd_strategy", c.bankStrategy);
    c.reqFifo = positiveInt(p, "req_fifo_capacity", c.reqFifo);
    c.snpFifo = positiveInt(p, "snp_fifo_capacity", c.snpFifo);
    c.mixQueue = positiveInt(p, "mix_queue_capacity", c.mixQueue);
    c.mergeBuffer = positiveInt(p, "merge_buffer_capacity", c.mergeBuffer);
    c.rxDatBuf = positiveInt(p, "rx_dat_buf_capacity", c.rxDatBuf);
    c.txDatBuf = positiveInt(p, "tx_dat_buf_capacity", c.txDatBuf);
    c.txRspBuf = positiveInt(p, "tx_rsp_buf_capacity", c.txRspBuf);
    c.rdBuf = nonNegativeInt(p, "rd_buf_depth", c.rdBuf);
    c.corrBuf = nonNegativeInt(p, "correlation_buffer_capacity", c.corrBuf);
    c.pipeDepth = positiveInt(p, "l2_pipe_depth", c.pipeDepth);
    c.rxAsyncLat = nonNegativeInt(p, "rx_async_latency", c.rxAsyncLat);
    c.wrBufLat = nonNegativeInt(p, "l2_wr_buf_latency", c.wrBufLat);
    c.datLat = nonNegativeInt(p, "l2_dat_latency", c.datLat);
    c.txRspLat = nonNegativeInt(p, "tx_rsp_latency", c.txRspLat);
    c.creditCnt = positiveInt(p, "chi_credit_cnt", c.creditCnt);
    c.l2BufNum = positiveInt(p, "l2_buf_num", c.l2BufNum);
    c.intlvLog = nonNegativeInt(p, "interleave_log_size", c.intlvLog);
    c.rdLinkCnt = positiveInt(p, "rd_link_cnt", c.rdLinkCnt);
    c.wrLinkCnt = positiveInt(p, "wr_link_cnt", c.wrLinkCnt);
    c.datSubPortEn = p.flag("dat_sub_port_en", c.datSubPortEn);

    if (c.busBits % 8 != 0) throw std::runtime_error("l2buffer param 'bus_width' must be a multiple of 8");
    if (c.bankLog > 20) throw std::runtime_error("l2buffer param 'bank_log_size' is too large");
    if (!powerOfTwo(c.maxReqBytes) || c.maxReqBytes < c.unitBytes())
        throw std::runtime_error("l2buffer param 'max_req_size' must be a power of two of at least one bank unit");
    if (static_cast<std::uint32_t>(c.rxDatBuf) * c.busBytes() < c.maxReqBytes)
        throw std::runtime_error("l2buffer param 'rx_dat_buf_capacity' must hold one max_req_size request");
    if (c.bankStrategy > 1) throw std::runtime_error("l2buffer param 'bank_schd_strategy' must be 0 or 1");
    // A blocked read holds its rd_buf slot and its transaction: keep room for
    // the older transactions it waits for.
    if (c.mixQueue <= std::max(1, c.rdBuf))
        throw std::runtime_error("l2buffer param 'mix_queue_capacity' must exceed 'rd_buf_depth'");
    return c;
}

} // namespace memsim
