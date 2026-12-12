#pragma once
#include "chi_common.h"
#include "TWrrArbitor.h++"
#include <array>
#include <functional>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace chi_interface {

struct TMultiPathWrrCounter {
    uint32_t m_d2dSllcCnt = 0;
    uint32_t m_3dioCnt = 0;
    TWrrArbitor m_d2uArbitor;
};

class TDaw {
    [[noreturn]] static void unsupported(const char* operation) {
        throw std::runtime_error(std::string("TDaw operation unsupported: ") + operation);
    }

  public:
    static constexpr uint32_t kPortBits = 16;
    uint32_t m_portIdBits = kPortBits;
    uint32_t m_portIdMask = (1u << kPortBits) - 1;
    uint32_t m_dieId = 0;
    uint32_t m_d2uSllcNumPerDie = 0;
    soc_platform::DIE_TYPE m_dieType = soc_platform::DIE_TYPE::UT_DIE;
    std::vector<soc_platform::DIE_TYPE> dieTypes{soc_platform::DIE_TYPE::UT_DIE};
    std::vector<soc_platform::DIE_TYPE>* m_pDieTypeArray = &dieTypes;
    std::vector<uint32_t> m_d2dSllcPgDetourHa2HAPct = std::vector<uint32_t>(CHANNEL_NUM, 0);
    std::vector<uint32_t> m_d2dSllcPgDetour3dioPct = std::vector<uint32_t>(CHANNEL_NUM, 0);
    std::vector<uint32_t> m_d2dSllcPgDetourHa2TopPct = std::vector<uint32_t>(CHANNEL_NUM, 0);
    std::vector<uint32_t> m_coalesceBufPortList;
    std::vector<std::vector<uint32_t>> m_sllcPortList;
    std::unordered_map<uint32_t, uint32_t> m_hhaHomeRemoteMap;

    // Multi-die extensions wired by DieEngine / MultiRingFabric:
    std::array<bool, CHANNEL_NUM> m_channelDetourEn{{false, false, false, false}};
    std::unordered_map<uint32_t, std::unordered_set<uint32_t>> m_3dioPortsByTopDie;
    std::function<uint32_t(uint32_t, uint32_t, uint32_t, uint32_t, bool, TMultiPathWrrCounter&)> m_getPaPortFn;

    TDaw() = default;
    TDaw(const TDaw&) = delete;
    TDaw& operator=(const TDaw&) = delete;

    bool local(uint32_t port) const { return getDieId(port) == m_dieId; }
    uint32_t getDieId(uint32_t port) const { return (port >> m_portIdBits) & 0xffffu; }
    uint32_t getPortId(uint32_t port) const { return port & m_portIdMask; }
    uint32_t catChipDiePortId(uint32_t port) const {
        return (m_dieId << m_portIdBits) | (port & m_portIdMask);
    }

    bool isChannelDetourEn(uint32_t channel) const {
        if (channel >= CHANNEL_NUM) throw std::out_of_range("invalid CHI channel");
        return m_channelDetourEn[channel];
    }

    bool isSllcPort(uint32_t port) const {
        uint32_t d = getDieId(port);
        if (d >= m_pDieTypeArray->size()) return false;
        if (m_pDieTypeArray->at(d) != soc_platform::DIE_TYPE::AI_BOTTOM_DIE &&
            m_pDieTypeArray->at(d) != soc_platform::DIE_TYPE::IO_DIE)
            return false;
        return getPortId(port) < 0x40;
    }

    bool isHaPort(uint32_t port) const {
        uint32_t d = getDieId(port);
        if (d >= m_pDieTypeArray->size()) return false;
        if (m_pDieTypeArray->at(d) != soc_platform::DIE_TYPE::AI_BOTTOM_DIE) return false;
        uint32_t raw = getPortId(port);
        return raw >= 0x200 && raw < 0x280;
    }

    bool isTopDiePort(uint32_t port) const {
        uint32_t d = getDieId(port);
        return d < m_pDieTypeArray->size() &&
               m_pDieTypeArray->at(d) == soc_platform::DIE_TYPE::AI_TOP_DIE;
    }

    uint32_t getPaPort(uint32_t srcPort, uint32_t tgtPort, uint32_t paId, uint32_t origSrc, bool isDmt,
                       TMultiPathWrrCounter& wrr) const {
        if (m_getPaPortFn) return m_getPaPortFn(srcPort, tgtPort, paId, origSrc, isDmt, wrr);
        unsupported("getPaPort");
    }
    uint32_t getSllcPortIdx(uint32_t) const { unsupported("getSllcPortIdx"); }
    uint32_t getPartitionIdFromPortId(uint32_t, bool) const { unsupported("getPartitionIdFromPortId"); }
    bool isD2DSllcNeedDetour(uint32_t, bool) const { unsupported("isD2DSllcNeedDetour"); }
    bool isPartitionNeedDetour(uint32_t, uint32_t) const { unsupported("isPartitionNeedDetour"); }
    bool isSameVgroup(uint32_t, uint32_t) const { unsupported("isSameVgroup"); }
    uint32_t getD2DSllcDetourIdx(uint32_t) const { unsupported("getD2DSllcDetourIdx"); }
    uint32_t getVringDetour3DioPortId(uint32_t) const { unsupported("getVringDetour3DioPortId"); }
    std::unordered_set<uint32_t> get3DioPortIdsByTopDie(uint32_t tgtTopDieId) const {
        auto it = m_3dioPortsByTopDie.find(tgtTopDieId);
        return it == m_3dioPortsByTopDie.end() ? std::unordered_set<uint32_t>{} : it->second;
    }
};

class TSocCfg {
    double initialTime_ = 0;
    TDaw daw_;

  public:
    double* m_pSocTime = &initialTime_;
    double m_nocClkPeriod = 1.0;
    double m_nocFrequency = 1.0;
    std::string m_cfgPath;
    uint32_t m_chipId = 0;
    uint32_t m_dieId = 0;
    uint32_t m_portIdBits = TDaw::kPortBits;
    soc_platform::DIE_TYPE m_dieType = soc_platform::DIE_TYPE::UT_DIE;
    TDaw* m_pDaw = &daw_;
    bool m_globalFlowCtlRingEnable = false;
    void* m_flowCtlUnit = nullptr;

    // MoonSim adapter controls & trace callbacks (default = standard ESL behavior):
    bool m_allowAny2Hop = false;
    bool m_mechItag = true;
    bool m_mechEtag = true;
    bool m_mechL1Swap = true;
    bool m_mechL2Swap = true;
    bool m_mechCbusy = true;
    bool m_mechLeafTag = true;
    bool m_mechUturn = true;
    bool m_mechNiFlowCtrl = true;

    std::vector<uint64_t> m_disabledD2dMask;
    bool isDisabledD2d(uint32_t ring, uint32_t cs) const {
        return ring < m_disabledD2dMask.size() && cs < 64 && ((m_disabledD2dMask[ring] >> cs) & 1ull) != 0;
    }

    void* m_traceCtx = nullptr;
    void (*m_onFlitIn)(void* ctx, uint32_t ring, const void* flit) = nullptr;
    void (*m_onFlitEject)(void* ctx, uint32_t ring, const void* flit) = nullptr;
    void (*m_onRbrgTransfer)(void* ctx, uint32_t srcRing, uint32_t dstRing, uint32_t csId, const void* flit) = nullptr;
    void (*m_onFlitHop)(void* ctx, uint32_t ring, uint32_t csId, uint32_t dir, const void* flit) = nullptr;

    TSocCfg() = default;
    TSocCfg(const TSocCfg&) = delete;
    TSocCfg& operator=(const TSocCfg&) = delete;

    bool isLocalDie(uint32_t port) const { return m_pDaw->getDieId(port) == m_dieId; }
    uint32_t catDiePortId(uint32_t port) const {
        return (m_dieId << m_portIdBits) | (port & m_pDaw->m_portIdMask);
    }
    uint32_t getZoneInfo(uint32_t port) const { return isLocalDie(port) ? ThisDie : OtherDie; }
};

} // namespace chi_interface
