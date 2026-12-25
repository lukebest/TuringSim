#include "memsim/coc/CocConfig.h"
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

namespace memsim {

namespace {

const std::set<std::string> kKeys = {
    "p_frequency",
    "p_ring_port_cnt",
    "p_io_port_cnt",
    "p_local_pipeline_cnt",
    "p_schedule_buffer_size",
    "p_lock_table_capacity",
    "p_tx_req_buf_capacity",
    "p_bypass_fifo_size",
    "p_bus_size_in_bit",
    "p_cacheline_size",
    "p_interleave_size",
    "p_sector_cnt",
    "p_coalesce_buffer_max_coalesce_number",
    "p_coalesce_domain_core_cnt",
    "p_dat_flit_throughput",
    "p_schdbuf_full_policy",
    "p_doze_req_bypass_en",
    "p_doze_direct_bypass",
    "p_coalesce_buffer_rd_txreq_limit_en",
    "p_coalesce_buffer_rd_txreq_limit_bytes_per_cycle",
    "p_coalesce_buffer_rd_txreq_limit_threshold",
    "p_rx_req_buffer_lat",
    "p_rx_rsp_buffer_lat",
    "p_rx_dat_buffer_lat",
    "p_tx_req_buffer_lat",
    "p_tx_rsp_buffer_lat",
    "p_tx_dat_buffer_lat",
    "p_tx_req_buffer_size",
    "p_tag_enable",
    "p_tag_always_hit",
    "p_cache_rd_lat",
    "p_top_use_snp_channel_for_req",
    "p_channel_interleave_bit",
    "p_xor_interleave_loop_cnt",
    "p_strict_order_en",
    "p_write_bypass_en",
};

// Features the model does not implement: accepted only with the value that
// switches them off.
const std::map<std::string, std::string> kNotModelled = {
    {"p_cache_port_cnt", "CACHE_PORT (only used with the tag)"},
    {"p_didt_monitor_enable", "DIDT monitor"},
    {"p_lock_table_timeout_cycle", "lock table timeout / RETRY"},
    {"p_schd_buf_timeout_cycle", "schedule buffer timeout"},
    {"p_coalesce_parallel_enable", "parallel coalescing"},
};

int positiveInt(const MemParams &p, const std::string &k, int def) {
    double v = p.num(k, def);
    if (v < 1 || v != std::floor(v)) throw std::runtime_error("coc param '" + k + "' must be a positive integer");
    return static_cast<int>(v);
}

int nonNegativeInt(const MemParams &p, const std::string &k, int def) {
    double v = p.num(k, def);
    if (v < 0 || v != std::floor(v)) throw std::runtime_error("coc param '" + k + "' must be a non-negative integer");
    return static_cast<int>(v);
}

double positive(const MemParams &p, const std::string &k, double def) {
    double v = p.num(k, def);
    if (!(v > 0)) throw std::runtime_error("coc param '" + k + "' must be positive");
    return v;
}

bool powerOfTwo(std::uint64_t v) { return v && (v & (v - 1)) == 0; }

} // namespace

CocConfig CocConfig::from(const MemParams &p) {
    for (const auto &kv : p.values()) {
        auto nm = kNotModelled.find(kv.first);
        if (nm != kNotModelled.end()) {
            if (kv.second != "0" && kv.second != "false")
                throw std::runtime_error("coc param '" + kv.first + "': " + nm->second + " is not modelled (set it to 0)");
            continue;
        }
        if (!kKeys.count(kv.first)) throw std::runtime_error("unknown coc param '" + kv.first + "'");
    }
    CocConfig c;
    c.ghz = positive(p, "p_frequency", c.ghz);
    c.ringPorts = positiveInt(p, "p_ring_port_cnt", c.ringPorts);
    c.ioPorts = positiveInt(p, "p_io_port_cnt", c.ioPorts);
    c.pipeLanes = positiveInt(p, "p_local_pipeline_cnt", c.pipeLanes);
    c.scheduleBuffer = positiveInt(p, "p_schedule_buffer_size", c.scheduleBuffer);
    c.lockTable = positiveInt(p, "p_lock_table_capacity", c.lockTable);
    c.txReqBuffer = positiveInt(p, "p_tx_req_buf_capacity", c.txReqBuffer);
    c.bypassFifo = positiveInt(p, "p_bypass_fifo_size", c.bypassFifo);
    c.busBits = static_cast<std::uint32_t>(positiveInt(p, "p_bus_size_in_bit", static_cast<int>(c.busBits)));
    c.cachelineBytes = static_cast<std::uint32_t>(positiveInt(p, "p_cacheline_size", static_cast<int>(c.cachelineBytes)));
    c.interleaveBytes =
        static_cast<std::uint32_t>(positiveInt(p, "p_interleave_size", static_cast<int>(c.interleaveBytes)));
    c.sectors = positiveInt(p, "p_sector_cnt", c.sectors);
    c.maxCoalesce = positiveInt(p, "p_coalesce_buffer_max_coalesce_number", c.maxCoalesce);
    c.coalesceDomainCores = positiveInt(p, "p_coalesce_domain_core_cnt", c.coalesceDomainCores);
    c.datFlitsPerCycle = positiveInt(p, "p_dat_flit_throughput", c.datFlitsPerCycle);
    c.schdBufFullPolicy = nonNegativeInt(p, "p_schdbuf_full_policy", c.schdBufFullPolicy);
    c.dozeBypass = p.flag("p_doze_req_bypass_en", c.dozeBypass);
    c.dozeDirectBypass = p.flag("p_doze_direct_bypass", c.dozeDirectBypass);
    c.rdReqLimit = p.flag("p_coalesce_buffer_rd_txreq_limit_en", c.rdReqLimit);
    c.rdReqLimitBytesPerCycle =
        positive(p, "p_coalesce_buffer_rd_txreq_limit_bytes_per_cycle", c.rdReqLimitBytesPerCycle);
    c.rdReqLimitThreshold = positive(p, "p_coalesce_buffer_rd_txreq_limit_threshold", c.rdReqLimitThreshold);
    c.rxReqLat = nonNegativeInt(p, "p_rx_req_buffer_lat", c.rxReqLat);
    c.rxRspLat = nonNegativeInt(p, "p_rx_rsp_buffer_lat", c.rxRspLat);
    c.rxDatLat = nonNegativeInt(p, "p_rx_dat_buffer_lat", c.rxDatLat);
    c.txReqLat = nonNegativeInt(p, "p_tx_req_buffer_lat", c.txReqLat);
    c.txRspLat = nonNegativeInt(p, "p_tx_rsp_buffer_lat", c.txRspLat);
    c.txDatLat = nonNegativeInt(p, "p_tx_dat_buffer_lat", c.txDatLat);
    c.ioSendWindow = positiveInt(p, "p_tx_req_buffer_size", c.ioSendWindow);
    c.tagEnable = p.flag("p_tag_enable", c.tagEnable);
    c.tagAlwaysHit = p.flag("p_tag_always_hit", c.tagAlwaysHit);
    c.cacheRdLat = nonNegativeInt(p, "p_cache_rd_lat", c.cacheRdLat);
    c.topUseSnpForReq = p.flag("p_top_use_snp_channel_for_req", c.topUseSnpForReq);
    c.channelIntlvBit = nonNegativeInt(p, "p_channel_interleave_bit", c.channelIntlvBit);
    c.xorIntlvLoopCnt = positiveInt(p, "p_xor_interleave_loop_cnt", c.xorIntlvLoopCnt);
    c.strictOrderEn = p.flag("p_strict_order_en", c.strictOrderEn);
    c.writeBypass = p.flag("p_write_bypass_en", c.writeBypass);

    if (c.tagEnable && !c.tagAlwaysHit)
        throw std::runtime_error(
            "coc param 'p_tag_enable': full L1.5 tag SRAM is not modelled (set p_tag_always_hit=1 or p_tag_enable=0)");
    if (c.ioPorts != 1) throw std::runtime_error("coc param 'p_io_port_cnt': only 1 IO port is supported");
    if (!powerOfTwo(static_cast<std::uint64_t>(c.pipeLanes)))
        throw std::runtime_error("coc param 'p_local_pipeline_cnt' must be a power of two");
    if (!powerOfTwo(c.interleaveBytes)) throw std::runtime_error("coc param 'p_interleave_size' must be a power of two");
    if (!powerOfTwo(c.cachelineBytes)) throw std::runtime_error("coc param 'p_cacheline_size' must be a power of two");
    if (c.cachelineBytes % static_cast<std::uint32_t>(c.sectors) != 0 || !powerOfTwo(c.sectorBytes()))
        throw std::runtime_error("coc param 'p_sector_cnt' must split the cache line into power-of-two sectors");
    if (c.busBits % 8 != 0) throw std::runtime_error("coc param 'p_bus_size_in_bit' must be a multiple of 8");
    if (c.schdBufFullPolicy > 1) throw std::runtime_error("coc param 'p_schdbuf_full_policy' must be 0 or 1");
    return c;
}

} // namespace memsim
