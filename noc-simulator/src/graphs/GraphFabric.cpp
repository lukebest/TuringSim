#include "GraphFabric.h"
#include "Utils.h"
#include <algorithm>

using fabric::Channel;
using fabric::TxnPtr;

class GraphFabric::Port : public fabric::NocPort {
  public:
    Port(GraphFabric &f, int node, fabric::PortInfo info) : fab(f), node(node), info_(std::move(info)) {}
    const fabric::PortInfo &info() const override { return info_; }
    bool canSend(Channel ch, int sub) const override {
        if (sub < 0 || sub >= fab.p_.subChannels[fabric::idx(ch)]) return false;
        if (!stage.empty(ch, sub)) return false;
        const Simulator &s = *fab.sims_[fabric::idx(ch)][sub];
        return static_cast<int>(s.injectionQueue[node].size()) - s.injectionQueueIdx[node] < fab.p_.injectionLimit;
    }
    bool send(TxnPtr t) override {
        if (!canSend(t->channel, t->subChannel)) return false;
        ASSERT(t->src == info_.id, "transaction src does not match the port");
        if (t->id == 0) t->id = fab.newTxnId();
        const fabric::Tick now = fab.kernel_->now();
        if (t->created < 0) t->created = now;
        fab.inFlight_++;
        stage.put(std::move(t), now);
        return true;
    }
    void bindSink(fabric::PortSink *s) override { sink = s; }
    double costTo(const fabric::GlobalPortId &dst, Channel) const override {
        if (dst.die != 0) return -1;
        auto c = fab.g_.coordinates[node], d = fab.g_.coordinates[dst.port];
        return std::abs(c.first - d.first) + std::abs(c.second - d.second);
    }

    GraphFabric &fab;
    const int node;
    fabric::PortInfo info_;
    fabric::PortSink *sink = nullptr;
    fabric::TxStage stage;
    std::deque<TxnPtr> ready;
};

class GraphFabric::Engine : public fabric::Clocked {
  public:
    explicit Engine(GraphFabric &f) : fab(f) {}
    void evaluate(fabric::Cycle c) override { fab.step(c); }
    GraphFabric &fab;
};

GraphFabric::GraphFabric(const Graph &g, const RoutingAlgorithmCreator &algoc, const ArbiterCreator &arbc, Params p)
    : g_(g), p_(p) {
    ASSERT(p_.flitBytes > 0 && p_.injectionLimit > 0, "bad GraphFabric parameters");
    for (int ch = 0; ch < fabric::kChannelCount; ch++) {
        ASSERT(p_.subChannels[ch] >= 1 && p_.subChannels[ch] <= fabric::TxStage::kMaxSub, "bad sub-channel count");
        for (int sub = 0; sub < p_.subChannels[ch]; sub++) {
            algos_.push_back(algoc(g_));
            arbs_.push_back(arbc(*algos_.back()));
            sims_[ch].push_back(std::make_unique<Simulator>(*arbs_.back()));
            pidMap_[ch].emplace_back();
        }
    }
    auto addPort = [&](int node, const char *type, fabric::Role role) {
        fabric::PortInfo info;
        info.id = {0, static_cast<std::uint32_t>(node)};
        info.name = std::string("node") + std::to_string(node) + "." + type;
        info.deviceType = type;
        info.role = role;
        info.flitBytes = static_cast<std::uint32_t>(p_.flitBytes);
        info.subChannels = p_.subChannels;
        ports_.push_back(std::make_unique<Port>(*this, node, info));
        portByNode_[node] = ports_.back().get();
    };
    for (int n : g_.cores) addPort(n, "Core", fabric::Role::Requester);
    for (int n : g_.memoryControllers) addPort(n, "MC", fabric::Role::Memory);
    engine_ = std::make_unique<Engine>(*this);
}

GraphFabric::~GraphFabric() = default;

void GraphFabric::elaborate(fabric::SimKernel &k) {
    kernel_ = &k;
    domain_ = k.addDomain("noc_graph", p_.ghz);
    for (auto &p : ports_) p->info_.nocDomain = domain_;
    k.addClocked(domain_, engine_.get());
}

std::vector<fabric::NocPort *> GraphFabric::ports() {
    std::vector<fabric::NocPort *> out;
    for (auto &p : ports_) out.push_back(p.get());
    return out;
}

void GraphFabric::step(fabric::Cycle) {
    const fabric::Tick now = kernel_->now();
    // 1. staged transactions -> packets (visible one cycle after send)
    for (auto &port : ports_)
        for (int ch = 0; ch < fabric::kChannelCount; ch++)
            for (int sub = 0; sub < p_.subChannels[ch]; sub++) {
                if (!port->stage.peek(static_cast<Channel>(ch), sub, now)) continue;
                TxnPtr t = port->stage.take(static_cast<Channel>(ch), sub);
                ASSERT(t->dst.die == 0 && portByNode_.count(static_cast<int>(t->dst.port)),
                       "GraphFabric: destination " << t->dst.str() << " is not a core or memory controller");
                const std::uint32_t n =
                    ch == fabric::idx(Channel::DAT)
                        ? std::max<std::uint32_t>(1, (t->sizeBytes + p_.flitBytes - 1) / p_.flitBytes)
                        : 1;
                t->injected = now;
                auto pend = std::make_shared<Pending>(Pending{t, n});
                Simulator &s = *sims_[ch][sub];
                for (std::uint32_t i = 0; i < n; i++) {
                    int pid = s.generatePacket(static_cast<int>(t->dst.port), port->node);
                    pidMap_[ch][sub][pid] = pend;
                }
            }
    // 2. advance every network one cycle and collect deliveries
    for (int ch = 0; ch < fabric::kChannelCount; ch++)
        for (int sub = 0; sub < p_.subChannels[ch]; sub++) {
            Simulator &s = *sims_[ch][sub];
            s.step();
            for (int pid : s.deliveredLastCycle) {
                auto it = pidMap_[ch][sub].find(pid);
                ASSERT(it != pidMap_[ch][sub].end(), "unknown packet delivered");
                auto pend = it->second;
                pidMap_[ch][sub].erase(it);
                pend->txn->deflections += s.deflections[pid];
                netLatency_.add(static_cast<double>(s.deliveryCycle[pid] - s.injectionCycle[pid]));
                deflections_.add(s.deflections[pid]);
                packets_++;
                if (--pend->remaining == 0) portByNode_.at(static_cast<int>(pend->txn->dst.port))->ready.push_back(pend->txn);
            }
        }
    // 3. deliver complete transactions
    for (auto &port : ports_)
        while (!port->ready.empty()) {
            TxnPtr &t = port->ready.front();
            if (port->sink && !port->sink->canAccept(*t)) break;
            t->delivered = now;
            TxnPtr out = std::move(t);
            port->ready.pop_front();
            inFlight_--;
            if (port->sink) port->sink->deliver(std::move(out), now);
        }
}

void GraphFabric::collectStats(fabric::Stats &s) const {
    s.set("graphNodes", g_.n);
    s.set("graphPackets", static_cast<double>(packets_));
    s.accum("PacketNetworkLatencyCycles", netLatency_);
    s.accum("PacketDeflections", deflections_);
}
