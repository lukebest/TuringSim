#include "graphs/ring/DieEngine.h"
#include "Utils.h"
#include "graphs/ring/LinkGateway.h"
#include "graphs/ring/MultiRingFabric.h"
#include "graphs/ring/esl_compat/prelude.h"
#include "graphs/ring/esl_compat/ChiModule.h"
#include "graphs/ring/esl/TBridge.h"
#include "graphs/ring/esl/TCrossStation.h"
#include "graphs/ring/esl/TCsHighWay.h"
#include "graphs/ring/esl/TMultiRing.h"
#include "graphs/ring/esl/TNetwork.h"
#include "graphs/ring/esl/TNetworkInterfaceBase.h"
#include "graphs/ring/esl/TReserveState.h"
#include "graphs/ring/esl/TRing.h"
#include "graphs/ring/esl/TSchedulerBridge.h"
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace ring {

using fabric::Channel;

struct DieEngine::EslState {
    double socTime = 0.0;
    chi_interface::TDaw daw;
    chi_interface::TSocCfg socCfg;
    std::unique_ptr<totem_v2_chi_ring::TMultiRing> multiRing;
    std::vector<std::unique_ptr<chi_public_modules::ChiModule>> devModules;
};

namespace {

chi_interface::ENocDeviceType toEslDevType(DeviceKind k) {
    switch (k) {
    case DeviceKind::AIC:   return chi_interface::AIC;
    case DeviceKind::COC:   return chi_interface::COC;
    case DeviceKind::HA:    return chi_interface::HA;
    case DeviceKind::IO3D:  return chi_interface::T_3DIO;
    case DeviceKind::D2D:   return chi_interface::SLLC_D2D;
    case DeviceKind::D2U:   return chi_interface::SLLC_D2U;
    case DeviceKind::STARS: return chi_interface::STARS;
    case DeviceKind::RBRG:  return chi_interface::RBRG;
    default:                return chi_interface::NORMAL;
    }
}

std::string deriveCfgPath(const std::string &manyringOrigin) {
    namespace fs = std::filesystem;
    fs::path p(manyringOrigin);
    fs::path dir = p.parent_path();
    if (dir.filename() == "ring_cfg") dir = dir.parent_path();
    std::string s = dir.string();
    if (!s.empty() && s.back() != '/') s.push_back('/');
    return s;
}

bool isStaticSlotFlit(const totem_v2_chi_ring::NetworkFlit *f) {
    return f != nullptr && !f->valid && (f->is_sta_leaf_tagged || f->changeRingReserved);
}

const fabric::Transaction *extractTxn(const totem_v2_chi_ring::NetworkFlit *f, std::uint64_t &flitId) {
    if (!f) return nullptr;
    const chi_interface::CHIFlitFields *fields = nullptr;
    switch (f->Channel_type) {
    case chi_interface::Req_CHANNEL: fields = f->Reqflit; break;
    case chi_interface::Rsp_CHANNEL: fields = f->Rspflit; break;
    case chi_interface::Snp_CHANNEL: fields = f->Snpflit; break;
    case chi_interface::Dat_CHANNEL: fields = f->Datflit; break;
    default: break;
    }
    if (!fields) return nullptr;
    flitId = fields->moonsim_flit_id;
    return static_cast<const fabric::Transaction *>(fields->moonsim_txn);
}

void onEslFlitIn(void *ctx, uint32_t ringId, const void *flitPtr) {
    auto *de = static_cast<DieEngine *>(ctx);
    fabric::FlitTrace *tr = de->flitTrace();
    if (!tr) return;
    std::uint64_t fid = 0;
    const auto *txn = extractTxn(static_cast<const totem_v2_chi_ring::NetworkFlit *>(flitPtr), fid);
    if (txn) tr->recordRingEvent(de->now(), de->def.id, static_cast<int>(ringId), "flit_in", *txn, fid);
}

void onEslFlitEject(void *ctx, uint32_t ringId, const void *flitPtr) {
    auto *de = static_cast<DieEngine *>(ctx);
    fabric::FlitTrace *tr = de->flitTrace();
    if (!tr) return;
    std::uint64_t fid = 0;
    const auto *txn = extractTxn(static_cast<const totem_v2_chi_ring::NetworkFlit *>(flitPtr), fid);
    if (txn) tr->recordRingEvent(de->now(), de->def.id, static_cast<int>(ringId), "flit_ejt", *txn, fid);
}

void onEslRbrgTransfer(void *ctx, uint32_t srcRing, uint32_t dstRing, uint32_t csId, const void *flitPtr) {
    auto *de = static_cast<DieEngine *>(ctx);
    fabric::FlitTrace *tr = de->flitTrace();
    if (!tr) return;
    std::uint64_t fid = 0;
    const auto *txn = extractTxn(static_cast<const totem_v2_chi_ring::NetworkFlit *>(flitPtr), fid);
    if (!txn) return;
    const fabric::Tick now = de->now();
    tr->recordRingEvent(now, de->def.id, static_cast<int>(srcRing), "rbrg", *txn, fid);
    tr->recordRingEvent(now, de->def.id, static_cast<int>(dstRing), "rbrg_idx", *txn, fid);
    tr->recordExc(now, fabric::exc_dev::RBRG, de->def.id, (srcRing << 8) | (csId & 0xFFu), *txn, 0u);
}

void onEslFlitHop(void *ctx, uint32_t ringId, uint32_t csId, uint32_t dir, const void *flitPtr) {
    auto *de = static_cast<DieEngine *>(ctx);
    fabric::FlitTrace *tr = de->flitTrace();
    if (!tr) return;
    std::uint64_t fid = 0;
    const auto *txn = extractTxn(static_cast<const totem_v2_chi_ring::NetworkFlit *>(flitPtr), fid);
    if (txn) tr->recordHop(de->now(), de->def.id, static_cast<int>(ringId), static_cast<int>(csId),
                           static_cast<int>(dir), *txn, fid);
}

constexpr uint32_t kDevPortRxCap = 8;

void validateMrConstraints(const MultiRing &mr) {
    for (const auto &kv : mr.portConfigs) {
        for (int c = 0; c < fabric::kChannelCount; c++) {
            const PortParams &p = (*kv.second)[static_cast<Channel>(c)];
            if (p.directConnect)
                throw std::runtime_error("directConnect is not supported by this ring engine");
        }
    }
    for (int r = 0; r < mr.ringCnt; r++) {
        for (int c = 0; c < fabric::kChannelCount; c++) {
            const RingParams &rp = mr.rings[r][c];
            for (const DeviceAttach &d : mr.devices) {
                for (const auto &leg : d.legs) {
                    const NiAddr &ad = leg[c];
                    if (ad.ring == r && ad.cs >= 0 && ad.cs < rp.csNum && rp.uturnCs[ad.cs]) {
                        throw std::runtime_error("UturnConnect CS " + std::to_string(ad.cs) + " cannot have an NI");
                    }
                }
            }
            for (const ConnectPointDef &cp : mr.connectPoints) {
                for (const NiAddr &ad : {cp.a, cp.b}) {
                    if (ad.ring == r && ad.cs >= 0 && ad.cs < rp.csNum && rp.uturnCs[ad.cs]) {
                        throw std::runtime_error("UturnConnect CS " + std::to_string(ad.cs) + " cannot have an NI");
                    }
                }
            }
        }
    }
}

} // namespace

DieEngine::DieEngine(MultiRingFabric &fab, const DieDef &d, const Mechanisms &m)
    : fabric(fab), def(d), mr(*d.mr), mech(m), esl_(std::make_unique<EslState>()) {
    validateMrConstraints(mr);

    const MultiDieTopology &topo = fabric.topology();
    int maxDieId = def.id;
    for (const DieDef &td : topo.dies) maxDieId = std::max(maxDieId, td.id);

    auto &daw = esl_->daw;
    daw.m_dieId = static_cast<uint32_t>(def.id);
    daw.m_dieType = def.topDie ? soc_platform::DIE_TYPE::AI_TOP_DIE : soc_platform::DIE_TYPE::AI_BOTTOM_DIE;
    daw.dieTypes.assign(static_cast<std::size_t>(maxDieId + 1), soc_platform::DIE_TYPE::AI_BOTTOM_DIE);
    for (const DieDef &td : topo.dies) {
        daw.dieTypes[static_cast<std::size_t>(td.id)] =
            td.topDie ? soc_platform::DIE_TYPE::AI_TOP_DIE : soc_platform::DIE_TYPE::AI_BOTTOM_DIE;
    }
    uint32_t d2uCount = 0;
    for (const DeviceAttach &devAttach : mr.devices) {
        if (devAttach.deviceKind == DeviceKind::D2U) d2uCount++;
    }
    daw.m_d2uSllcNumPerDie = d2uCount;

    auto &soc = esl_->socCfg;
    soc.m_pSocTime = &esl_->socTime;
    soc.m_nocClkPeriod = 1.0;
    soc.m_nocFrequency = def.nocGHz;
    soc.m_dieId = static_cast<uint32_t>(def.id);
    soc.m_dieType = daw.m_dieType;
    soc.m_pDaw = &daw;
    soc.m_cfgPath = deriveCfgPath(mr.origin);
    soc.m_allowAny2Hop = (mr.twoHopPolicy == TwoHopPolicy::Any);
    soc.m_mechItag = mech.itag;
    soc.m_mechEtag = mech.etag;
    soc.m_mechL1Swap = mech.l1Swap;
    soc.m_mechL2Swap = mech.l2Swap;
    soc.m_mechCbusy = mech.cbusy;
    soc.m_mechLeafTag = mech.leafTag;
    soc.m_mechUturn = mech.uturn;
    soc.m_mechNiFlowCtrl = mech.niFlowCtrl;

    const std::string dieName = "die" + std::to_string(def.id);
    esl_->multiRing = std::make_unique<totem_v2_chi_ring::TMultiRing>(dieName, mr.origin, &soc);
    esl_->multiRing->m_fcMixState = &fab.fcTrafficMix();

    const std::vector<uint32_t> subCntVec = {
        static_cast<uint32_t>(mr.subCnt[0]),
        static_cast<uint32_t>(mr.subCnt[1]),
        static_cast<uint32_t>(mr.subCnt[2]),
        static_cast<uint32_t>(mr.subCnt[3]),
    };

    for (const DeviceAttach &devAttach : mr.devices) {
        fabric::PortInfo info;
        info.id = {def.id, devAttach.portId};
        std::ostringstream nm;
        nm << "die" << def.id << '.' << devAttach.kind << ".0x" << std::hex << devAttach.portId;
        info.name = nm.str();
        info.deviceType = devAttach.kind;
        auto rit = topo.roles.find(devAttach.kind);
        info.role = rit == topo.roles.end() ? fabric::Role::Other : rit->second;
        info.flitBytes = static_cast<std::uint32_t>(def.flitBytes);
        for (int ch = 0; ch < fabric::kChannelCount; ch++) info.subChannels[ch] = mr.subCnt[ch];

        auto b = std::make_unique<Bridge>(*this, devAttach, info);
        auto dp = topo.devicePorts.find(devAttach.kind);
        if (dp != topo.devicePorts.end()) b->setDevicePort(dp->second, def.nocGHz);

        auto devMod = std::make_unique<chi_public_modules::ChiModule>(info.name + "_dev");
        devMod->initial_ports(1, 0, subCntVec);

        const uint32_t eslPortId = soc.catDiePortId(devAttach.portId);
        const bool is1x2 = (devAttach.legs.size() > 1);
        esl_->multiRing->connectDevice(devMod->get_chi_port(0), eslPortId, 1, toEslDevType(devAttach.deviceKind), false);

        totem_v2_chi_ring::TBridge *eslBridge =
            is1x2 ? esl_->multiRing->m_manyBridgeList.back() : esl_->multiRing->m_bridgeList.back();
        eslBridge->updateCredit();

        chi_interface::CHIPort *bridgeChi = eslBridge->get_chi_port(0);
        chi_interface::CHIPort *devChi = devMod->get_chi_port(0);
        for (int ch = 0; ch < fabric::kChannelCount; ch++) {
            const auto eslCh = static_cast<chi_interface::EChannelType>(ch);
            for (int sub = 0; sub < mr.subCnt[ch]; sub++) {
                const uint32_t subU = static_cast<uint32_t>(sub);
                const uint32_t niCrd = eslBridge->m_credits[ch][subU];
                bridgeChi->configure_receive_capacity(eslCh, std::max<uint32_t>(64u, niCrd), subU);
                bridgeChi->init_granted_credits(eslCh, subU, niCrd);
                eslBridge->m_credits_sent[ch][subU] = niCrd;

                devChi->configure_receive_capacity(eslCh, kDevPortRxCap, subU);
                devChi->init_granted_credits(eslCh, subU, kDevPortRxCap);
                eslBridge->m_credits_rcvd[ch][subU] = kDevPortRxCap;
            }
        }

        b->setEslBinding(devChi, eslBridge);
        esl_->devModules.push_back(std::move(devMod));
        bridgeByPort_[devAttach.portId] = b.get();
        bridges_.push_back(std::move(b));
    }
}

DieEngine::~DieEngine() = default;

totem_v2_chi_ring::TMultiRing &DieEngine::eslRing() { return *esl_->multiRing; }
const totem_v2_chi_ring::TMultiRing &DieEngine::eslRing() const { return *esl_->multiRing; }
chi_interface::TSocCfg &DieEngine::eslSocCfg() { return esl_->socCfg; }
const chi_interface::TSocCfg &DieEngine::eslSocCfg() const { return esl_->socCfg; }
chi_interface::TDaw &DieEngine::eslDaw() { return esl_->daw; }

Bridge *DieEngine::bridge(std::uint32_t port) const {
    auto it = bridgeByPort_.find(port);
    return it == bridgeByPort_.end() ? nullptr : it->second;
}

fabric::Tick DieEngine::now() const { return fabric.kernel().now(); }
InFlight &DieEngine::inflight(const fabric::Transaction *t) { return fabric.inflight(t); }
void DieEngine::retire(const fabric::Transaction *t) { fabric.retire(t); }

std::uint32_t DieEngine::localTarget(std::uint32_t srcPort, const fabric::GlobalPortId &dst, int ch, int &rrCounter,
                                     std::uint64_t addr) const {
    if (dst.die == def.id) {
        if (!mr.device(dst.port))
            throw std::runtime_error("die " + std::to_string(def.id) + " has no port " + dst.str());
        return dst.port;
    }
    const int next = fabric.topology().nextHop(def.id, dst.die);
    const auto &gws = fabric.gateways(def.id, next);
    if (gws.empty())
        throw std::runtime_error("die " + std::to_string(def.id) + " has no gateway towards die " + std::to_string(next));
    const Channel c = static_cast<Channel>(ch);
    auto cost = [&](const Bridge *g) {
        const Route &r = mr.route(c, srcPort, g->dev.portId);
        return r.reachable ? static_cast<int>(r.priDist[r.selectId]) : std::numeric_limits<int>::max();
    };
    if (const LinkGateway *io = fabric.ioGateway(dst)) {
        const Bridge *best = nullptr;
        int bestHops = std::numeric_limits<int>::max();
        int bestCost = std::numeric_limits<int>::max();
        for (const Bridge *g : gws) {
            if (&g->gateway()->link() != &io->link()) continue;
            const Route &r = mr.route(c, srcPort, g->dev.portId);
            if (!r.reachable) continue;
            const int hops = static_cast<int>(r.paths[r.selectId].size());
            const int cst = static_cast<int>(r.priDist[r.selectId]);
            if (!best || hops < bestHops || (hops == bestHops && cst < bestCost)) {
                bestHops = hops;
                bestCost = cst;
                best = g;
            }
        }
        if (best) return best->dev.portId;
    }
    auto linkOf = [](const Bridge *g) { return &g->gateway()->link(); };
    std::vector<const fabric::DieLink *> linkOrder;
    for (const Bridge *g : gws)
        if (std::find(linkOrder.begin(), linkOrder.end(), linkOf(g)) == linkOrder.end())
            linkOrder.push_back(linkOf(g));
    const Bridge *best = nullptr;
    int bestCost = std::numeric_limits<int>::max();
    if (def.topDie && addr != 0 && !fabric.ioGateway(dst)) {
        const auto &sel = fabric.topLinkSelect();
        if (sel) {
            int link = -1, member = 0;
            if (sel(def.id, addr, link, member) && link >= 0 && link < static_cast<int>(linkOrder.size())) {
                const fabric::DieLink *l = linkOrder[static_cast<std::size_t>(link)];
                const Bridge *preferred = nullptr;
                const Bridge *nearest = nullptr;
                int nearestCost = std::numeric_limits<int>::max();
                int seen = 0;
                for (const Bridge *g : gws) {
                    if (linkOf(g) != l) continue;
                    const int cst = cost(g);
                    if (cst < nearestCost) {
                        nearestCost = cst;
                        nearest = g;
                    }
                    if (seen == member) preferred = g;
                    seen++;
                }
                if (preferred) {
                    const Route &r = mr.route(c, srcPort, preferred->dev.portId);
                    if (r.reachable) return preferred->dev.portId;
                }
                if (nearest) return nearest->dev.portId;
            }
        }
    }
    const bool isD2dSllc = !def.topDie && !fabric.topology().die(next).topDie;
    if (isD2dSllc) {
        std::vector<const Bridge *> cands;
        if (dst.die == next) {
            const auto &peerGws = fabric.gateways(next, def.id);
            int bestTotalTier = std::numeric_limits<int>::max();
            for (const Bridge *g : gws) {
                const Route &r = mr.route(c, srcPort, g->dev.portId);
                if (!r.reachable) continue;
                const int srcTier = static_cast<int>(r.paths[r.selectId].size()) / 2 - 1;
                const fabric::DieLink *l = linkOf(g);
                int peerTier = std::numeric_limits<int>::max();
                for (const Bridge *pg : peerGws) {
                    if (&pg->gateway()->link() != l) continue;
                    const double pc = pg->costTo(dst, c);
                    if (pc >= 0) peerTier = std::min(peerTier, static_cast<int>(pc / 500.0));
                }
                if (peerTier == std::numeric_limits<int>::max()) continue;
                const int totalTier = srcTier + peerTier;
                if (totalTier < bestTotalTier) {
                    bestTotalTier = totalTier;
                    cands.clear();
                    cands.push_back(g);
                } else if (totalTier == bestTotalTier) {
                    cands.push_back(g);
                }
            }
        }
        if (cands.empty()) {
            int bestHops = std::numeric_limits<int>::max();
            for (const Bridge *g : gws) {
                const Route &r = mr.route(c, srcPort, g->dev.portId);
                if (!r.reachable) continue;
                const int hops = static_cast<int>(r.paths[r.selectId].size());
                if (hops < bestHops) {
                    bestHops = hops;
                    cands.clear();
                    cands.push_back(g);
                } else if (hops == bestHops) {
                    cands.push_back(g);
                }
            }
        }
        if (!cands.empty()) {
            // Weight each distinct V-ring by its live SLLC eject capacity: a PG pair has 1 live
            // SLLC on the PG ring and 2 on its twin -> 1:2 (33.3%/66.7%), a non-PG pair 1:1.
            // Inflating the ratio (e.g. 2:3) makes the single-link PG SLLC saturate first.
            struct RingRep {
                int ring;
                int cst;
                std::uint32_t port;
                const Bridge *br;
                int weight;
                std::vector<const fabric::DieLink *> links;
            };
            auto addLink = [](RingRep &rep, const fabric::DieLink *l) {
                if (!l) return;
                if (std::find(rep.links.begin(), rep.links.end(), l) == rep.links.end()) rep.links.push_back(l);
            };
            std::vector<RingRep> buckets;
            for (const Bridge *g : cands) {
                const int ringId = g->dev.legs.empty() ? -1 : g->dev.legs[0][ch].ring;
                const int cst = cost(g);
                auto it = std::find_if(buckets.begin(), buckets.end(),
                                       [ringId](const RingRep &r) { return r.ring == ringId; });
                if (it == buckets.end()) {
                    buckets.push_back({ringId, cst, g->dev.portId, g, 0, {}});
                    it = std::prev(buckets.end());
                } else if (cst < it->cst || (cst == it->cst && g->dev.portId < it->port)) {
                    it->cst = cst;
                    it->port = g->dev.portId;
                    it->br = g;
                }
                if (!g->xbarGateways().empty()) {
                    for (const LinkGateway *gw : g->xbarGateways()) addLink(*it, &gw->link());
                } else {
                    addLink(*it, linkOf(g));
                }
                it->weight = std::max(1, static_cast<int>(it->links.size()));
            }
            std::sort(buckets.begin(), buckets.end(),
                      [](const RingRep &a, const RingRep &b) { return a.ring < b.ring; });
            int maxW = 1;
            for (const auto &b : buckets) maxW = std::max(maxW, b.weight);
            if (fabric.topology().detour.pgVringBoost && buckets.size() > 1) {
                // Opt-in: blend 1:1 highway capacity with w0:w1 SLLC capacity (2:3 on a PG pair).
                for (auto &b : buckets) b.weight++;
                maxW++;
            }
            std::vector<std::size_t> sched;
            sched.reserve(cands.size() + buckets.size());
            for (int layer = 0; layer < maxW; layer++)
                for (std::size_t i = 0; i < buckets.size(); i++)
                    if (layer < buckets[i].weight) sched.push_back(i);
            const std::size_t slot = static_cast<std::size_t>(rrCounter) % sched.size();
            rrCounter = static_cast<int>((slot + 1) % sched.size());
            const RingRep &chosen = buckets[sched[slot]];
            best = chosen.br;
            bestCost = chosen.cst;
        }
    } else if (fabric.gatewaySelect() == GatewaySelect::Interleave) {
        const std::size_t n = linkOrder.size();
        const std::size_t first = (dst.port + static_cast<std::uint32_t>(dst.die) * 7u) % n;
        if (def.topDie && dst.die == next) {
            const auto &peerGws = fabric.gateways(next, def.id);
            for (std::size_t k = 0; k < n && !best; k++) {
                const fabric::DieLink *l = linkOrder[(first + k) % n];
                bool zeroHop = false;
                for (const Bridge *pg : peerGws) {
                    if (&pg->gateway()->link() != l) continue;
                    const double pc = pg->costTo(dst, c);
                    if (pc >= 0 && pc < 500.0) {
                        zeroHop = true;
                        break;
                    }
                }
                if (!zeroHop) continue;
                for (const Bridge *g : gws) {
                    if (linkOf(g) != l) continue;
                    int cst = cost(g);
                    if (cst < bestCost) {
                        bestCost = cst;
                        best = g;
                    }
                }
                if (bestCost == std::numeric_limits<int>::max()) best = nullptr;
            }
        }
        for (std::size_t k = 0; k < n && !best; k++) {
            const fabric::DieLink *l = linkOrder[(first + k) % n];
            for (const Bridge *g : gws) {
                if (linkOf(g) != l) continue;
                int cst = cost(g);
                if (cst < bestCost) {
                    bestCost = cst;
                    best = g;
                }
            }
            if (bestCost == std::numeric_limits<int>::max()) best = nullptr;
        }
    } else {
        for (const Bridge *g : gws) {
            int cst = cost(g);
            if (cst < bestCost) {
                bestCost = cst;
                best = g;
            }
        }
    }
    if (!best || bestCost == std::numeric_limits<int>::max())
        throw std::runtime_error("die " + std::to_string(def.id) + ": no reachable gateway from port " +
                                 std::to_string(srcPort) + " towards die " + std::to_string(next));
    return best->dev.portId;
}

bool DieEngine::hasPgPartner(std::uint32_t port) const {
    if (pgSllcPorts_.empty() && disabledD2dPorts_.empty()) return false;
    auto git = mr.groupOfPort.find(port);
    if (git == mr.groupOfPort.end()) return false;
    for (std::uint32_t member : mr.groups.at(git->second))
        if (pgSllcPorts_.count(member) || (member != port && disabledD2dPorts_.count(member))) return true;
    return false;
}

bool DieEngine::sameVgroupForDetour(std::uint32_t localD2dPort, const fabric::GlobalPortId &dst,
                                    int nextDie, int ch) const {
    const Bridge *d2dGw = bridge(localD2dPort);
    if (!d2dGw || !d2dGw->gateway()) return true;
    const fabric::DieLink *lnk = &d2dGw->gateway()->link();
    int peerVring = -1;
    for (const Bridge *pg : fabric.gateways(nextDie, def.id)) {
        if (pg->gateway() && &pg->gateway()->link() == lnk && !pg->dev.legs.empty()) {
            peerVring = pg->dev.legs[0][ch].ring;
            break;
        }
    }
    if (peerVring < 12 || peerVring >= 28) return true;
    const bool peerRightHalf = (peerVring >= 20);
    int dstVring = -1;
    if (dst.die == nextDie) {
        if (const DeviceAttach *dstDev = fabric.die(nextDie).mr.device(dst.port))
            if (!dstDev->legs.empty()) dstVring = dstDev->legs[0][ch].ring;
    } else if (const LinkGateway *io = fabric.ioGateway(dst)) {
        for (const Bridge *g : fabric.gateways(nextDie, dst.die)) {
            if (g->gateway() && &g->gateway()->link() == &io->link() && !g->dev.legs.empty()) {
                const int r = g->dev.legs[0][ch].ring;
                if (r >= 12 && r < 28) {
                    dstVring = r;
                    break;
                }
            }
        }
    } else if (fabric.topology().die(dst.die).topDie) {
        // Direct top-die target without COC IO gateway: Group B (4..6, 11..13) sits on
        // the right V-ring half (20..27) and Group A (1..3, 8..10) on the left half (12..19).
        const int pos = dst.die >= 8 ? (dst.die - 8) : (dst.die - 1);
        const bool rightHalf = pos >= 3;
        return rightHalf == peerRightHalf;
    }
    if (dstVring < 12 || dstVring >= 28) return true;
    return (dstVring >= 20) == peerRightHalf;
}

std::uint32_t DieEngine::detourD2dPort(std::uint32_t srcPort, std::uint32_t origD2dPort, int nextDie, int ch) const {
    const DeviceAttach *origDev = mr.device(origD2dPort);
    if (!origDev || origDev->legs.empty()) return origD2dPort;
    const int origRing = origDev->legs[0][ch].ring;
    if (origRing < 12 || origRing >= 28) return origD2dPort;
    const int adjRing = origRing ^ 2;
    const Channel c = static_cast<Channel>(ch);
    const Bridge *best = nullptr;
    std::uint32_t bestPri = std::numeric_limits<std::uint32_t>::max();
    for (const Bridge *g : fabric.gateways(def.id, nextDie)) {
        if (g->dev.deviceKind != DeviceKind::D2D || g->dev.legs.empty()) continue;
        if (g->dev.legs[0][ch].ring != adjRing) continue;
        const Route &r = mr.route(c, srcPort, g->dev.portId);
        if (!r.reachable || r.vringDetourIdx < 0) continue;
        const std::uint32_t pri = r.priDist[static_cast<std::size_t>(r.vringDetourIdx)];
        if (pri < bestPri) {
            bestPri = pri;
            best = g;
        }
    }
    return best ? best->dev.portId : origD2dPort;
}

std::uint32_t DieEngine::detour3dioPort(std::uint32_t srcPort, std::uint32_t orig3dioPort,
                                        const fabric::GlobalPortId &dst, int nextDie, int ch) const {
    const auto &mp = fabric.topology().detour.vringDetour3dioMap;
    auto it = mp.find(orig3dioPort);
    if (it == mp.end()) return orig3dioPort;
    const std::uint32_t cand = it->second;
    const Bridge *candGw = nullptr;
    for (const Bridge *g : fabric.gateways(def.id, nextDie))
        if (g->dev.portId == cand) {
            candGw = g;
            break;
        }
    if (!candGw || !candGw->gateway()) return orig3dioPort;
    const Channel c = static_cast<Channel>(ch);
    const fabric::DieLink *candLink = &candGw->gateway()->link();
    bool peerReaches = false;
    for (const Bridge *pg : fabric.gateways(nextDie, def.id)) {
        if (&pg->gateway()->link() == candLink && pg->costTo(dst, c) >= 0) {
            peerReaches = true;
            break;
        }
    }
    if (!peerReaches) return orig3dioPort;
    const Route &r = mr.route(c, srcPort, cand);
    return (r.reachable && r.vringDetourIdx >= 0) ? cand : orig3dioPort;
}

void DieEngine::setFlitTrace(fabric::FlitTrace *t) {
    flitTrace_ = t;
    if (t) {
        esl_->socCfg.m_traceCtx = this;
        esl_->socCfg.m_onFlitIn = onEslFlitIn;
        esl_->socCfg.m_onFlitEject = onEslFlitEject;
        esl_->socCfg.m_onRbrgTransfer = onEslRbrgTransfer;
        esl_->socCfg.m_onFlitHop = onEslFlitHop;
    } else {
        esl_->socCfg.m_traceCtx = nullptr;
        esl_->socCfg.m_onFlitIn = nullptr;
        esl_->socCfg.m_onFlitEject = nullptr;
        esl_->socCfg.m_onRbrgTransfer = nullptr;
        esl_->socCfg.m_onFlitHop = nullptr;
    }
}

void DieEngine::evaluate(fabric::Cycle cycle) {
    cycles = cycle + 1;
    esl_->socTime = static_cast<double>(cycle + 1);
    for (auto *ring : esl_->multiRing->m_ringList) ring->work();
    for (auto *bridge : esl_->multiRing->m_manyBridgeList) bridge->work();
    for (auto *sb : esl_->multiRing->m_schedulerBridgeList) sb->work();
}

void DieEngine::addXbarGroup(std::vector<Bridge *> bridges, std::vector<LinkGateway *> gateways) {
    if (bridges.empty() || gateways.empty()) return;
    XbarGroup grp;
    grp.bridges = std::move(bridges);
    grp.gateways = std::move(gateways);
    xbarGroups_.push_back(std::move(grp));
}

void DieEngine::forwardXbarGroups() {
    for (XbarGroup &grp : xbarGroups_) {
        const std::size_t nb = grp.bridges.size();
        const std::size_t ng = grp.gateways.size();
        for (int ch = 0; ch < fabric::kChannelCount; ch++) {
            const int subs = mr.subCnt[ch];
            for (int sub = 0; sub < subs; sub++) {
                while (true) {
                    std::size_t bi = nb;
                    const fabric::Transaction *peek = nullptr;
                    const std::size_t bStart = grp.brRr[ch][sub] % nb;
                    for (std::size_t k = 0; k < nb; k++) {
                        const std::size_t cand = (bStart + k) % nb;
                        if (const fabric::Transaction *t = grp.bridges[cand]->peekToLink(ch, sub)) {
                            bi = cand;
                            peek = t;
                            break;
                        }
                    }
                    if (!peek) break;
                    std::size_t gi = ng;
                    const std::size_t gStart = grp.gwRr[ch][sub] % ng;
                    for (std::size_t k = 0; k < ng; k++) {
                        const std::size_t cand = (gStart + k) % ng;
                        if (grp.gateways[cand]->canTake(*peek)) {
                            gi = cand;
                            break;
                        }
                    }
                    if (gi == ng) break;
                    grp.gateways[gi]->take(grp.bridges[bi]->popToLink(ch, sub));
                    grp.brRr[ch][sub] = (bi + 1) % nb;
                    grp.gwRr[ch][sub] = (gi + 1) % ng;
                }
            }
        }
    }
}

void DieEngine::commit(fabric::Cycle cycle) {
    for (auto *ring : esl_->multiRing->m_ringList) ring->xfer();
    for (auto *bridge : esl_->multiRing->m_manyBridgeList) bridge->xfer();
    for (auto *sb : esl_->multiRing->m_schedulerBridgeList) sb->xfer();
    for (auto &b : bridges_) b->commitBridgeOut();
    for (auto &b : bridges_) b->drain(cycle);
    forwardXbarGroups();
    for (LinkGateway *g : gateways_) g->commit(now());
    for (auto &b : bridges_) b->inject(cycle);
    for (auto &b : bridges_) b->commitDevOut();
}

std::int64_t DieEngine::staticSlots() const {
    std::int64_t n = 0;
    for (auto *ring : esl_->multiRing->m_ringList) {
        for (auto &chVec : ring->m_networkList) {
            for (auto *net : chVec) {
                if (net->m_sleeping) continue;
                for (auto *cs : net->m_csList) {
                    auto *hw = cs->m_pCsHighWay;
                    for (auto &q : hw->m_highWayBuf) {
                        for (auto *f : q) {
                            if (isStaticSlotFlit(f)) n++;
                        }
                    }
                    for (auto *f : hw->m_sendFlit) {
                        if (isStaticSlotFlit(f)) n++;
                    }
                }
            }
        }
    }
    return n;
}

std::int64_t DieEngine::liveNonStaticFlits() const {
    std::int64_t n = 0;
    auto countFlit = [&](const totem_v2_chi_ring::NetworkFlit *f) {
        if (f && !isStaticSlotFlit(f)) n++;
    };
    for (auto *ring : esl_->multiRing->m_ringList) {
        for (auto &chVec : ring->m_networkList) {
            for (auto *net : chVec) {
                if (net->m_sleeping) continue;
                for (auto *cs : net->m_csList) {
                    auto *hw = cs->m_pCsHighWay;
                    for (auto &q : hw->m_highWayBuf)
                        for (auto *f : q) countFlit(f);
                    for (auto *f : hw->m_sendFlit) countFlit(f);
                    for (auto *ni : cs->m_niList) {
                        if (!ni) continue;
                        for (auto *f : ni->m_shareBuffer) countFlit(f);
                        for (auto &q : ni->m_splitBuffer)
                            for (auto *f : q) countFlit(f);
                        for (auto &q : ni->m_inputHead)
                            for (auto *f : q) countFlit(f);
                        for (auto *f : ni->m_outputBufList) countFlit(f);
                    }
                }
            }
        }
    }
    auto countBridge = [&](const totem_v2_chi_ring::TBridge *eb) {
        if (!eb) return;
        for (const auto &row : eb->m_flitToCs)
            for (auto *f : row) countFlit(f);
        for (const auto &chVec : eb->m_flitToDevice)
            for (const auto &subVec : chVec)
                for (const auto &q : subVec)
                    for (auto *f : q) countFlit(f);
    };
    for (auto *eb : esl_->multiRing->m_bridgeList) countBridge(eb);
    for (auto *eb : esl_->multiRing->m_manyBridgeList) countBridge(eb);
    for (auto *sb : esl_->multiRing->m_schedulerBridgeList)
        for (auto *eb : sb->m_bridgeList) countBridge(eb);
    for (const auto &b : bridges_) {
        if (b->devPort()) n += static_cast<std::int64_t>(b->devPort()->pending_flit_count());
        if (b->eslBridge()) n += static_cast<std::int64_t>(b->eslBridge()->get_chi_port(0)->pending_flit_count());
    }
    return n;
}

bool DieEngine::idle() const {
    for (auto &b : bridges_)
        if (!b->idle()) return false;
    for (const LinkGateway *g : gateways_)
        if (!g->idle()) return false;
    return liveNonStaticFlits() == 0;
}

void DieEngine::collect(fabric::Stats &s, const std::string &pre) const {
    std::uint64_t inj = 0, ej = 0, ejFail = 0, itagI = 0, itagR = 0, itagC = 0, etagT = 0, etagG = 0, etagH = 0,
                  etagTo = 0, l1E = 0, l1C = 0, l2E = 0, l2C = 0, cb = 0, fcB = 0, leafS = 0, leafC = 0, l2M = 0,
                  uturnS = 0, uturnF = 0;
    std::uint64_t fcBR = 0, fcBW = 0, fcThrR = 0, fcThrW = 0;
    std::uint32_t fcMaxR = 0, fcMaxW = 0;
    std::uint64_t busy = 0, vbusy = 0, slots = 0;
    std::uint64_t ringEjFail = 0, ringL1E = 0, ringL1C = 0, ringInj = 0;

    for (auto *ring : esl_->multiRing->m_ringList) {
        for (auto &chVec : ring->m_networkList) {
            for (auto *net : chVec) {
                for (auto *cs : net->m_csList) {
                    auto *hw = cs->m_pCsHighWay;
                    for (std::uint64_t v : hw->m_niInputCnt) inj += v;
                    for (std::uint64_t v : hw->m_niOutputCnt) ej += v;
                    for (const auto &row : hw->m_outputFailCntList)
                        for (std::uint64_t v : row) ejFail += v;
                    busy += hw->m_highWayBusyList[0] + hw->m_highWayBusyList[1];
                    vbusy += hw->m_highWayVailBusyList[0] + hw->m_highWayVailBusyList[1];
                    slots += 2;
                    itagI += hw->m_itagIssuedCnt;
                    itagR += hw->m_itagReplacedCnt;
                    itagC += hw->m_itagCancelledCnt;
                    leafS += hw->m_leafTagSetCnt;
                    leafC += hw->m_leafTagClearedCnt;
                    l2M += hw->m_l2SwapMarkedCnt;
                    uturnS += hw->m_uturnSwapsCnt;
                    uturnF += hw->m_uturnFlitsCnt;
                    cb += hw->m_cbusyMarksCnt;
                    for (uint64_t v : hw->m_niInputCnt) ringInj += v;
                    for (const auto &row : hw->m_outputFailCntList)
                        for (uint64_t v : row) ringEjFail += v;
                    for (auto *ni : cs->m_niList) {
                        if (!ni) continue;
                        if (ni->m_pOutputReserve) {
                            etagT += ni->m_pOutputReserve->m_etagIssuedCnt;
                            etagG += ni->m_pOutputReserve->m_etagGrantsCnt;
                            etagH += ni->m_pOutputReserve->m_etagHitsCnt;
                            etagTo += ni->m_pOutputReserve->m_etagTimeoutsCnt;
                        }
                        l1E += ni->m_l1SwapEntriesCnt;
                        l1C += ni->m_l1SwapCyclesCnt;
                        l2E += ni->m_l2SwapEntriesCnt;
                        l2C += ni->m_l2SwapCyclesCnt;
                        cb += ni->m_cbusyMarksCnt;
                        fcB += ni->m_fcBlockedCnt;
                        fcBR += ni->m_fcBlockedCntRw[0];
                        fcBW += ni->m_fcBlockedCntRw[1];
                        for (uint32_t d = 0; d < 2; ++d) {
                            fcMaxR = std::max(fcMaxR, ni->m_fcMaxScoreRw[d][0]);
                            fcMaxW = std::max(fcMaxW, ni->m_fcMaxScoreRw[d][1]);
                            fcThrR += ni->m_fcThrottleCyclesRw[d][0];
                            fcThrW += ni->m_fcThrottleCyclesRw[d][1];
                        }
                        ringL1E += ni->m_l1SwapEntriesCnt;
                        ringL1C += ni->m_l1SwapCyclesCnt;
                    }
                }
            }
        }
        // Per-ring attribution: the die totals hide which ring carries the
        // eject failures / L1Swap storm, so the paired-calibration report gets
        // the V-ring instead of a guess. Only non-zero rows are emitted so the
        // report stays small.
        auto setNz = [&s, &pre, ring](const char *what, std::uint64_t v) {
            if (v) s.set(pre + "r" + std::to_string(ring->m_ringId) + what, static_cast<double>(v));
        };
        setNz("EjectFailures", ringEjFail);
        setNz("L1SwapEntries", ringL1E);
        setNz("L1SwapCycles", ringL1C);
        setNz("Injections", ringInj);
        ringEjFail = ringL1E = ringL1C = ringInj = 0;
    }

    s.set(pre + "Cycles", static_cast<double>(cycles));
    s.set(pre + "FlitInjections", static_cast<double>(inj));
    s.set(pre + "FlitEjections", static_cast<double>(ej));
    s.set(pre + "EjectFailures", static_cast<double>(ejFail));
    s.set(pre + "HighwayUtilization", cycles && slots ? static_cast<double>(busy) / (slots * cycles) : 0.0);
    s.set(pre + "HighwayValidUtilization", cycles && slots ? static_cast<double>(vbusy) / (slots * cycles) : 0.0);
    s.set(pre + "ItagIssued", static_cast<double>(itagI));
    s.set(pre + "ItagReplaced", static_cast<double>(itagR));
    s.set(pre + "ItagCancelled", static_cast<double>(itagC));
    s.set(pre + "EtagTags", static_cast<double>(etagT));
    s.set(pre + "EtagGrants", static_cast<double>(etagG));
    s.set(pre + "EtagHits", static_cast<double>(etagH));
    s.set(pre + "EtagTimeouts", static_cast<double>(etagTo));
    s.set(pre + "L1SwapEntries", static_cast<double>(l1E));
    s.set(pre + "L1SwapCycles", static_cast<double>(l1C));
    s.set(pre + "L2SwapEntries", static_cast<double>(l2E));
    s.set(pre + "L2SwapCycles", static_cast<double>(l2C));
    s.set(pre + "L2SwapMarkedFlits", static_cast<double>(l2M));
    s.set(pre + "CbusyMarks", static_cast<double>(cb));
    s.set(pre + "FlowCtrlBlocks", static_cast<double>(fcB));
    s.set(pre + "FlowCtrlBlocksR", static_cast<double>(fcBR));
    s.set(pre + "FlowCtrlBlocksW", static_cast<double>(fcBW));
    s.set(pre + "FlowCtrlMaxScoreR", static_cast<double>(fcMaxR));
    s.set(pre + "FlowCtrlMaxScoreW", static_cast<double>(fcMaxW));
    s.set(pre + "FlowCtrlThrottleCyclesR", static_cast<double>(fcThrR));
    s.set(pre + "FlowCtrlThrottleCyclesW", static_cast<double>(fcThrW));
    std::uint64_t detourF = 0;
    for (const auto &b : bridges_) detourF += b->detourFlits;
    s.set(pre + "LeafTagsSet", static_cast<double>(leafS));
    s.set(pre + "LeafTagsCleared", static_cast<double>(leafC));
    s.set(pre + "UturnSwaps", static_cast<double>(uturnS));
    s.set(pre + "UturnFlits", static_cast<double>(uturnF));
    s.set(pre + "DetourFlits", static_cast<double>(detourF));
}

void DieEngine::resetStats() {
    cycles = 0;
    for (auto &b : bridges_) b->detourFlits = 0;
    for (auto *ring : esl_->multiRing->m_ringList) {
        for (auto &chVec : ring->m_networkList) {
            for (auto *net : chVec) {
                for (auto *cs : net->m_csList) {
                    auto *hw = cs->m_pCsHighWay;
                    std::fill(hw->m_niInputCnt.begin(), hw->m_niInputCnt.end(), 0);
                    std::fill(hw->m_niOutputCnt.begin(), hw->m_niOutputCnt.end(), 0);
                    for (auto &row : hw->m_outputFailCntList) std::fill(row.begin(), row.end(), 0);
                    std::fill(hw->m_highWayBusyList.begin(), hw->m_highWayBusyList.end(), 0);
                    std::fill(hw->m_highWayVailBusyList.begin(), hw->m_highWayVailBusyList.end(), 0);
                    hw->m_itagIssuedCnt = 0;
                    hw->m_itagReplacedCnt = 0;
                    hw->m_itagCancelledCnt = 0;
                    hw->m_leafTagSetCnt = 0;
                    hw->m_leafTagClearedCnt = 0;
                    hw->m_l2SwapMarkedCnt = 0;
                    hw->m_uturnSwapsCnt = 0;
                    hw->m_uturnFlitsCnt = 0;
                    hw->m_cbusyMarksCnt = 0;
                    for (auto *ni : cs->m_niList) {
                        if (!ni) continue;
                        if (ni->m_pOutputReserve) {
                            ni->m_pOutputReserve->m_etagIssuedCnt = 0;
                            ni->m_pOutputReserve->m_etagGrantsCnt = 0;
                            ni->m_pOutputReserve->m_etagHitsCnt = 0;
                            ni->m_pOutputReserve->m_etagTimeoutsCnt = 0;
                        }
                        ni->m_l1SwapEntriesCnt = 0;
                        ni->m_l1SwapCyclesCnt = 0;
                        ni->m_l2SwapEntriesCnt = 0;
                        ni->m_l2SwapCyclesCnt = 0;
                        ni->m_cbusyMarksCnt = 0;
                        ni->m_fcBlockedCnt = 0;
                        ni->m_fcBlockedCntRw[0] = ni->m_fcBlockedCntRw[1] = 0;
                        for (uint32_t d = 0; d < 2; ++d) for (uint32_t c = 0; c < 2; ++c) {
                            ni->m_fcMaxScoreRw[d][c] = 0;
                            ni->m_fcThrottleCyclesRw[d][c] = 0;
                        }
                    }
                }
            }
        }
    }
}

void DieEngine::writeLinkLoad(std::ostream &out, std::int64_t cyc) const {
    for (int r = 0; r < static_cast<int>(esl_->multiRing->m_ringList.size()); r++) {
        auto *ring = esl_->multiRing->m_ringList[r];
        for (int ch = 0; ch < fabric::kChannelCount; ch++) {
            for (auto *net : ring->m_networkList[ch]) {
                for (int c = 0; c < static_cast<int>(net->m_csList.size()); c++) {
                    const auto *hw = net->m_csList[c]->m_pCsHighWay;
                    for (int d = 0; d < kDirs; d++) {
                        const uint64_t b = hw->m_highWayBusyList[d];
                        const uint64_t vb = hw->m_highWayVailBusyList[d];
                        out << def.id << ',' << r << ',' << fabric::channelName(static_cast<Channel>(ch)) << ','
                            << net->m_subChannel << ',' << c << ',' << dirName(d) << ',' << b << ',' << vb << ','
                            << (cyc ? static_cast<double>(vb) / cyc : 0.0) << '\n';
                    }
                }
            }
        }
    }
}

} // namespace ring
