#include "endpoints/Endpoints.h"
#include "Utils.h"
#include <set>

namespace endpoints {

using fabric::Channel;
using fabric::Tick;
using fabric::TxnPtr;

void RequestStats::write(fabric::Stats &s) const {
    s.set("readsIssued", static_cast<double>(readsIssued));
    s.set("readsCompleted", static_cast<double>(readsDone));
    s.set("writesIssued", static_cast<double>(writesIssued));
    s.set("writesCompleted", static_cast<double>(writesDone));
    s.accum("ReadLatencyNs", readLatencyNs);
    s.accum("WriteLatencyNs", writeLatencyNs);
    s.accum("RequestInjectDelayNs", injectDelayNs);
    s.histogram("cbusyHistogram", cbusyHist);
}

// ------------------------------------------------------------- requester

SyntheticRequester::SyntheticRequester(std::string name, Params p, TargetPicker pick, RequestStats &stats)
    : CycleEndpoint(std::move(name), p.ghz), p_(p), pick_(std::move(pick)), stats_(stats), rng_(p.seed) {}

void SyntheticRequester::start() { ASSERT(!ports_.empty(), name() << " has no port"); }

bool SyntheticRequester::busy() const {
    return generated_ < p_.maxRequests || !inflight_.empty() || !reqQueue_.empty() || !datQueue_.empty();
}

void SyntheticRequester::evaluate(fabric::Cycle) {
    fabric::NocPort &port = *ports_[0];
    const Tick now = kernel_->now();
    // generate
    if (generated_ < p_.maxRequests && static_cast<int>(inflight_.size()) < p_.outstanding &&
        uni_(rng_) < p_.rate) {
        std::uint64_t id = nextId_++;
        bool read = uni_(rng_) < p_.readFraction;
        inflight_[id] = {read, pick_(rng_, port.info().id), now};
        reqQueue_.push_back(id);
        generated_++;
        (read ? stats_.readsIssued : stats_.writesIssued)++;
    }
    // send REQ
    if (!reqQueue_.empty() && port.canSend(Channel::REQ, 0)) {
        std::uint64_t id = reqQueue_.front();
        Pending &pd = inflight_.at(id);
        auto t = makeTxn(Channel::REQ, pd.read ? ReadNoSnp : WriteNoSnp, port.info().id, pd.target, id, 0);
        t->created = pd.created;
        auto info = std::make_shared<ReqInfo>();
        info->requestId = id;
        info->size = p_.size;
        t->payload = info;
        pd.issued = now;
        stats_.injectDelayNs.add(fabric::ticksToNs(now - pd.created));
        port.send(std::move(t));
        reqQueue_.pop_front();
    }
    // send write data (one DAT sub-channel picked round robin)
    if (!datQueue_.empty()) {
        const int subs = port.info().subChannels[fabric::idx(Channel::DAT)];
        for (int sub = 0; sub < subs; sub++) {
            if (!port.canSend(Channel::DAT, sub)) continue;
            auto &w = datQueue_.front();
            auto t = makeTxn(Channel::DAT, NCBWrData, port.info().id, w.second, w.first, p_.size);
            t->subChannel = static_cast<std::uint8_t>(sub);
            port.send(std::move(t));
            datQueue_.pop_front();
            break;
        }
    }
}

void SyntheticRequester::commit(fabric::Cycle) {
    const Tick now = kernel_->now();
    while (!arrived_.empty()) {
        TxnPtr t = std::move(arrived_.front());
        arrived_.pop_front();
        auto it = inflight_.find(t->tag);
        ASSERT(it != inflight_.end(), name() << ": response for unknown request " << t->tag);
        stats_.cbusyHist[t->cbusy]++;
        if (t->opcode == CompData) {
            stats_.readLatencyNs.add(fabric::ticksToNs(now - it->second.created));
            stats_.readsDone++;
            inflight_.erase(it);
        } else if (t->opcode == DBIDResp) {
            datQueue_.push_back({t->tag, t->src});
        } else if (t->opcode == Comp) {
            stats_.writeLatencyNs.add(fabric::ticksToNs(now - it->second.created));
            stats_.writesDone++;
            inflight_.erase(it);
        } else {
            ASSERT(false, name() << ": unexpected opcode " << t->opcode);
        }
    }
}

void SyntheticRequester::deliver(TxnPtr txn, Tick) { arrived_.push_back(std::move(txn)); }

// ------------------------------------------------------------- memories

static TxnPtr respond(const fabric::Transaction &in, Opcode op, Channel ch, std::uint32_t size) {
    auto r = makeTxn(ch, op, in.dst, in.src, in.tag, size);
    r->cbusy = 0;
    return r;
}

void FixedLatencyMemory::onReceive(TxnPtr t, Tick now) {
    const Tick at = now + fabric::nsToTicks(latency_);
    if (t->opcode == ReadNoSnp) {
        auto info = std::static_pointer_cast<ReqInfo>(t->payload);
        auto r = respond(*t, CompData, Channel::DAT, info ? info->size : 64);
        r->subChannel = static_cast<std::uint8_t>(t->tag % static_cast<std::uint64_t>(
                                                      ports_[0]->info().subChannels[fabric::idx(Channel::DAT)]));
        submit(std::move(r), at);
        requestsServed++;
    } else if (t->opcode == WriteNoSnp) {
        submit(respond(*t, DBIDResp, Channel::RSP, 0), now);
    } else if (t->opcode == NCBWrData) {
        submit(respond(*t, Comp, Channel::RSP, 0), at);
        requestsServed++;
    } else {
        ASSERT(false, name() << ": unexpected opcode " << t->opcode);
    }
}

// Arrival is stamped with the cycle in which the fabric delivered it, so the
// response is ready exactly `latency` cycles later (same as the TLM memory).
void CycleMemory::deliver(TxnPtr txn, Tick) { incoming_.push_back({kernel_->cycles(domain()), std::move(txn)}); }

void CycleMemory::evaluate(fabric::Cycle c) {
    cycle_ = c;
    fabric::NocPort &port = *ports_[0];
    while (!incoming_.empty()) {
        const fabric::Cycle at = incoming_.front().first;
        TxnPtr t = std::move(incoming_.front().second);
        incoming_.pop_front();
        if (t->opcode == ReadNoSnp) {
            auto info = std::static_pointer_cast<ReqInfo>(t->payload);
            auto r = respond(*t, CompData, Channel::DAT, info ? info->size : 64);
            r->subChannel = static_cast<std::uint8_t>(
                t->tag % static_cast<std::uint64_t>(port.info().subChannels[fabric::idx(Channel::DAT)]));
            work_.push_back({at + latency_, std::move(r)});
            requestsServed++;
        } else if (t->opcode == WriteNoSnp) {
            work_.push_back({at, respond(*t, DBIDResp, Channel::RSP, 0)});
        } else if (t->opcode == NCBWrData) {
            work_.push_back({at + latency_, respond(*t, Comp, Channel::RSP, 0)});
            requestsServed++;
        }
    }
    // send every ready response whose channel register is free
    std::set<std::pair<int, int>> used;
    for (auto it = work_.begin(); it != work_.end();) {
        if (it->first > c) {
            ++it;
            continue;
        }
        auto key = std::make_pair(fabric::idx(it->second->channel), static_cast<int>(it->second->subChannel));
        if (used.count(key) || !port.canSend(it->second->channel, it->second->subChannel)) {
            used.insert(key); // keep per-channel order
            ++it;
            continue;
        }
        used.insert(key);
        port.send(std::move(it->second));
        it = work_.erase(it);
    }
}

// ------------------------------------------------------------- binding

void NodeSet::bind(fabric::Endpoint &e, fabric::NocPort &port) { bindings_.push_back({&e, &port}); }

void NodeSet::finalize(fabric::SimKernel &k) {
    std::set<fabric::NocPort *> bound;
    for (auto &b : bindings_) {
        ASSERT(!bound.count(b.second), "port " << b.second->info().name << " bound twice");
        bound.insert(b.second);
    }
    for (fabric::NocPort *p : fabric_.ports())
        if (!bound.count(p)) {
            auto &s = add<SinkEndpoint>("sink_" + p->info().name);
            bindings_.push_back({&s, p});
        }
    std::set<fabric::Endpoint *> attached;
    for (auto &b : bindings_) {
        if (!attached.count(b.first)) {
            b.first->attach(k, fabric_);
            attached.insert(b.first);
        }
        b.first->bind(*b.second);
        b.second->bindSink(b.first);
    }
    for (auto &n : nodes_) n->start();
}

bool NodeSet::busy() const {
    for (auto &n : nodes_)
        if (n->busy()) return true;
    return false;
}

} // namespace endpoints
