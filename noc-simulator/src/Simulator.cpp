#include "Simulator.h"
#include "Utils.h"
#include <algorithm>
#include <set>

Simulator::Simulator(Arbiter &arb)
    : arb(arb), algo(arb.algo), g(algo.g), metrics(1, g, "") {
    entering.resize(g.n);
    exiting.resize(g.n);

    deflectionsAtNode.resize(g.n);

    injectionQueue.resize(g.n);
    injectionQueueIdx.resize(g.n);

    ejectedAtNode.resize(g.n);

    // A packet is never delivered more than the largest latency ahead.
    ejecting.resize(*std::max_element(g.ejectionLatency.begin(),
                                      g.ejectionLatency.end()) +
                    1);

    // A packet never arrives more than the longest link ahead.
    int longestLink = 1;
    for (auto &latencies : g.linkLatency)
        for (auto latency : latencies)
            longestLink = std::max(longestLink, latency);
    onLinks.resize(longestLink);
}

int Simulator::generatePacket(int destination, int source) {
    int pid = packetsInSimulation++;

    packets.push_back({destination, utils::None, source});

    currentNode.push_back(source);

    generationCycle.push_back(currentCycle);
    injectionCycle.push_back(-1);
    deliveryCycle.push_back(-1);
    deflections.push_back(0);
    onLink.push_back(0);

    generatedPackets++;
    metrics.totalPackets++;

    injectionQueue[source].push_back(pid);

    return pid;
}

void Simulator::injectPacket(int pid, int node) {

    entering[node].push_back(pid);
    activePackets.push_back(pid);
    currentNode[pid] = node;

    injectionCycle[pid] = currentCycle;
    injectedPackets++;
}

void Simulator::step() {

    // 1. Inject Packets
    for (int node = 0; node < g.n; node++) {
        auto &iter = injectionQueueIdx[node];
        auto &queue = injectionQueue[node];
        int injected = 0;

        while (iter < (int)queue.size()) {

            if (!canInject(node)) {
                break;
            }
            if (g.injectionPorts[node] &&
                injected == g.injectionPorts[node]) {
                break;
            }

            std::set<utils::Direction> broken;
            std::set<utils::Direction> notBroken;
            for (auto dir : utils::allDirections) {
                if (g.adjacencyList[node][dir] == -1)
                    broken.insert(dir);
                else
                    notBroken.insert(dir);
            }
            for (auto pid : entering[node]) {
                auto pdir = packets[pid].previousDirection;
                if (broken.count(pdir))
                    broken.erase(pdir);
                if (notBroken.count(pdir))
                    notBroken.erase(pdir);
            }

            int pid = queue[iter];
            if (broken.size()) {
                packets[pid].previousDirection = *broken.begin();
            } else {
                packets[pid].previousDirection = *notBroken.begin();
            }

            injectPacket(pid, node);
            injected++;

            iter++;
        }
    }

    // Propagate queue weights
    algo.clear();
    for (int nid = 0; nid < g.n; nid++) {

        utils::PropagationInfo propInfo;
        propInfo.injectionQueueSize =
            injectionQueue[nid].size() - injectionQueueIdx[nid];
        propInfo.deflectionValue = deflectionsAtNode[nid];
        ASSERT(deflectionsAtNode[nid] <= 4,
               "If a node has only 4 directions, there should be at most 4 "
               "deflections");

        algo.updateWeights(nid, propInfo);
    }

    currentCycle++;

    // 2. Route Packets
    // 2.1. Move all packets entering routers to exiting routers
    for (int pid : activePackets) {
        if (onLink[pid])
            continue;
        int node = currentNode[pid];

        // if the size is 0, the packet was already moved
        if (entering[node].size() == 0)
            continue;

        int free = 0;
        for (auto dir : utils::allDirections) {
            free += g.adjacencyList[node][dir] != -1;
        }

        std::set<utils::Direction> s;
        for (auto pid : entering[node]) {
            ASSERT(s.count(packets[pid].previousDirection) == 0,
                   "There shouldn't be repeated directions");
            s.insert(packets[pid].previousDirection);
        }

        ASSERT((int)entering[node].size() <= free,
               "Node " + std::to_string(node) + " has more packets (" +
                   std::to_string(entering[node].size()) +
                   ") than neighbors (" + std::to_string(free) + ")!");

        ASSERT(exiting[node].size() == 0,
               "In the simulator, when moving packets from entering to "
               "exiting, there should be no exiting packets");

        std::swap(entering[node], exiting[node]);
    }

    // 2.2. Arbitrate all packets exiting routers
    for (auto &x : deflectionsAtNode)
        x = 0;

    // currentCycle is already the cycle after this step
    auto linkSlot = [this](utils::Cycle cycle) -> std::vector<int> & {
        return onLinks[cycle % (utils::Cycle)onLinks.size()];
    };

    for (int pid : activePackets) {
        if (onLink[pid])
            continue;
        int node = currentNode[pid];

        // if the size is 0, the packet was already arbitrated
        if (exiting[node].size() == 0)
            continue;

        std::vector<int> arbitration =
            arb.arbitrate(packets, exiting[node], node);

        std::array<int, 4> option;
        for (int i = 0; i < (int)exiting[node].size(); i++) {
            int pid = exiting[node][i];

            auto &packet = packets[pid];
            auto chosenDir = arbitration[i];

            option = algo.getPreferences(packet, node);
            int minimal_value = utils::INF;
            for (auto x : option)
                minimal_value = std::min(minimal_value, x);
            deflections[pid] += option[chosenDir] != minimal_value;

            deflectionsAtNode[node] += option[chosenDir] != minimal_value;

            packet.previousDirection = static_cast<utils::Direction>(chosenDir);
            int newNode = g.adjacencyList[node][chosenDir];
            currentNode[pid] = newNode;
            int latency = g.linkLatency[node][chosenDir];
            if (latency == 1) {
                entering[newNode].push_back(pid);
            } else {
                onLink[pid] = 1;
                linkSlot(currentCycle + latency - 1).push_back(pid);
            }
        }
        exiting[node].clear();
    }

    // 2.3. Packets reaching the end of their link enter the next router
    auto &arriving = linkSlot(currentCycle);
    for (int pid : arriving) {
        onLink[pid] = 0;
        entering[currentNode[pid]].push_back(pid);
    }
    arriving.clear();

    metrics.totalCycles++;

    for (int pid : activePackets) {
        if (onLink[pid])
            continue;
        int nid = currentNode[pid];
        int neigh = 0;
        for (auto x : g.adjacencyList[nid])
            neigh += x != -1;
        metrics.nodeUsage[nid] += ((double)1) / neigh;

        int dir = utils::opposite(packets[pid].previousDirection);
        metrics.edgeUsage[0][nid][dir]++;
    }

    // 3. Eject packets that leave the network the next cycle
    std::vector<int> arrived;
    for (auto pid : activePackets) {
        if (onLink[pid])
            continue;
        int node = currentNode[pid];

        if (node != packets[pid].destination)
            continue;

        // No free ejection port: the packet stays and is routed out again.
        if (g.ejectionPorts[node] &&
            ejectedAtNode[node] == g.ejectionPorts[node]) {
            deflections[pid]++;
            continue;
        }
        ejectedAtNode[node]++;

        arrived.push_back(pid);

        tmpPackets_.clear();
        for (auto x : entering[node]) {
            if (x == pid)
                continue;
            tmpPackets_.push_back(x);
        }
        std::swap(tmpPackets_, entering[node]);
    }

    for (auto pid : arrived) {
        ejectedAtNode[packets[pid].destination] = 0;
    }

    // arrived lists the packets that left, in activePackets order.
    int kept = 0, next = 0;
    for (int pid : activePackets) {
        if (next < (int)arrived.size() && arrived[next] == pid)
            next++;
        else
            activePackets[kept++] = pid;
    }
    activePackets.resize(kept);

    // currentCycle is already the cycle after this step: the arrival cycle
    auto slot = [this](utils::Cycle cycle) -> std::vector<int> & {
        return ejecting[cycle % (utils::Cycle)ejecting.size()];
    };
    for (auto pid : arrived) {
        int node = packets[pid].destination;
        slot(currentCycle + g.ejectionLatency[node]).push_back(pid);
    }

    deliveredLastCycle.clear();
    auto &due = slot(currentCycle);
    for (auto pid : due) {
        deliveredPacketsCount++;

        deliveryCycle[pid] = currentCycle;

        metrics.deliveredPackets++;
        PacketInfo pinfo = packetInfo(pid);
        metrics.addPacket(pinfo);

        deliveredLastCycle.push_back(pid);
    }
    due.clear();
}

PacketInfo Simulator::packetInfo(int pid) const {
    PacketInfo pinfo;
    pinfo.source = packets[pid].source;
    pinfo.deflections = deflections[pid];
    pinfo.networkLatency = deliveryCycle[pid] - injectionCycle[pid];
    pinfo.packetLatency = deliveryCycle[pid] - generationCycle[pid];
    pinfo.injectionDelay = injectionCycle[pid] - generationCycle[pid];
    return pinfo;
}
