#include "memsim/homeagent/HaConfig.h"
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
    "hha_frequency",
    "dmc_frequency",
    "p_hha_data_delay",
    "p_sub_port_cnt_list",
    "p_ingress_queue_num",
    "p_req_mem_size",
    "p_rx_req_buffer_depth",
    "p_tx_req_buffer_depth",
    "p_tx_dat_buffer_depth",
    "p_l2_cnt_per_hha",
    "p_pipelineCnt",
    "p_hardenCnt",
    "p_dmcDatBusWidthInBit",
    "p_dmcBusrtSizeInByte",
    "p_sectorNumPerCacheLine",
    "p_dirSetCntPerL2",
    "p_l2CacheDirWayCnt",
    "p_l2CacheTagWayCnt",
    "p_protocol_que_depth",
    "p_lock_table_capacity",
    "p_ha_lock_capacity",
    "p_lock_table_per_pipe",
    "p_merge_buffer_capacity",
    "p_ha_shared_pools",
    "p_dmc_cnt_per_pipe",
    "p_txdat_limit_en",
    "p_txdat_limit_byte_per_cycle",
    "p_txdat_limit_threshold",
    "p_retry_many_cnt_threshold",
    "p_retry_many_timeout_cycle_threshold",
    "cacheline_size",
    "tag_latency",
    "l2_latency",
    "l2_bus_bytes",
    "dmc_latency_ns",
    "l2_alloc_on_read_miss",
    "l2_model",
    "dmc_model",
    "p_strict_order_en",
    "p_d2d_use_snp_channel",
    "p_proxy_l2_cache_en",
    "p_dir_global_set_en",
    "p_dir_set_mode",
    "p_dir_set_msb_bit",
    "p_d2d_resp_comp_ack",
    "p_req_lat_ring_to_rxReqBuf",
    "p_dat_lat_ring_to_rxDatBuf",
    "p_pipelineDepth",
    "p_pipeline2_delay",
    "p_tx_lat_direct_l2",
    "p_ingress_buf_depth",
    "p_miss_buf_capacity",
    "p_miss_buf_per_pipe",
    "p_datbuf_size",
    "p_tx_dat_dispatch_gate",
};

const std::string kL2bPrefix = "l2b.";
const std::string kHbmPrefix = "hbm.";

// Features the model does not implement: accepted only with the value that
// switches them off.
const std::map<std::string, std::string> kNotModelled = {
    {"compression_en", "compression / TMetaMem"},
    {"pv_enable", "PV / TLM side band"},
    {"sdma_enable", "SDMA"},
    {"didt_enable", "DIDT"},
    {"multi_die_split", "multi-die HHA split"},
};

int positiveInt(const MemParams &p, const std::string &k, int def) {
    double v = p.num(k, def);
    if (v < 1 || v != std::floor(v)) throw std::runtime_error("ha param '" + k + "' must be a positive integer");
    return static_cast<int>(v);
}

int nonNegativeInt(const MemParams &p, const std::string &k, int def) {
    double v = p.num(k, def);
    if (v < 0 || v != std::floor(v)) throw std::runtime_error("ha param '" + k + "' must be a non-negative integer");
    return static_cast<int>(v);
}

double positive(const MemParams &p, const std::string &k, double def) {
    double v = p.num(k, def);
    if (!(v > 0)) throw std::runtime_error("ha param '" + k + "' must be positive");
    return v;
}

bool powerOfTwo(std::uint64_t v) { return v && (v & (v - 1)) == 0; }

std::array<int, 4> subPortList(const std::string &text) {
    std::array<int, 4> out{};
    std::istringstream in(text);
    std::string tok;
    int n = 0;
    while (std::getline(in, tok, ',')) {
        if (n >= 4) break;
        try {
            std::size_t used = 0;
            const int v = std::stoi(tok, &used);
            if (used != tok.size() || v < 1) throw std::invalid_argument(tok);
            out[n++] = v;
        } catch (const std::exception &) {
            n = 5;
            break;
        }
    }
    if (n != 4) throw std::runtime_error("ha param 'p_sub_port_cnt_list' must be 4 positive integers (REQ,RSP,SNP,DAT)");
    return out;
}

} // namespace

int HaConfig::dmcCount() const {
    return std::max(1, static_cast<int>(std::lround(pipelines * dmcPerPipe)));
}

HaConfig HaConfig::from(const MemParams &p) {
    MemParams l2p, hbmp;
    for (const auto &kv : p.values()) {
        if (kv.first.compare(0, kHbmPrefix.size(), kHbmPrefix) == 0) {
            hbmp.set(kv.first.substr(kHbmPrefix.size()), kv.second);
            continue;
        }
        if (kv.first.compare(0, kL2bPrefix.size(), kL2bPrefix) == 0) {
            l2p.set(kv.first.substr(kL2bPrefix.size()), kv.second);
            continue;
        }
        auto nm = kNotModelled.find(kv.first);
        if (nm != kNotModelled.end()) {
            if (kv.second != "0" && kv.second != "false")
                throw std::runtime_error("ha param '" + kv.first + "': " + nm->second + " is not modelled (set it to 0)");
            continue;
        }
        if (!kKeys.count(kv.first)) throw std::runtime_error("unknown ha param '" + kv.first + "'");
    }
    HaConfig c;
    c.ghz = positive(p, "hha_frequency", c.ghz);
    c.dmcGhz = positive(p, "dmc_frequency", c.dmcGhz);
    c.dataDelay = nonNegativeInt(p, "p_hha_data_delay", c.dataDelay);
    if (p.has("p_sub_port_cnt_list")) c.subPorts = subPortList(p.str("p_sub_port_cnt_list", ""));
    c.ingressQueues = positiveInt(p, "p_ingress_queue_num", c.ingressQueues);
    c.reqMemSize = positiveInt(p, "p_req_mem_size", c.reqMemSize);
    c.rxReqDepth = positiveInt(p, "p_rx_req_buffer_depth", c.rxReqDepth);
    c.txReqDepth = positiveInt(p, "p_tx_req_buffer_depth", c.txReqDepth);
    c.txDatBufDepth = nonNegativeInt(p, "p_tx_dat_buffer_depth", c.txDatBufDepth);
    c.l2Count = positiveInt(p, "p_l2_cnt_per_hha", c.l2Count);
    c.pipelines = positiveInt(p, "p_pipelineCnt", c.pipelines);
    c.hardens = positiveInt(p, "p_hardenCnt", c.hardens);
    c.dmcBusBits = static_cast<std::uint32_t>(positiveInt(p, "p_dmcDatBusWidthInBit", static_cast<int>(c.dmcBusBits)));
    c.dmcBurstBytes = static_cast<std::uint32_t>(positiveInt(p, "p_dmcBusrtSizeInByte", static_cast<int>(c.dmcBurstBytes)));
    c.sectors = positiveInt(p, "p_sectorNumPerCacheLine", c.sectors);
    c.dirSets = positiveInt(p, "p_dirSetCntPerL2", c.dirSets);
    c.dirWays = positiveInt(p, "p_l2CacheDirWayCnt", c.dirWays);
    c.tagWays = positiveInt(p, "p_l2CacheTagWayCnt", c.tagWays);
    c.protocolQueue = positiveInt(p, "p_protocol_que_depth", c.protocolQueue);
    c.lockTable = positiveInt(p, "p_lock_table_capacity", c.lockTable);
    c.lockCapacity = nonNegativeInt(p, "p_ha_lock_capacity", c.lockCapacity);
    c.lockTablePerPipe = nonNegativeInt(p, "p_lock_table_per_pipe", c.lockTablePerPipe);
    c.mergeBuffer = positiveInt(p, "p_merge_buffer_capacity", c.mergeBuffer);
    c.sharedPools = p.flag("p_ha_shared_pools", c.sharedPools);
    c.dmcPerPipe = positive(p, "p_dmc_cnt_per_pipe", c.dmcPerPipe);
    c.txDatLimit = p.flag("p_txdat_limit_en", c.txDatLimit);
    c.txDatLimitBytesPerCycle = positive(p, "p_txdat_limit_byte_per_cycle", c.txDatLimitBytesPerCycle);
    c.txDatLimitThreshold = positive(p, "p_txdat_limit_threshold", c.txDatLimitThreshold);
    c.retryManyCnt = positiveInt(p, "p_retry_many_cnt_threshold", c.retryManyCnt);
    c.retryManyTimeoutCycles = positiveInt(p, "p_retry_many_timeout_cycle_threshold", c.retryManyTimeoutCycles);
    c.cachelineBytes = static_cast<std::uint32_t>(positiveInt(p, "cacheline_size", static_cast<int>(c.cachelineBytes)));
    c.tagLatency = nonNegativeInt(p, "tag_latency", c.tagLatency);
    c.l2Latency = nonNegativeInt(p, "l2_latency", c.l2Latency);
    c.l2BusBytes = static_cast<std::uint32_t>(positiveInt(p, "l2_bus_bytes", static_cast<int>(c.l2BusBytes)));
    c.dmcLatencyNs = p.num("dmc_latency_ns", c.dmcLatencyNs);
    if (c.dmcLatencyNs < 0) throw std::runtime_error("ha param 'dmc_latency_ns' must not be negative");
    c.l2AllocOnReadMiss = p.flag("l2_alloc_on_read_miss", c.l2AllocOnReadMiss);
    c.strictOrderEn = p.flag("p_strict_order_en", c.strictOrderEn);
    c.d2dUseSnpChannel = p.flag("p_d2d_use_snp_channel", c.d2dUseSnpChannel);
    c.proxyL2Cache = p.flag("p_proxy_l2_cache_en", c.proxyL2Cache);
    c.dirGlobalSets = p.flag("p_dir_global_set_en", c.dirGlobalSets);
    c.dirSetMode = nonNegativeInt(p, "p_dir_set_mode", c.dirSetMode);
    if (c.dirSetMode > 7) throw std::runtime_error("ha param 'p_dir_set_mode' must be in 0..7");
    c.dirSetMsbBit = nonNegativeInt(p, "p_dir_set_msb_bit", c.dirSetMsbBit);
    if (c.dirSetMsbBit > 63) throw std::runtime_error("ha param 'p_dir_set_msb_bit' must be in 0..63");
    c.d2dRespCompAck = p.flag("p_d2d_resp_comp_ack", c.d2dRespCompAck);
    c.reqLatRingToRx = nonNegativeInt(p, "p_req_lat_ring_to_rxReqBuf", c.reqLatRingToRx);
    c.datLatRingToRx = nonNegativeInt(p, "p_dat_lat_ring_to_rxDatBuf", c.datLatRingToRx);
    c.pipelineDepth = nonNegativeInt(p, "p_pipelineDepth", c.pipelineDepth);
    c.pipeline2Delay = nonNegativeInt(p, "p_pipeline2_delay", c.pipeline2Delay);
    c.txLatDirectL2 = nonNegativeInt(p, "p_tx_lat_direct_l2", c.txLatDirectL2);
    c.ingressBufDepth = nonNegativeInt(p, "p_ingress_buf_depth", c.ingressBufDepth);
    c.missBufCapacity = nonNegativeInt(p, "p_miss_buf_capacity", c.missBufCapacity);
    c.missBufPerPipe = nonNegativeInt(p, "p_miss_buf_per_pipe", c.missBufPerPipe);
    c.datBufSize = nonNegativeInt(p, "p_datbuf_size", c.datBufSize);
    c.txDatDispatchGate = p.flag("p_tx_dat_dispatch_gate", c.txDatDispatchGate);    const std::string model = p.str("l2_model", "l2buffer");
    if (model == "l2buffer") c.l2Model = L2Model::L2Buffer;
    else if (model == "stub") c.l2Model = L2Model::Stub;
    else throw std::runtime_error("ha param 'l2_model' must be l2buffer or stub");
    c.l2b = L2BufferConfig::from(l2p);
    const std::string dmc = p.str("dmc_model", "hbm");
    if (dmc == "hbm") c.dmcModel = DmcModel::Hbm;
    else if (dmc == "stub") c.dmcModel = DmcModel::Stub;
    else throw std::runtime_error("ha param 'dmc_model' must be hbm or stub");
    c.hbm = HbmConfig::from(hbmp);

    if (!powerOfTwo(c.cachelineBytes)) throw std::runtime_error("ha param 'cacheline_size' must be a power of two");
    if (c.sectors > 32 || c.cachelineBytes % static_cast<std::uint32_t>(c.sectors) != 0 || !powerOfTwo(c.sectorBytes()))
        throw std::runtime_error("ha param 'p_sectorNumPerCacheLine' must split the cache line into at most 32 "
                                 "power-of-two sectors");
    if (c.dmcBusBits % 8 != 0) throw std::runtime_error("ha param 'p_dmcDatBusWidthInBit' must be a multiple of 8");
    const int dmcs = c.dmcCount();
    if (dmcs % c.pipelines != 0 && c.pipelines % dmcs != 0)
        throw std::runtime_error("ha param 'p_dmc_cnt_per_pipe': pipelines * dmc_cnt_per_pipe must divide or be a "
                                 "multiple of p_pipelineCnt");
    return c;
}

} // namespace memsim
