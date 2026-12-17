#pragma once
// Compatibility CHI transport types and router structs for ported bufferless-ring-noc.
#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace totem_v2_chi_ring {
struct TRouterNode {
    uint32_t m_ringId = UINT32_MAX;
    uint32_t m_csId = UINT32_MAX;
    uint32_t m_port = UINT32_MAX;
    uint32_t m_direction = UINT32_MAX;
    bool operator<(const TRouterNode& o) const {
        return std::tie(m_ringId, m_csId, m_port) < std::tie(o.m_ringId, o.m_csId, o.m_port);
    }
    bool operator==(const TRouterNode& o) const {
        return std::tie(m_ringId, m_csId, m_port) == std::tie(o.m_ringId, o.m_csId, o.m_port);
    }
};
inline std::ostream& operator<<(std::ostream& o, const TRouterNode& n) {
    return o << "<ring=" << n.m_ringId << ",cs=" << n.m_csId
             << ",port=" << n.m_port << ",dir=" << n.m_direction << ">";
}
struct TRouter {
    bool m_isCanArrived = false;
    uint32_t m_selectId = 0;
    uint32_t m_vringDetourIdx = UINT32_MAX;
    std::vector<std::vector<TRouterNode>> m_routerPath;
    std::vector<uint32_t> m_priDist, m_secDist;
};
inline std::ostream& operator<<(std::ostream& o, const TRouter& r) {
    o << "<reachable=" << r.m_isCanArrived << ",select=" << r.m_selectId;
    for (const auto& path : r.m_routerPath) {
        o << ",path=[";
        for (const auto& node : path) o << node;
        o << "]";
    }
    return o << ">";
}
struct TNoCRouterInf {
    const TRouter* m_pRoute = nullptr;
    uint32_t m_localDiePortId = UINT32_MAX;
    uint32_t m_tgtPortId = UINT32_MAX;
    uint32_t m_routerLevel = 0;
    uint32_t m_routeSelect = 0;
    bool m_secSwapFlag = false;
    bool m_onceSecSwapFlag = false;
    bool m_isGroupTgt = false;
    uint32_t m_groupId = UINT32_MAX;
    void reset() { *this = TNoCRouterInf{}; }
};
inline std::ostream& operator<<(std::ostream& o, const TNoCRouterInf& r) {
    return o << "<local=" << r.m_localDiePortId << ",tgt=" << r.m_tgtPortId
             << ",level=" << r.m_routerLevel << ",select=" << r.m_routeSelect << ">";
}
} // namespace totem_v2_chi_ring

namespace soc_platform {
enum class DIE_TYPE { AI_TOP_DIE, AI_BOTTOM_DIE, IO_DIE, UT_DIE };
}

namespace chi_interface {
enum EChannelType { Req_CHANNEL = 0, Rsp_CHANNEL, Snp_CHANNEL, Dat_CHANNEL, CHANNEL_NUM };
enum ENocDeviceType {
    NORMAL = 0, PA, SLLC_D2D, SLLC_D2U, RBRG, CPU,
    L3T, T_3DIO, AIC, COC, HA, STARS, SDMAM, UB, TATP, CCU, PCIE, DEVICE_TYPE_NUM
};
enum EZoneInfo { ThisDie = 0, OtherDie, OtherChip, OtherChipByPa, InfoNum };
enum ECbusySource { CBUSY_SRC_NONE = 0, CBUSY_SRC_NOC_RB = 1, CBUSY_SRC_DIO = 2 };

struct TSmmuTimeStamp {};
struct CHIControl {
    bool m_isDmtBroadcast = false;
    bool m_isCoalesceSucc = false;
    uint32_t m_otherTgtId = UINT32_MAX;
    uint32_t m_otherTxnId = UINT32_MAX;
    uint32_t m_broadcastGrpNum = 0;
    std::vector<std::vector<uint32_t>> m_broadcastTgtList;
    std::vector<std::vector<uint32_t>> m_broadcastTxnList;
    std::vector<std::vector<TSmmuTimeStamp*>> m_broadcastTimestampList;
};

struct CHIFlitFields {
    uint32_t flit_srcid = UINT32_MAX;
    uint32_t flit_tgtid = UINT32_MAX;
    uint32_t flit_txnid = UINT32_MAX;
    uint32_t flit_paid = 0;
    uint64_t flit_addr = 0;
    uint32_t flit_opcode = 0;
    uint32_t flit_cbusy = 0;
    uint32_t flit_cbusy_src = CBUSY_SRC_NONE;
    uint32_t flit_dirFromRing = UINT32_MAX;
    bool m_isVringDetour = false;
    totem_v2_chi_ring::TNoCRouterInf flit_router;
    CHIControl ctrl;

    // MoonSim fabric transaction & flit metadata carried transparently through ESL transport.
    void* moonsim_txn = nullptr;
    uint32_t moonsim_seq = 0;
    uint32_t moonsim_total = 1;
    uint64_t moonsim_flit_id = 0;
    uint8_t moonsim_dfw_level = 0;
    uint8_t moonsim_dfw_src = 0;
    uint8_t moonsim_lock_level = 0;

    void validate_unicast() const {
        if (ctrl.m_isDmtBroadcast || ctrl.m_isCoalesceSucc || ctrl.m_broadcastGrpNum != 0 ||
            !ctrl.m_broadcastTgtList.empty() || !ctrl.m_broadcastTxnList.empty() ||
            !ctrl.m_broadcastTimestampList.empty()) {
            throw std::runtime_error("CHIPort supports unicast only: multicast/DMT traffic rejected");
        }
        if (flit_srcid == UINT32_MAX || flit_tgtid == UINT32_MAX || flit_txnid == UINT32_MAX)
            throw std::runtime_error("CHIPort requires explicit source, target and transaction ID");
    }
};
struct CHIReqInfo : CHIFlitFields {};
struct CHIRspInfo : CHIFlitFields {};
struct CHISnpInfo : CHIFlitFields {};
struct CHIDatInfo : CHIFlitFields {};

inline std::ostream& operator<<(std::ostream& o, const CHIFlitFields& f) {
    return o << "<src=" << f.flit_srcid << ",tgt=" << f.flit_tgtid
             << ",txn=" << f.flit_txnid << ",addr=" << f.flit_addr << ">";
}
class TSocCfg;
} // namespace chi_interface
