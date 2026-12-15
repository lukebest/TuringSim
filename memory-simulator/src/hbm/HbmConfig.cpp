#include "memsim/hbm/HbmConfig.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

namespace memsim {

namespace {

const std::set<std::string> kKeys = {
    "hbm_dmc_clk_frequency", "tDFI", "INTLV_LOG_SIZE", "PERFECT_DMC_EN", "ZHUQUE_ENABLE", "ZHUQUE_BA_MODE",
    "TDM_BYP", "TDM_IDLE_TH", "TDM_TH", "TDM_IDEL2BUSY_CH1_TH", "TDM_IDEL2BUSY_CH2_TH", "TDM_IDEL2BUSY_CH3_TH",
    "DDR_TYPE", "DMC_RATE", "NUM_CHANS", "TIMEOUT_PRI_RD", "TIMEOUT_PRI_WR", "JEDEC_DATA_BUS_BITS",
    "DMC_DATA_BUS_BITS", "WCK2DFI_RATIO", "BL", "RL", "WL", "tCMD_PHY", "tDAT_PHY", "write_ack_latency_ns",
    "tRCD", "tRPpb", "tCCD_S", "tCCD_L", "tFAW", "tRAS",
    "tRRD_S", "tRRD_L", "tWR", "tRTP", "tWTR_S", "tWTR_L", "tRTW", "AREF_EN", "PBR_EN", "tREFI", "tRFC", "tRFCpb",
    "row_bytes", "banks_per_bg", "rd_queue_depth", "wr_queue_depth", "wr_drain_high", "wr_drain_low",
    "axi_bytes_per_cycle", "ctrl_latency", "deintlv_ways", "close_page_ap",
};

// Logging / QoS knobs: accepted, not used.
const std::set<std::string> kInformational = {
    "SYSTEM_CONFIG", "STATE_LOG", "STATE_TIME", "PRINT_BW", "PRINT_BW_WIN", "NUM_PFQS",
    "DRAM_VENDOR", "EXEC_NUMBER", "PRIORITY_PASS_ENABLE", "QOS_POLICY",
};

const std::map<std::string, std::string> kNotModelled = {
    {"ECC_MERGE_ENABLE", "inline ECC merge"},
};

std::string unquote(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
    return s;
}

int intOf(const MemParams &p, const std::string &k, int def, int lo) {
    if (!p.has(k)) return def;
    // Array values ([256,...] or 256,512): the first element.
    std::string v = p.str(k, "");
    v.erase(std::remove(v.begin(), v.end(), '['), v.end());
    const std::size_t comma = v.find(',');
    if (comma != std::string::npos) v = v.substr(0, comma);
    double d = 0;
    try {
        std::size_t used = 0;
        d = std::stod(v, &used);
        if (used != v.size() && v.substr(used) != "]") throw std::invalid_argument(v);
    } catch (const std::exception &) {
        throw std::runtime_error("hbm param '" + k + "' is not a number: " + p.str(k, ""));
    }
    if (d < lo || d != std::floor(d))
        throw std::runtime_error("hbm param '" + k + "' must be an integer >= " + std::to_string(lo));
    return static_cast<int>(d);
}

bool powerOfTwo(std::uint64_t v) { return v && (v & (v - 1)) == 0; }

} // namespace

HbmConfig HbmConfig::from(const MemParams &p) {
    for (const auto &kv : p.values()) {
        auto nm = kNotModelled.find(kv.first);
        if (nm != kNotModelled.end()) {
            if (kv.second != "0" && kv.second != "false")
                throw std::runtime_error("hbm param '" + kv.first + "': " + nm->second + " is not modelled (set it to 0)");
            continue;
        }
        if (!kKeys.count(kv.first) && !kInformational.count(kv.first))
            throw std::runtime_error("unknown hbm param '" + kv.first + "'");
    }
    HbmConfig c;
    c.dmcGhz = p.num("hbm_dmc_clk_frequency", c.dmcGhz);
    c.tDfiNs = p.num("tDFI", c.tDfiNs);
    if (!(c.dmcGhz > 0) || !(c.tDfiNs > 0))
        throw std::runtime_error("hbm params 'hbm_dmc_clk_frequency' and 'tDFI' must be positive");
    c.intlvLog = intOf(p, "INTLV_LOG_SIZE", c.intlvLog, 5);
    c.perfectDmc = p.flag("PERFECT_DMC_EN", c.perfectDmc);
    c.zhuque = p.flag("ZHUQUE_ENABLE", c.zhuque);
    c.banks = intOf(p, "ZHUQUE_BA_MODE", c.banks, 1);
    c.tdmBypass = p.flag("TDM_BYP", c.tdmBypass);
    c.tdmIdleTh = intOf(p, "TDM_IDLE_TH", c.tdmIdleTh, 0);
    c.tdmTh = intOf(p, "TDM_TH", c.tdmTh, 0);
    c.tdmSlot[1] = intOf(p, "TDM_IDEL2BUSY_CH1_TH", c.tdmSlot[1], 0);
    c.tdmSlot[2] = intOf(p, "TDM_IDEL2BUSY_CH2_TH", c.tdmSlot[2], 0);
    c.tdmSlot[3] = intOf(p, "TDM_IDEL2BUSY_CH3_TH", c.tdmSlot[3], 0);
    for (int s : c.tdmSlot)
        if (s > c.tdmTh) throw std::runtime_error("hbm param 'TDM_IDEL2BUSY_CH*_TH' must not exceed TDM_TH");
    const std::string type = unquote(p.str("DDR_TYPE", "hbm3"));
    const int rate = intOf(p, "DMC_RATE", 9600, 1);
    // DRAMSim loads HBM/<DDR_TYPE>_<DMC_RATE>M.ini (doc 3.4); support hbm3_9600M and hbm3_12800M.
    if (type != "hbm3" || (rate != 9600 && rate != 12800))
        throw std::runtime_error("hbm params: no timing set " + type + "_" + std::to_string(rate) +
                                 "M (only hbm3_9600M/12800M are modelled)");
    if (intOf(p, "NUM_CHANS", 1, 1) != 1) throw std::runtime_error("hbm param 'NUM_CHANS': one channel per DMC instance");
    c.timeoutRd = intOf(p, "TIMEOUT_PRI_RD", c.timeoutRd, 1);
    c.timeoutWr = intOf(p, "TIMEOUT_PRI_WR", c.timeoutWr, 1);
    c.jedecBits = intOf(p, "JEDEC_DATA_BUS_BITS", c.jedecBits, 8);
    c.dmcBits = intOf(p, "DMC_DATA_BUS_BITS", c.dmcBits, 8);
    c.wck2dfi = intOf(p, "WCK2DFI_RATIO", c.wck2dfi, 1);
    c.bl = intOf(p, "BL", c.bl, 1);
    c.rl = intOf(p, "RL", c.rl, 0);
    c.wl = intOf(p, "WL", c.wl, 0);
    c.tCmdPhy = intOf(p, "tCMD_PHY", c.tCmdPhy, 0);
    c.tDatPhy = intOf(p, "tDAT_PHY", c.tDatPhy, 0);
    c.writeAckLatencyNs = p.num("write_ack_latency_ns", c.writeAckLatencyNs);
    if (c.writeAckLatencyNs < 0)
        throw std::runtime_error("hbm param 'write_ack_latency_ns' must not be negative");
    c.tRCD = intOf(p, "tRCD", c.tRCD, 0);
    c.tRPpb = intOf(p, "tRPpb", c.tRPpb, 0);
    c.tCCD_S = intOf(p, "tCCD_S", c.tCCD_S, 1);
    c.tCCD_L = intOf(p, "tCCD_L", c.tCCD_L, 1);
    c.tFAW = intOf(p, "tFAW", c.tFAW, 0);
    c.tRAS = intOf(p, "tRAS", c.tRAS, 0);
    c.tRRD_S = intOf(p, "tRRD_S", c.tRRD_S, 0);
    c.tRRD_L = intOf(p, "tRRD_L", c.tRRD_L, 0);
    c.tWR = intOf(p, "tWR", c.tWR, 0);
    c.tRTP = intOf(p, "tRTP", c.tRTP, 0);
    c.tWTR_S = intOf(p, "tWTR_S", c.tWTR_S, 0);
    c.tWTR_L = intOf(p, "tWTR_L", c.tWTR_L, 0);
    c.tRTW = intOf(p, "tRTW", c.tRTW, 0);
    c.aref = p.flag("AREF_EN", c.aref);
    c.pbr = p.flag("PBR_EN", c.pbr);
    c.tREFI = intOf(p, "tREFI", c.tREFI, 1);
    c.tRFC = intOf(p, "tRFC", c.tRFC, 0);
    c.tRFCpb = intOf(p, "tRFCpb", c.tRFCpb, 0);
    c.rowBytes = static_cast<std::uint32_t>(intOf(p, "row_bytes", static_cast<int>(c.rowBytes), 1));
    c.banksPerBg = intOf(p, "banks_per_bg", c.banksPerBg, 1);
    c.rdQueue = intOf(p, "rd_queue_depth", c.rdQueue, 1);
    c.wrQueue = intOf(p, "wr_queue_depth", c.wrQueue, 1);
    c.wrDrainHigh = intOf(p, "wr_drain_high", c.wrDrainHigh, 1);
    c.wrDrainLow = intOf(p, "wr_drain_low", c.wrDrainLow, 0);
    c.axiBytes = static_cast<std::uint32_t>(intOf(p, "axi_bytes_per_cycle", static_cast<int>(c.axiBytes), 1));
    c.ctrlLatency = intOf(p, "ctrl_latency", c.ctrlLatency, 0);
    c.deintlvWays = intOf(p, "deintlv_ways", c.deintlvWays, 1);
    c.closePageAp = p.flag("close_page_ap", c.closePageAp);

    // One BL burst of the JEDEC bus is one DFI beat of the DMC bus (tCCD_S=1).
    if (c.jedecBits * c.bl != c.dmcBits)
        throw std::runtime_error("hbm params: JEDEC_DATA_BUS_BITS x BL must equal DMC_DATA_BUS_BITS");
    if (!powerOfTwo(c.burstBytes())) throw std::runtime_error("hbm params: the burst size must be a power of two");
    const std::uint32_t block = 1u << c.intlvLog;
    if (block < c.burstBytes() || !powerOfTwo(c.rowBytes) || c.rowBytes < block)
        throw std::runtime_error("hbm params: need burst <= 2^INTLV_LOG_SIZE <= row_bytes (powers of two)");
    if (c.banks % c.banksPerBg != 0) throw std::runtime_error("hbm param 'banks_per_bg' must divide ZHUQUE_BA_MODE");
    if (c.wrDrainLow >= c.wrDrainHigh || c.wrDrainHigh > c.wrQueue)
        throw std::runtime_error("hbm params: need wr_drain_low < wr_drain_high <= wr_queue_depth");
    if (c.pbr && c.tREFI < c.banks) throw std::runtime_error("hbm param 'tREFI' is shorter than one per-bank round");
    return c;
}

} // namespace memsim
