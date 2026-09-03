# Routing Algorithms

> **Navigation:** [README](../README.md) | [Main Page](MAINPAGE.md) | [Configuration](CONFIG.md) | **Routing Algorithms** | [Output Logs](OUTPUT_LOGS.md) | [Visualization](VISUALIZATION.md)

Every routing algorithm answers two questions:

1. Given a packet at node X heading for node D, which neighbors should it try, and in what order?
2. When multiple packets at the same router all want output links in the same cycle, who gets what?

The first is the routing logic (`getNextHops`). The second is the selection strategy. Each algorithm picks its own combination.

---

## How the Routing Tables Work

All algorithms except Manhattan build their tables with Dijkstra, but it's not standard Dijkstra on the topology graph. The state space is expanded to account for directional context:

```
State = (currentNode, previousNode, skippedUTurn)
```

Why? Because UTurnRouters create constraints. If a packet at a UTurnRouter came from node A and chose NOT to go back to A (i.e., it went forward instead of U-turning), the `skippedUTurn` flag gets set. Once set, the packet can no longer U-turn at any future UTurnRouter. This means the cost of reaching a destination depends not just on where you are, but on where you came from and whether you burned your U-turn option.

The Dijkstra runs **backward** from each destination. It seeds the priority queue with all states at the destination node (cost 0), then relaxes edges in reverse. The link cost is `link.cycles + destinationNode.cycles` (link traversal time + router processing time). After convergence, for each reachable state `(node, prev, skipped)`, the table stores the valid next hops with their remaining-path costs, sorted cheapest first.

This precomputation runs once at simulator startup. For the default 4-quadrant topology it takes a few seconds. For Mesh2DEx with large grids it can take longer.

Manhattan routing skips all of this. `GreedyManhattanRouting::initialize()` is a no-op — it intentionally does not call `DijkstraRouting::initialize()` to avoid the O(V*E*log V) cost. At each hop it just computes `|neighbor.x - dest.x| + |neighbor.y - dest.y|` for each neighbor.

---

## The Eight Algorithms

### ShortestPathRouting

The straightforward one. Looks up the Dijkstra table, returns neighbors sorted by remaining path cost. Uses the **global optimal** solver with **SUM** aggregation for contention — when packets compete, the solver minimizes the total cost across all of them. This finds the mathematically best assignment but can be slow if 5+ packets are at the same router (the solver caps at 100k recursive iterations).

Under low load this gives the best latency. Under high load it concentrates traffic on a few shortest paths, creating hotspots.

Config key: `ShortestPathRouting`

### GreedyManhattanRouting

No routing tables. At each hop, rank neighbors by Manhattan distance to destination. That's it.

Uses **global optimal** with **MAX** aggregation — the solver minimizes the worst-case cost among contending packets rather than the sum. This means when two packets compete, the solver prefers giving the worse-off packet the better link.

Since it doesn't follow precomputed shortest paths, traffic tends to spread out more across the network. It can take non-minimal routes on the hierarchical topology because Manhattan distance doesn't account for the actual link structure (gaps between quadrants, UTurnRouter detours). But the load balancing effect often compensates.

Config key: `GreedyManhattanRouting`

### GreedyLifetimeRouting

Uses the same Dijkstra tables as ShortestPathRouting. The twist: each neighbor's cost gets the packet's current age added to it. So the cost reported to the solver is `(currentCycle - generationTime) + remainingPathCost`. Since age is the same for all neighbors of a given packet, the sort order within one packet's options doesn't change — but the **cross-packet** comparison does. An old packet's costs are all inflated by its age, which under MAX aggregation means the solver prioritizes routing old packets over young ones.

The intent is fairness: minimize the worst total lifetime any packet experiences.

Config key: `GreedyLifetimeRouting`

### GreedyAgeRouting

Like GreedyLifetimeRouting but throws away the remaining distance. Every option for a packet gets cost = `currentCycle - generationTime`. All options have equal cost within a single packet (so the Dijkstra-based sort order is preserved as a tiebreaker), but across packets the oldest one gets priority under MAX aggregation.

Pure age-based fairness. Doesn't care if a packet is 1 hop from its destination or 50 — if it's the oldest, it goes first. This can hurt throughput because it may prioritize an old packet that still has a long way to go over a young packet that's almost done.

Config key: `GreedyAgeRouting`

### StaticShortestPathRouting

Same routing tables as ShortestPathRouting. Different contention solver: **desirable + emergency eviction** with **SUM** aggregation.

Instead of brute-forcing all combinations, it does three passes:
1. For each packet, identify "desirable" outputs (minimum-cost links). Sort packets by desirable set size — most constrained first. Greedily assign each to a free desirable link.
2. Unrouted packets try any valid (non-desirable) link.
3. Still stuck? Evict another packet from a link to make room. The evicted packet is dropped.

Much faster than global optimal when there are many contending packets. The tradeoff is that it may not find the globally best assignment — a packet that could have slightly compromised to help two others won't, because the passes are greedy.

Config key: `StaticShortestPathRouting`

### StaticAgePriorityRouting

Same as StaticShortestPathRouting but changes the sort order in pass 1: sort by packet age (oldest first) instead of desirable set size. MAX aggregation.

Oldest packets pick their preferred link first. Younger packets take leftovers. Combines the speed of the desirable/eviction solver with age-based fairness.

Config key: `StaticAgePriorityRouting`

### DistanceToDestPriorityRouting

Same desirable/eviction solver, but sort by remaining distance to destination (closest first). SUM aggregation.

The idea: packets that are almost at their destination should get priority because finishing them frees up network capacity. Clearing near-done packets quickly reduces overall occupancy, which benefits everyone.

Config key: `DistanceToDestPriorityRouting`

### GreedyBacktrackDistancePriorityRouting

Uses the **greedy backtrack** solver (not desirable/eviction). Packets sorted by remaining distance (closest first). SUM aggregation.

Closest packet picks its best link. Next closest picks from what's left. If a packet has no valid option, the solver backtracks: undo the previous packet's assignment, try that packet's second-best link, continue forward. This is a DFS over the assignment tree — it finds the first complete assignment without drops, or minimizes drops if a complete assignment is impossible.

Config key: `GreedyBacktrackDistancePriorityRouting`

---

## Summary Table

| Algorithm | Next-hop logic | Contention solver | Aggregation | Speed |
|-----------|---------------|-------------------|-------------|-------|
| ShortestPath | Dijkstra table | Global optimal | SUM | Slow under heavy contention |
| Manhattan | \|dx\|+\|dy\| | Global optimal | MAX | Fast (no tables) |
| Lifetime | Dijkstra + age | Global optimal | MAX | Same as ShortestPath |
| Age | Age only | Global optimal | MAX | Same as ShortestPath |
| StaticShortestPath | Dijkstra table | Desirable/eviction | SUM | Fast |
| StaticAgePriority | Dijkstra table | Age-priority eviction | MAX | Fast |
| DistanceToDestPriority | Dijkstra table | Distance-priority eviction | SUM | Fast |
| BacktrackDistPriority | Dijkstra table | Greedy backtrack + distance sort | SUM | Medium |

---

## When to Use What

For benchmarking or comparing algorithms, enable several at once — the simulator runs them all in sequence on the same traffic.

ShortestPathRouting is the natural baseline: globally optimal paths, globally optimal contention solving. If anything beats it, that's interesting.

Manhattan is worth testing on large or heavily loaded topologies where ShortestPath creates hotspots. It doesn't need routing tables so it also starts faster.

The desirable/eviction algorithms (Static*, DistanceToDest*) trade optimality for speed. If the global optimal solver is a bottleneck (check the time per cycle), switch to one of these.

The fairness-oriented algorithms (Lifetime, Age, AgePriority) matter when you care about tail latency — the worst packet experience — rather than average throughput. MAX aggregation means the solver explicitly optimizes for the worst-off packet at each contention point.

---

## Running Sweeps

Set up a parameter sweep in `config.txt`:

```
ShortestPathRouting 1
GreedyManhattanRouting 1
StaticShortestPathRouting 1
DistanceToDestPriorityRouting 1

injection_mode 2
traffic_pattern 1
WithoutUTurnRouters 1
num_repeats 10

100000 0.01
100000 0.05
100000 0.10
100000 0.20
100000 0.40
```

This runs 4 algorithms x 5 rates x 10 repeats = 200 simulation runs. Result files are named with the algorithm and rate, so `process_scenarios.py` can parse them and plot latency/throughput vs. load per algorithm.

Metric definitions: [Output Logs](OUTPUT_LOGS.md).
