#include "graphs/ring/MultiRingFabric.h"
#include "Utils.h"
#include "dio3d/Dio3d.h"
#include "graphs/ring/esl_compat/prelude.h"
#include "graphs/ring/esl/TBridge.h"
#include "graphs/ring/esl/TNetworkInterface.h"
#include "sllc/SllcLink.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace ring {

MultiRingFabric::MultiRingFabric(std::shared_ptr<const MultiDieTopology> topo, Mechanisms mech, GatewaySelect gw)
    : topo_(std::move(topo)), mech_(mech), gw_(gw) {
    for (const DieDef &d : topo_->dies) dies_.push_back(std::make_unique<DieEngine>(*this, d, mech_));

    for (const LinkDef &l : topo_->links) buildLink(l);
    // aic3dioAllTgtEn metadata + PG D2D_SLLC stripping for unconnected D2Ds.
    for (auto &de : dies_) {
        de->disabledD2dMask_.assign(de->mr.ringCnt, 0);
        for (auto &kv : gateways_) {
            if (kv.first.first != de->def.id) continue;
            for (Bridge *b : kv.second) {
                if (b->dev.deviceKind == DeviceKind::IO3D) {
                    de->eslDaw().m_3dioPortsByTopDie[static_cast<uint32_t>(kv.first.second)].insert(b->dev.portId);
                }
            }
        }
        // D2D 2x2 NIXbar wiring per portIdGroup: connect all ring NIs in the group
        // (including PG-partner ring NIs, left_port_en=[true, true]) to all live
        // SLLC LinkGateways in the same group.
        for (auto &b : de->bridges()) {
            if (b->dev.deviceKind == DeviceKind::D2D && !b->gateway()) de->pgSllcPorts_.insert(b->dev.portId);
        }
        for (const auto &kv : de->mr.groups) {
            std::vector<Bridge *> groupBridges;
            std::vector<LinkGateway *> groupGws;
            bool allD2d = !kv.second.empty();
            int peerDie = -1;
            for (std::uint32_t pid : kv.second) {
                Bridge *b = de->bridge(pid);
                if (!b || b->dev.deviceKind != DeviceKind::D2D) {
                    allD2d = false;
                    break;
                }
                groupBridges.push_back(b);
                if (LinkGateway *gw = b->gateway()) {
                    if (std::find(groupGws.begin(), groupGws.end(), gw) == groupGws.end()) groupGws.push_back(gw);
                    if (peerDie < 0) {
                        for (const auto &gkv : gateways_) {
                            if (gkv.first.first == de->def.id &&
                                std::find(gkv.second.begin(), gkv.second.end(), b) != gkv.second.end()) {
                                peerDie = gkv.first.second;
                                break;
                            }
                        }
                    }
                }
            }
            if (!allD2d || groupGws.empty() || peerDie < 0) continue;
            for (Bridge *b : groupBridges) {
                b->setXbarGateways(groupGws);
                if (!b->gateway()) {
                    b->setGateway(groupGws[0]);
                    gateways_[{de->def.id, peerDie}].push_back(b);
                }
                for (LinkGateway *gw : groupGws) gw->addMember(b);
            }
            de->addXbarGroup(groupBridges, groupGws);
        }
        // Fallback: strip any D2D port that still has no SLLC gateway (e.g. an entire
        // V-ring group with zero SLLC links).
        for (auto &b : de->bridges()) {
            if (b->dev.deviceKind != DeviceKind::D2D || b->gateway()) continue;
            de->disabledD2dPorts_.insert(b->dev.portId);
            for (auto &leg : b->dev.legs) {
                const NiAddr &a = leg[fabric::idx(fabric::Channel::REQ)];
                de->disabledD2dMask_[a.ring] |= 1ull << a.cs;
            }
            if (auto *eb = b->eslBridge()) {
                for (auto &legNis : eb->NIs)
                    for (auto &chNis : legNis)
                        for (auto *ni : chNis)
                            if (ni) ni->m_isGroupPort = false;
            }
        }
        de->eslSocCfg().m_disabledD2dMask = de->disabledD2dMask_;
    }
    for (auto &de : dies_)
        for (auto &b : de->bridges()) ports_.push_back(b.get());
    for (auto &g : linkGateways_)
        if (g->ioPort()) ports_.push_back(g->ioPort());

    double minGHz = 1e9;
    for (const DieDef &d : topo_->dies) minGHz = std::min(minGHz, d.nocGHz);
    for (const auto &l : links_) {
        int transit = 0;
        for (int ch = 0; ch < fabric::kChannelCount; ch++)
            transit = std::max(transit, l->transitCycles(static_cast<fabric::Channel>(ch)));
        linkCostHint_ = std::max(linkCostHint_, (transit + 2) * minGHz / l->ghz());
    }
}

void MultiRingFabric::buildLink(const LinkDef &l) {
    if (l.kind == LinkKind::Sllc) buildSllcLink(l);
    else buildDio3dLink(l);
}

void MultiRingFabric::buildDio3dLink(const LinkDef &l) {
    const int ts = l.topSide, bs = ts ^ 1;
    const auto flitBytes = static_cast<std::uint32_t>(topo_->die(l.die[bs]).flitBytes);
    dio3d::Dio3dConfig cfg = topo_->dio3d;
    cfg.cbusyEn = cfg.cbusyEn && mech_.cbusy;
    auto link = std::make_unique<dio3d::Dio3d>(l.name, cfg, 1, static_cast<int>(l.ports[bs].size()));
    auto addGateway = [&](int side, int linkPort, const std::vector<std::uint32_t> &ports) {
        auto g = std::make_unique<LinkGateway>(*link, link->port(linkPort), flitBytes);
        DieEngine &de = die(l.die[side]);
        for (std::uint32_t p : ports) {
            Bridge *b = de.bridge(p);
            ASSERT(b, "gateway port missing");
            ASSERT(!b->gateway(), "port " << b->info().name << " is a gateway of two links");
            b->setGateway(g.get());
            g->addMember(b);
            gateways_[{l.die[side], l.die[side ^ 1]}].push_back(b);
        }
        de.addGateway(g.get());
        linkGateways_.push_back(std::move(g));
    };
    addGateway(ts, 0, l.ports[ts]);
    if (l.ioPort) {
        LinkGateway &g = *linkGateways_.back();
        DieEngine &de = die(l.die[ts]);
        fabric::PortInfo info;
        info.id = {l.die[ts], *l.ioPort};
        std::ostringstream nm;
        nm << "die" << info.id.die << ".COC_IO.0x" << std::hex << info.id.port;
        info.name = nm.str();
        info.deviceType = "COC_IO";
        info.role = fabric::Role::Forwarder;
        info.flitBytes = g.flitBytes();
        for (int ch = 0; ch < fabric::kChannelCount; ch++) info.subChannels[ch] = de.mr.subCnt[ch];
        g.setIoPort(std::make_unique<GatewayIoPort>(de, info, l.die[bs]));
        ioGateways_[info.id] = &g;
    }
    for (std::size_t j = 0; j < l.ports[bs].size(); j++) addGateway(bs, 1 + static_cast<int>(j), {l.ports[bs][j]});
    links_.push_back(std::move(link));
}

void MultiRingFabric::buildSllcLink(const LinkDef &l) {
    const auto flitBytes = static_cast<std::uint32_t>(topo_->sllc.datFlitBytes);
    auto link = std::make_unique<sllc::SllcLink>(l.name, topo_->sllc);
    auto addGateway = [&](int side, int linkPort, std::uint32_t port) {
        auto g = std::make_unique<LinkGateway>(*link, link->port(linkPort), flitBytes);
        DieEngine &de = die(l.die[side]);
        Bridge *b = de.bridge(port);
        ASSERT(b, "SLLC gateway port missing");
        ASSERT(!b->gateway(), "port " << b->info().name << " is a gateway of two links");
        b->setGateway(g.get());
        g->addMember(b);
        gateways_[{l.die[side], l.die[side ^ 1]}].push_back(b);
        de.addGateway(g.get());
        linkGateways_.push_back(std::move(g));
    };
    addGateway(0, 0, l.ports[0][0]);
    addGateway(1, 1, l.ports[1][0]);
    links_.push_back(std::move(link));
}

MultiRingFabric::~MultiRingFabric() = default;

void MultiRingFabric::elaborate(fabric::SimKernel &k) {
    kernel_ = &k;
    for (auto &de : dies_) {
        de->domain = k.addDomain("noc_die" + std::to_string(de->def.id), de->def.nocGHz);
        k.addClocked(de->domain, de.get());
        for (auto &b : de->bridges()) {
            const_cast<fabric::PortInfo &>(b->info()).nocDomain = de->domain;
        }
    }
    for (auto &kv : ioGateways_) kv.second->ioPort()->info_.nocDomain = die(kv.first.die).domain;
    for (auto &l : links_) l->elaborate(k);
}

DieEngine &MultiRingFabric::die(int id) {
    for (auto &d : dies_)
        if (d->def.id == id) return *d;
    throw std::runtime_error("MultiRingFabric: unknown die " + std::to_string(id));
}

const LinkGateway *MultiRingFabric::ioGateway(const fabric::GlobalPortId &id) const {
    if (ioGateways_.empty()) return nullptr;
    auto it = ioGateways_.find(id);
    return it == ioGateways_.end() ? nullptr : it->second;
}

const std::vector<Bridge *> &MultiRingFabric::gateways(int d, int next) const {
    static const std::vector<Bridge *> none;
    auto it = gateways_.find({d, next});
    return it == gateways_.end() ? none : it->second;
}

std::int64_t MultiRingFabric::liveFlits() const {
    std::int64_t n = 0;
    for (const auto &de : dies_) n += de->staticSlots() + de->liveNonStaticFlits();
    return n;
}

bool MultiRingFabric::quiescent() const {
    if (inFlight_ != 0) return false;
    for (const auto &de : dies_)
        if (!de->idle()) return false;
    for (const auto &l : links_)
        if (!l->idle()) return false;
    for (const auto &g : linkGateways_)
        if (!g->idle()) return false;
    return true;
}

void MultiRingFabric::collectStats(fabric::Stats &s) const {
    s.set("mechanisms", 0);
    s.set("dies", static_cast<double>(dies_.size()));
    s.set("interDieLinks", static_cast<double>(links_.size()));
    for (const auto &de : dies_) de->collect(s, "die" + std::to_string(de->def.id) + "_");
    std::uint64_t crossed3dio = 0, crossedSllc = 0;
    bool hasSllc = false;
    for (const auto &g : linkGateways_) {
        if (dynamic_cast<const sllc::SllcLink *>(&g->link())) {
            crossedSllc += g->txnsSent;
            hasSllc = true;
        } else {
            crossed3dio += g->txnsSent;
        }
    }
    s.set("dio3dTransactions", static_cast<double>(crossed3dio));
    if (hasSllc) s.set("sllcTransactions", static_cast<double>(crossedSllc));
    for (const auto &l : links_) l->collectStats(s);
    std::int64_t slots = 0, leaked = 0;
    for (const auto &de : dies_) {
        slots += de->staticSlots();
        leaked += de->liveNonStaticFlits();
    }
    s.set("staticSlotFlits", static_cast<double>(slots));
    s.set("leakedFlits", static_cast<double>(leaked));
    if (fcTrafficMix_.readTimeSet) s.set("fcFirstReadCycle", static_cast<double>(fcTrafficMix_.firstReadCycle));
    if (fcTrafficMix_.writeTimeSet) s.set("fcFirstWriteCycle", static_cast<double>(fcTrafficMix_.firstWriteCycle));
}

void MultiRingFabric::setFlitTrace(fabric::FlitTrace *t) {
    flitTrace_ = t;
    for (auto &de : dies_) de->setFlitTrace(t);
}


void MultiRingFabric::resetStats() {
    for (auto &de : dies_) de->resetStats();
    for (auto &g : linkGateways_) {
        g->txnsSent = 0;
        g->txnsReceived = 0;
        if (g->ioPort()) {
            g->ioPort()->txnsSent = 0;
            g->ioPort()->txnsDelivered = 0;
        }
    }
    for (auto &l : links_) l->resetStats();
}

void MultiRingFabric::writeDetail(const std::string &dir, const std::string &tag) const {
    std::ofstream out = utils::getFileStream((std::filesystem::path(dir) / ("linkload_" + tag + ".csv")).string());
    out << "die,ring,channel,sub,cs,dir,busy,validBusy,validLoad\n";
    for (const auto &de : dies_) de->writeLinkLoad(out, de->cycles);
    if (links_.empty()) return;
    std::vector<const fabric::DieLink *> dioLinks, sllcLinks;
    for (const auto &l : links_) {
        if (dynamic_cast<const sllc::SllcLink *>(l.get())) sllcLinks.push_back(l.get());
        else dioLinks.push_back(l.get());
    }
    if (!dioLinks.empty()) {
        std::ofstream lo = utils::getFileStream((std::filesystem::path(dir) / ("3dio_" + tag + ".csv")).string());
        lo << dioLinks.front()->detailHeader() << '\n';
        for (const auto *l : dioLinks) l->writeDetail(lo);
    }
    if (!sllcLinks.empty()) {
        std::ofstream lo = utils::getFileStream((std::filesystem::path(dir) / ("sllc_" + tag + ".csv")).string());
        lo << sllcLinks.front()->detailHeader() << '\n';
        for (const auto *l : sllcLinks) l->writeDetail(lo);
    }
}

} // namespace ring
