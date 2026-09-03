# Network-on-Chip Simulator — System Design & Architecture

> **Navigation:** [README](../README.md) | **Main Page** | [Configuration](CONFIG.md) | [Routing Algorithms](COMPARISON.md) | [Output Logs](OUTPUT_LOGS.md) | [Visualization](VISUALIZATION.md)

This is a cycle-accurate simulator for routing packets across mesh-like Network-on-Chip topologies. You configure it with a `config.txt`, it generates a topology and traffic, runs the simulation cycle by cycle, and spits out latency/throughput numbers plus optional heatmap and animation data.

The default topology is a 24x21 grid split into 4 quadrants. LargeRouters sit at integer coordinates, connected by links. SmallRouters fill the gaps between LR pairs. Each SmallRouter has two Cores and two MemoryControllers hanging off it as leaf nodes. UTurnRouters live at the quadrant boundaries (rows 0, 10, 11, 21 and columns 0, 13, 14, 24) and let packets reverse direction. Four "exception blocks" at specific positions use faulty Dummy/UB nodes instead of real PEs — those don't participate in traffic.

The whole thing is driven by `config.txt`. No recompilation needed to change algorithms, topologies, injection rates, or measurement phases.

| I need to... | Go to |
|---|---|
| Configure a run | [Configuration Reference](CONFIG.md) |
| Understand the routing algorithms | [Routing Algorithms](COMPARISON.md) |
| Read output files | [Output Logs](OUTPUT_LOGS.md) |
| Make plots and heatmaps | [Visualization](VISUALIZATION.md) |
| Browse the C++ classes | Run `doxygen Doxyfile` locally and open `html/index.html` |

---

## Running It

**Docker:**
```bash
docker compose up --build
```
Output goes to `output/results-N/`. After the first build, just `docker compose up` to re-run with updated `config.txt`.

**Native:**
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/simulator          # or build\Release\simulator.exe
```
Reads `config.txt` from the working directory.

**CLI flags:** `--outputDir=path`, `--verbose`, `--topology-only`, `--version`.

---

## What Happens During a Run

The simulator loops cycle by cycle. Each cycle does:

1. **Update resources** — decrement busy timers on links and routers.
2. **Advance packets** — this is where the interesting stuff happens. All packets sitting at a router get grouped by which router they're at. For each router, the routing algorithm produces a preference-ordered list of next hops for every packet. Then the contention solver assigns packets to output links. The solver implementation depends on the algorithm — see below.
3. **Generate packets** — any packets whose generation time matches the current cycle get added to the active set.
4. **Inject packets** — active packets at their source PE move into the attached router's injection buffer (infinite capacity). The buffer head enters the network when the router is free.

A packet's lifecycle: GENERATED → BUFFERED (in router injection buffer) → IN_TRANSIT (hopping through links/routers) → DELIVERED (or LOST if it gets stuck with no valid output).

The simulation stops when every packet has been delivered or dropped.

### Contention at a Router

This is the core problem. Say three packets are at the same router, each wanting to go to a different (or same) neighbor. The routing algorithm gives each packet a ranked list of next hops. The simulator has to pick one output link per packet without two packets using the same link.

There are six strategies for this, each algorithm picks one:

**Global Optimal** — brute-force. Try every combination of packet-to-link assignments, score each combo, pick the best. The score is either the sum of all costs (SUM) or the worst single cost (MAX). Has a recursion depth limit of 100k iterations to avoid blowing up. Dropping a packet costs 100000 as a penalty, so the solver strongly prefers routing over dropping.

**Greedy Backtrack** — assign packets one at a time in order. If packet #3 has no available link, undo packet #2's assignment, try #2's second choice, and retry #3. Depth-first search over the assignment space. Fast, finds the first feasible solution but not necessarily optimal.

**Desirable + Emergency Eviction** — three passes. First, each packet's "desirable" outputs are its minimum-cost links. Sort packets by how many desirable options they have (most constrained first), assign them greedily to desirable links. Second pass: unrouted packets try any valid link. Third: if a packet still can't route, it evicts another packet from an occupied link. The evicted packet is dropped.

The age-priority and distance-priority variants just change the sort order in the first pass.

### Warmup and Cooldown

If `warmup_cycles` is set (say, 1000), the first 1000 cycles of traffic are injected normally but those packets are excluded from all reported metrics. This matters because an empty network gives unrealistically low latencies — you need the pipes full before measuring.

`cooldown_max_cycles` does the opposite: after the measurement window, keep injecting background traffic so the network stays loaded while the remaining measurement packets drain. Without this, the tail end of measurement packets experience an artificially empty network.

The measurement window resets the running max counters (pending queue size, injection buffer size) at the warmup-to-measurement transition so warmup spikes don't pollute the reported peaks.

### RTT

When `enable_rtt 1` is set, a delivered packet gets its source and destination swapped and goes back into the injection buffer at the destination router. The forward arrival time is recorded separately. The packet keeps its ID but gets flagged as a return packet, and its `previousNode` and `skippedUTurn` state reset for the return journey.

---

## Topologies

**WithUTurn / WithoutUTurn** — the "standard" topology. A 24x21 grid of LargeRouters arranged in 4 quadrants (top-left, top-right, bottom-left, bottom-right), separated by gaps at rows 10-11 and columns 13-14. UTurnRouters at the boundaries connect quadrants. Each pair of adjacent LargeRouters has a SmallRouter between them, and each SmallRouter connects to 2 Cores + 2 MCs. The WithoutUTurn variant removes the UTurnRouters and directly bridges the LRs across the gaps.

**UTurnWithExtraLinks** — same as WithUTurn but adds horizontal/vertical shortcut links between adjacent UTurnRouters. Gives packets more options at the boundaries.

**Mesh2D** — an 11x11 grid of LargeRouters with "transparent router shell" — routers have 0 processing cycles and links carry the hop cost. 76 MemoryControllers and 38 Cores are attached as leaf PEs. 7 routers have no PE (forwarding-only).

**Mesh2DLike** — the standard 4-quadrant structure but with mesh-like fill between SmallRouters.

**Mesh2DEx** — parameterized: `Mesh2DEx rows cols uturns 1`. Creates an (rows)x(cols) grid of Cores with `uturns` UTurnRouters between each adjacent pair. You can stack multiple `Mesh2DEx` lines for sweeping different sizes.

---

## Routing Algorithms

Eight algorithms. They all use the same `getNextHops()` interface — return a list of (neighbor, cost) pairs sorted best-first. They differ in what "cost" means and how contention is resolved. Full details: [Routing Algorithms](COMPARISON.md).

The table-based algorithms (all except Manhattan) run Dijkstra on an expanded state graph at startup. The state isn't just "which node" — it's `(currentNode, previousNode, skippedUTurn)`. This triple is needed because UTurnRouters create directional constraints: if you passed through a UTurnRouter without taking the U-turn, you've "skipped" it, and that limits your future options. The Dijkstra runs backward from each destination, so the resulting tables give you the shortest remaining cost from any state to any destination.

Manhattan routing skips all of this. It just computes |dx| + |dy| to the destination for each neighbor. No tables, no precomputation, O(degree) per hop.

---

## Traffic

Two patterns:
- **All-to-All** — every PE (Core + MC) sends to every other PE. Random dest per packet, avoiding self-sends.
- **Core-to-Memory** — only Cores are sources, only MCs are destinations.

Three injection modes:
- **Mode 0 (legacy):** `<cycles> <num> <denom>` — inject `num` packets per source every `denom` cycles.
- **Mode 1 (rate):** `<cycles> <rate>` — each cycle, pick `ceil(rate * numSources)` random sources to inject from.
- **Mode 2 (fixed total):** `<totalPackets> <rate>` — keep generating at the given rate until the target count is hit.

Seed is 42 for single runs, `42 + repeat_index` for multi-repeat.

---

## Trace Modes

**Mode 1:** single packet from `trace_src` to `trace_dst`. Prints the hop-by-hop path. Uses the first enabled algorithm and first enabled topology.

**Mode 2:** define flows in config.txt (one `srcX srcY dstX dstY` per line), each generating 1 packet/cycle for N cycles. Exports per-packet paths and a congestion log with every contention event — which packets competed, who got which link, who got dropped.

---

## Output

| File | When | What |
|------|------|------|
| `simulation_results_*.txt` | Always | Summary metrics + per-packet table |
| `simulation_log_*.json` | `viz_frames 1` | Per-cycle animation data |
| `*_heatmap.json` | `viz_heatmap 1` | Cumulative packet counts per link/node |
| `Generated_Topology_*.txt` | Always | The topology graph |
| `GeneratedTraffic_repeat*.txt` | Always | The traffic trace |
| `*_packet_paths.txt` | Trace mode 2 | Full paths per packet |
| `*_congestion_log.txt` | Trace mode 2 | Contention events |

When `num_repeats > 1`, the result file contains averaged metrics across all repeats. Each repeat uses a different seed. With OpenMP enabled, repeats run in parallel.

Details: [Output Logs](OUTPUT_LOGS.md).

---

## Code Layout

```
src/
  main.cpp                  CLI parsing, mode dispatch (trace vs normal vs legacy)
  ConfigParser.h/.cpp       Reads config.txt, validates, produces SimulationConfig
  AlgorithmFactory.h/.cpp   Maps "ShortestPathRouting" → constructor. 8 registered algorithms.
  SimulationRunner.h/.cpp   Glue: generate traffic, create Simulator, run, export.
                            Handles multi-repeat with OpenMP reduction for averaged metrics.
  Simulator.h/.cpp          The engine. Cycle stepping, packet advancement, resource management.
  SimulatorTypes.h          Shared types: PacketState, LinkState, RouterState, CongestionEvent.
  PacketScheduler.h/.cpp    Packet-to-link assignment solvers: Global Optimal (brute-force),
                            Greedy Backtrack, Desirable + Emergency Eviction.
  TrafficLoader.h/.cpp      Loads traffic from ID files, coordinate files, and inline flow defs.
  SimulationReporter.h/.cpp Formats metrics, writes JSON logs, exports heatmap data,
                            packet path traces, and congestion logs.
  Graph.h/.cpp              Owns nodes + links. Loads topology files. Coordinate index for O(1) lookup.
  RoutingAlgorithm.h/.cpp   All 8 algorithms. Dijkstra builds expanded-state routing tables.
                            Manhattan just does geometry. Lifetime/Age add packet age to costs.
  TrafficGenerator.h/.cpp   3 injection modes. Generates traffic files with packet lists.
  TopologyGenerator.h/.cpp  Builds the 4-quadrant topology, 2D mesh, and Mesh2DEx.
  TopologyHelpers.h/.cpp    Filename conventions, topology loading, scenario naming.
  Packet.h/.cpp             ID, source, dest, generation time, RTT fields, status enum.
  Component.h               Component → Node base classes. Adjacency list per node.
  Router.h/.cpp             LargeRouter (multi-cycle), SmallRouter (zero-cycle), UTurnRouter.
  ProcessingElement.h/.cpp  Core, MemoryController, UB (faulty placeholder), Dummy.
  Link.h/.cpp               Directed link. Source, dest, cycle cost, packet counter.
  Logger.h                  Singleton with DEBUG/INFO/WARN/ERROR levels.

visualization/
  visualize.py              Frame-by-frame PNGs from JSON logs
  visualize2.py             Static topology images
  visualize_heatmap.py      Heatmap rendering from JSON counts

process_scenarios.py        Parses result files, generates comparison line plots
entrypoint.py               Docker pipeline: build → simulate → visualize → plot
```
