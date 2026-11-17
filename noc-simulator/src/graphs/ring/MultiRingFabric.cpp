#include "graphs/ring/MultiRingFabric.h"
#include "Utils.h"
#include <filesystem>
#include <fstream>

namespace ring {

MultiRingFabric::MultiRingFabric(std::shared_ptr<const MultiDieTopology> topo, Mechanisms mech, GatewaySelect gw)
    : topo_(std::move(topo)), mech_(mech), gw_(gw) {
    for (const DieDef &d : topo_->dies) dies_.push_back(std::make_unique<DieEngine>(*this, d, mech_, pool_));

    // Inter-die links and gateways.
    for (const LinkDef &l : topo_->links) {
        auto link = std::make_unique<InterDieLink>(l.name, topo_->linkParams);
        for (int side = 0; side < 2; side++)
            for (std::uint32_t port : l.ports[side]) {
                Bridge *b = die(l.die[side]).bridge(port);
                ASSERT(b, "gateway port missing");
                ASSERT(!b->link(), "port " << b->info().name << " is a gateway of two links");
                b->setLink(link.get(), side);
                link->setEnd(side, b);
                gateways_[{l.die[side], l.die[side ^ 1]}].push_back(b);
            }
        links_.push_back(std::move(link));
    }
    // aic3dioAllTgtEn masks: per ring, gateway CSs grouped by the remote die.
    for (auto &de : dies_) {
        de->gatewayMask_.assign(de->mr.ringCnt, {});
        for (auto &kv : gateways_) {
            if (kv.first.first != de->def.id) continue;
            for (Bridge *b : kv.second) {
                de->gatewayPeerDie_[b->dev.portId] = kv.first.second;
                for (auto &leg : b->dev.legs) {
                    const NiAddr &a = leg[fabric::idx(fabric::Channel::REQ)];
                    auto &m = de->gatewayMask_[a.ring][kv.first.second];
                    m.first |= 1ull << a.cs;
                    if (a.slot == DOWN) m.second |= 1ull << a.cs;
                }
            }
        }
    }
    for (auto &de : dies_)
        for (auto &b : de->bridges()) ports_.push_back(b.get());
    // Cost hint for a die crossing, in fabric cycles of the slowest die.
    const LinkParams &lp = topo_->linkParams;
    double minGHz = 1e9;
    for (const DieDef &d : topo_->dies) minGHz = std::min(minGHz, d.nocGHz);
    linkCostHint_ = (lp.latency + 2) * minGHz / lp.ghz;
}

MultiRingFabric::~MultiRingFabric() = default;

void MultiRingFabric::elaborate(fabric::SimKernel &k) {
    kernel_ = &k;
    for (auto &de : dies_) {
        de->domain = k.addDomain("noc_die" + std::to_string(de->def.id), de->def.nocGHz);
        k.addClocked(de->domain, de.get());
        for (auto &b : de->bridges()) {
            // PortInfo is part of the NocPort contract; fill the clock now.
            const_cast<fabric::PortInfo &>(b->info()).nocDomain = de->domain;
        }
    }
    for (auto &l : links_) l->attach(k);
}

DieEngine &MultiRingFabric::die(int id) {
    for (auto &d : dies_)
        if (d->def.id == id) return *d;
    throw std::runtime_error("MultiRingFabric: unknown die " + std::to_string(id));
}

const std::vector<Bridge *> &MultiRingFabric::gateways(int d, int next) const {
    static const std::vector<Bridge *> none;
    auto it = gateways_.find({d, next});
    return it == gateways_.end() ? none : it->second;
}

bool MultiRingFabric::quiescent() const {
    if (inFlight_ != 0) return false;
    std::int64_t slots = 0;
    for (auto &de : dies_) slots += de->staticSlots();
    if (pool_.live() != slots) return false;
    for (auto &l : links_)
        if (!l->idle()) return false;
    return true;
}

void MultiRingFabric::collectStats(fabric::Stats &s) const {
    s.set("mechanisms", 0);
    s.set("dies", static_cast<double>(dies_.size()));
    s.set("interDieLinks", static_cast<double>(links_.size()));
    for (auto &de : dies_) de->collect(s, "die" + std::to_string(de->def.id) + "_");
    std::uint64_t lt = 0, lb = 0, busy = 0;
    for (auto &l : links_) {
        lt += l->txns[0] + l->txns[1];
        lb += l->beats[0] + l->beats[1];
        busy += l->busyCycles[0] + l->busyCycles[1];
    }
    s.set("linkTransactions", static_cast<double>(lt));
    s.set("linkBeats", static_cast<double>(lb));
    s.set("linkBusyCycles", static_cast<double>(busy));
    std::int64_t slots = 0;
    for (auto &de : dies_) slots += de->staticSlots();
    // Flits still allocated besides the permanent leaf-tag slots. After a
    // drained run this must be 0 (i-tag holes are cancelled after 2 passes).
    s.set("staticSlotFlits", static_cast<double>(slots));
    s.set("leakedFlits", static_cast<double>(pool_.live() - slots));
}

void MultiRingFabric::writeDetail(const std::string &dir, const std::string &tag) const {
    std::ofstream out = utils::getFileStream((std::filesystem::path(dir) / ("linkload_" + tag + ".csv")).string());
    out << "die,ring,channel,sub,cs,dir,busy,validBusy,validLoad\n";
    for (auto &de : dies_) de->writeLinkLoad(out, de->cycles);
    std::ofstream lo = utils::getFileStream((std::filesystem::path(dir) / ("dielinks_" + tag + ".csv")).string());
    lo << "link,dir,transactions,beats,busyCycles\n";
    for (auto &l : links_)
        for (int d = 0; d < 2; d++)
            lo << l->name << ',' << d << ',' << l->txns[d] << ',' << l->beats[d] << ',' << l->busyCycles[d] << '\n';
}

} // namespace ring
