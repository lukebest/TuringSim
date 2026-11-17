# CONTEXT — NoC Simulator (code-verified description)

> **Status:** Verified against the source on 2026-08-21. This document describes the simulator **as it actually builds and runs today**. The README.md and docs/*.md describe a previous generation of the simulator and are largely stale — see [Documentation status](#documentation-status).

---

## 1. What this simulator is

A cycle-accurate, **bufferless, deflection-based** Network-on-Chip (NoC) simulator. Packets hop one node per cycle; contention is resolved by assigning each packet an output direction, and a packet that doesn't get its cheapest direction counts a **deflection** (the congestion metric). Nothing is ever dropped — the engine asserts that a valid assignment always exists.

The simulator's job is to evaluate combinations of:

| Axis | Choices (all config-driven) |
|---|---|
| **Graph** | `Graph` (file), `Mesh`, `Torus`, `TileGraph` |
| **Protocol** | `RequestProtocol`, `ReqRepProtocol`, `CHIProtocol` |
| **Routing algorithm** | `DijkstraRouting` (+ 4 weight-propagation variants), `BestEffortXYRouting` |
| **Arbiter** | `MinimumAverageArbiter`, `DirectionalArbiter` |
| **Traffic generator** | 9 generators (synthetic benchmarks + rate-based patterns) |

`main` runs the full **cartesian product** of all enabled choices, with OpenMP-parallel repeats (seed `42 + repeat`).

---

## 2. Documentation status

- `README.md` and `docs/*.md` describe an **older generation**: 8 routing algorithms (ShortestPath, GreedyManhattan, …), PacketScheduler solvers (Global Optimal / Greedy Backtrack / Desirable+Eviction), 6 topology config keys (`WithUTurnRouters`, `Mesh2DEx`, …), `enable_rtt`, warmup/cooldown, trace modes, and `simulation_results_*.txt` output. **None of that exists in the compiled code.**
- That old code survives only in `src/legacy_topology/` and is **not compiled** (commented out of `CMakeLists.txt`). `include/PacketScheduler.h` is a stale header with no `.cpp`; `src/protocols/RTTProtocol.cpp` is dead (header commented out, excluded from the build, not registered in config).
- Files the docs reference that **no longer exist**: `AlgorithmFactory`, `TrafficGenerator`, `TrafficLoader`, `SimulationReporter`, `SimulationRunner`, `Logger`, `Dockerfile`, `docker-compose.yml`, `entrypoint.py`, `process_scenarios.py`, `config.txt.example`.
- `tests/` targets the legacy API (`ConfigParser::parse`, `AlgorithmFactory`, `Graph::loadFromFile`, …) — it **cannot compile** against the current tree (`BUILD_TESTS=ON` is broken).
- Still accurate in the docs: seed `42 + repeat`, OpenMP parallel repeats, the idea of backward-Dijkstra routing tables, and the 4-quadrant topology description — but only as pre-generated `data/` files, not as generated code.

---

## 3. Repository layout

```
include/                     Headers (public interfaces)
  ConfigParser.h             SimulationConfig: creator lists + numRepeats
  Simulator.h                The engine
  Packet.h                   Packet struct
  Metrics.h                  Metrics accumulation + statistics_/heatmap_ writers
  Utils.h                    ASSERT macro, Direction/NodeType enums, PropagationInfo
  graphs/                    Graph.h, Mesh.h, Torus.h, TileGraph.h
  protocols/                 Protocol.h, RequestProtocol.h, ReqRepProtocol.h, CHIProtocol.h, RTTProtocol.h (dead)
  routingAlgorithms/         RoutingAlgorithm.h, DijkstraRouting.h, DijkstraRoutingUpdateWeights.h,
                             DijkstraRoutingPropagateDeflectionValues.h, DijkstraRoutingPropagateQueueSize.h,
                             DijkstraRoutingThresholdPropagation.h, BestEffortXYRouting.h
  arbiters/                  Arbiter.h, MinimumAverageArbiter.h, DirectionalArbiter.h
  generators/                Generator.h + allToAll/ and coreToMc/ concrete generators
src/                         Implementations (mirrors include/)
  main.cpp                   Entry point: cartesian-product driver
  ConfigParser.cpp           config.txt parsing + creator registration
  Simulator.cpp              The cycle loop
  Utils.cpp
  legacy_topology/           DEAD CODE (old design; not compiled)
data/                        Pre-generated graph files (HeadLine/NodeLine/EdgeLine format)
scripts/                     run_locally.py, aggregate_sweep.py, compile*.sh, run_sweep_and_csv.sh
visualization/               plot_animations.py, plot_heatmaps.py, plot_statistics.py (marimo notebooks)
experiments/                 reqrep_sweep/ example sweep
verify/                      verify_xy.cpp (external XY-optimality checker)
plans/                       assumptions.txt (RTT design notes), todo.txt (original goals)
tests/                       STALE — targets the legacy API, won't compile
tests/fabric/                fabric / multi-ring tests (build/fabric_tests)
```

---

## 4. Building and running

**Prerequisites:** C++17 compiler (GCC 7+/Clang 5+/MSVC), CMake ≥ 3.14. OpenMP optional (enables parallel repeats). No third-party C++ libraries.

```bash
# Native build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Run — --results-dir is REQUIRED (the binary throws without it)
./build/simulator --results-dir output/results-0        # Linux
build\Release\simulator.exe --results-dir output\results-0   # Windows/MSVC
```

- `config.txt` is read from the **current working directory** (hardcoded — not a CLI flag) and copied into the results directory.
- The only supported CLI flag is `--results-dir` (docs' `--outputDir`, `--verbose`, `--topology-only`, `--numCycles`, … do not exist).
- There is no Dockerfile — the docs' Docker flow is obsolete.
- `BUILD_TESTS` is OFF by default and currently broken anyway.

**Example `config.txt`** (the repo default):

```
RequestProtocol
Mesh 16 16
DijkstraRouting
MinimumAverageArbiter
numRepeats 1
TornadoGenerator 3000 0.3
BitReversalGenerator 3000 0.3
CoreToMcPermutationGenerator 3000 0.3
```

---

## 5. Configuration reference (accurate)

One key per line; `#` comments and blank lines ignored; order irrelevant; **any unknown token throws** `"Invalid config line"`. Keys **accumulate** — listing several protocols/algorithms/arbiters/generators/graphs runs every combination of them.

### Protocols (each enabled protocol runs the whole product)

| Key | Meaning |
|---|---|
| `RequestProtocol` | Single network; every packet delivered once, no reply |
| `ReqRepProtocol <nSims> <simReadReq> <simReadRep> <simWriteReq> <simWriteRep>` | nSims networks; 4 ints map each packet type to a simulator index |
| `CHIProtocol` | 3 networks: REQ / DAT / RSP channels |

### Graphs

| Key | Meaning |
|---|---|
| `Graph <file>` | Load `data/<file>` in the HeadLine/NodeLine/EdgeLine format |
| `TileGraph <file> <n> <m>` | Replicate `data/<file>` in an n×m tiling, boundaries stitched |
| `Mesh <X> <Y>` | X×Y grid (constructor args are counts, coords 0..X-1 / 0..Y-1) |
| `Torus <X> <Y>` | Mesh + wrap-around links on axes with ≥ 2 nodes |

### Routing algorithms

| Key | Meaning |
|---|---|
| `DijkstraRouting` | Static shortest-hop tables (see §6.4) |
| `BestEffortXYRouting [XY\|YX]` | Dimension-ordered routing, no tables (default XY) |
| `DijkstraRoutingPropagateQueueSize <maxDepth>` | Dijkstra + flooded injection-queue sizes as dynamic costs |
| `DijkstraRoutingPropagateDeflectionValues <maxDepth>` | Dijkstra + flooded deflection counts as dynamic costs |
| `DijkstraRoutingThresholdPropagation <t1> <t2> ...` | Dijkstra + threshold-bucket weight doubling/halving |

### Arbiters

| Key | Meaning |
|---|---|
| `MinimumAverageArbiter` | Precomputed assignment families, min sum of preference costs |
| `DirectionalArbiter <order>` | Exhaustive min-sum search, order string ranked against reference `"ESWN"` |

### Generators (all take the seed `42 + repeat`)

| Key | Parameters | Traffic produced |
|---|---|---|
| `AllToAllReadProbabilityGenerator` | `packets rate rProb` | Any PE → random other PE; Read with prob `rProb`, else Write |
| `PermutationGenerator` | `packets rate` | Cyclic permutation over all PEs; Read only |
| `BitReversalGenerator` | `packets rate` | Bit-reversed-address destinations; mesh/torus only; Read |
| `TornadoGenerator` | `packets rate` | Half-shift along both axes; mesh/torus only; Read |
| `TransposeGenerator` | `packets rate` | (x,y) → (y,x); square mesh/torus only; Read |
| `RateWithFixedCyclesGenerator` | `cycles rate` | Cores → random MC for a fixed number of cycles; Read |
| `RateWithFixedPacketsGenerator` | `packets rate` | Cores → random MC until the packet count is reached; Read |
| `RateWithFixedPacketsReadProbabilityGenerator` | `packets rate rProb` | As above, Read with prob `rProb` else Write |
| `CoreToMcPermutationGenerator` | `packets rate` | Each core alternates between its two paired MCs; Read |

### Repeats

| Key | Meaning |
|---|---|
| `numRepeats <n>` | Repeats per combination, seeds 42..42+n-1. **Default is 0 — nothing runs if you don't set it.** |

---

## 6. Architecture

### 6.1 Execution flow (`src/main.cpp`)

```
parse --results-dir (required)
read config.txt → SimulationConfig (5 creator lists + numRepeats)
copy config.txt → results dir
for graph in graphCreators:
    graph->writeToFile(resultsDir)          # graph copy, named by graph name
    omp parallel for collapse(5) over:
        protocol × routingAlgorithm × arbiter × generator × repeat:
            generator = generatorCreator(*g, 42 + repeat)
            protocol  = protocolCreator(g, algoCreator, arbCreator, *generator, repeat, resultsDir)
            protocol->run()
            protocol->writeMetrics()
```

Each combination gets fresh algorithm/arbiter/protocol instances. Note: `DijkstraRouting` precomputes its tables in its constructor, so table precomputation is paid **once per combination**, not once per run.

### 6.2 Graph model (`include/graphs/`, `include/Utils.h`)

A graph is `n` nodes on an integer grid (`maxX` × `maxY` bounds), each with an `adjacencyList[node][dir]` for the 4 directions `East, North, West, South` (`-1` = no link).

**File format** (`Graph <file>`, files in `data/`):

```
HeadLine <n> <maxX> <maxY>
NodeLine <id> <x> <y> <type>
EdgeLine <srcId> <East|North|West|South> <dstId>
```

Node types (from `Utils.h`): `LargeRouter`, `LargeRouterLeft`, `LargeRouterRight`, `Core`, `MemoryController`, `SmallRouter`, `UTurnRouter`, `UB`, `Dummy`, `MeshCore`, `MeshMC`.

- `cores` = `Core`/`MeshCore`; `memoryControllers` = `MemoryController`/`MeshMC`. **These two lists are the only legal packet destinations** (routing tables only cover them).
- `canUTurn(node)` is true only for `UTurnRouter`, `MeshCore`, `MeshMC`.
- `Graph::getName()` strips the path at the last `/` — on Windows, backslash paths are not stripped (the full path would land in the name).
- **Axis quirk:** in `Mesh`/`Torus`, `East`/`West` links run along the **y** axis and `North`/`South` along the **x** axis (`getId = y * width + x`).

**Built-in graphs:**

- `Mesh(X, Y)` — X×Y nodes; node type = `MeshCore` if `(x-y) % 3 == 1`, else `MeshMC` (so `Mesh 16 16` = 256 nodes, 85 MeshCore / 171 MeshMC).
- `Torus(X, Y)` — mesh + wrap links on every axis with ≥ 2 nodes; sets `wrapsAroundX/Y`.
- `TileGraph(file, n, m)` — loads a base graph, replicates it n×m with boundary stitching; throws `"Can't tile graph"` if opposite boundary node counts differ.
- `data/` ships pre-generated graphs: `Mesh4x4` … `Mesh16x16`, `WithUTurnRouters` (440 nodes, 24×21, 4 quadrants — the "legacy" topology in the new format), `WithUTurnRoutersLegacy`, `WithUTurnRoutersSplitRouters`, `3x2WithUTurnRouters`.

### 6.3 The engine (`include/Simulator.h`, `src/Simulator.cpp`)

**Packet** = `{destination, previousDirection, source}` — a plain struct; the packet ID is its index into parallel vectors (`packets`, `currentNode`, `generationCycle`, `injectionCycle`, `deliveryCycle`, `deflections`). There is no lifecycle state machine and no drop path.

All active cycle and timestamp fields use `utils::Cycle` (`std::int64_t`), including Simulator timestamps/current cycle, protocol clocks, generator schedule indices, and cycle/latency metrics. Packet, node, and operation IDs remain `int`.

**Per-node state:** `entering[node]` (packets that arrived this cycle — invariant: no two share an entry direction), `exiting[node]` (swap buffer used during routing), `injectionQueue[node]` + FIFO index, `deflectionsAtNode[node]`.

**`step()` — one cycle, four phases:**

1. **Deliver.** Any active packet whose `currentNode == destination` is delivered: `deliveryCycle = currentCycle + 1`, removed from `entering`, recorded in `deliveredLastCycle`, erased from `activePackets`.
2. **Inject.** For each node with a non-empty injection queue: while `canInject(node)` (i.e. `entering[node].size() < #validNeighbors`), pick a direction not yet used as an entry direction by packets already in `entering` — preferring a *broken* direction (one with no neighbor) if available — assign it as the new packet's `previousDirection`, and move it into `entering`. So at most one packet per direction per node, and injection stalls when the node is full.
3. **Propagate weights.** `algo.clear()`, then for **every node**: `algo.updateWeights(node, {injectionQueueSize, deflectionValue})` — this is the hook the dynamic weight-propagation algorithms use. Then `currentCycle++`.
4. **Route.** For each node with packets: swap `entering` → `exiting`; then the **arbiter** assigns one output direction per packet; each packet records a deflection if its chosen direction wasn't its minimum-cost option; the packet moves to `adjacencyList[node][chosenDir]` and enters the neighbor's `entering`.

**Invariants (ASSERT-enforced, i.e. abort):** packets at a node never exceed the number of free directions; no two packets share an entry direction; `exiting` is empty before the swap. Consequences: contention is modeled purely as *direction* contention, there are no buffers beyond the per-node injection queues, and **no packet is ever lost** (protocols assert generation == delivery at the end).

### 6.4 Routing algorithms (`include/routingAlgorithms/`)

Base interface (`RoutingAlgorithm`):

- `std::array<int,4> getPreferences(const Packet&, int node)` — cost per output direction (`utils::INF = 1e9` = illegal/missing).
- `void updateWeights(int node, utils::PropagationInfo)` — called for every node every cycle (§6.3 phase 3); `PropagationInfo = {injectionQueueSize, deflectionValue}`.
- `void clear()` — called once per cycle before the `updateWeights` loop.

**`DijkstraRouting`** — tables `distance[dest][node][entryDir]` = remaining hops from `node` to `dest` given the packet entered through `entryDir`. Built by **backward Dijkstra from each destination** (destinations = `cores ∪ memoryControllers` only), with a **flat hop cost of 1** (there are no link/node cycle costs anywhere in the current code). Movement legality `isValidMovement(node, enter, exit)`: a U-turn (`enter == exit`) is allowed only if `g.canUTurn(node)`; additionally `LargeRouterLeft` nodes only allow N/S entries to exit back the way they came, and `LargeRouterRight` the same for E/W entries. The build assumes an **undirected** graph. `getPreferences` returns `distance[dest][neighbor][opposite(dir)]` per direction. (A second all-pairs table `pureDistance` is built but unused by routing — only `verify/verify_xy.cpp` reads it.)

**`BestEffortXYRouting`** — tableless dimension-ordered routing (order `XY` or `YX`). Computes per-axis productive directions from coordinates (wrap-aware on torus); costs: `0` preferred, `1` other legal, `INF` illegal. If the preferred direction would be a U-turn at a node where `!canUTurn(node)`, it switches to the other dimension.

**`DijkstraRoutingUpdateWeights`** — Dijkstra tables + a `weights[node][dir]` layer of dynamic extra costs, propagated outward by a DFS that decays the value `÷3` per hop up to `maxDepth` (skipping the reverse of the entry direction). `getPreferences` = base cost + weight (capped at `INF`); `clear()` zeroes the weights.

**`DijkstraRoutingPropagateDeflectionValues(maxDepth)`** (header-only) — floods each node's per-cycle deflection count (`deflectionsAtNode`) outward.

**`DijkstraRoutingPropagateQueueSize(maxDepth)`** (header-only) — floods each node's pending injection-queue size outward.

**`DijkstraRoutingThresholdPropagation(thresholds)`** (header-only) — buckets the injection-queue size via `upper_bound` over the threshold list; on a bucket **rise** doubles the affected weights (while `w*2 < 2000`), on a **fall** halves them. Asserts the bucket index never jumps more than 1 between cycles. Quirk: `clear()` is a debug dump (stderr every 10000th call) and does **not** reset weights.

### 6.5 Arbiters (`include/arbiters/`)

Base interface: `std::vector<int> arbitrate(packetStorage, indices, node)` returns one output direction per packet, aligned with `indices`.

**`DirectionalArbiter(order)`** — parses the order string against the reference `"ESWN"`; sorts packets by entry-port rank (`order[(previousDirection+2)%4]`); per packet builds options `(optionCost, prefValue, dir)` sorted lexicographically; then an **exhaustive recursive search over all packet→direction assignments** minimizing the **sum of option costs** (preference values are only intra-packet tiebreakers); keeps the first minimum. Asserts a complete assignment exists.

**`MinimumAverageArbiter`** — precomputes assignment families: all 24 permutations, the 9 derangements (no packet exits its entry port), all-forward, and all-U-turn, sorted U-turn-heavy first. Picks the family by node type: full permutations for `MeshCore`/`MeshMC` or exactly 3 packets; `{forward, U-turn}` if `g.canUTurn(node)`; otherwise derangements only. Evaluates each member by summing `options[i][exitIdx]`, skipping `INF`, picks the minimum. Asserts no two packets share an entry port and that a solution exists.

Neither arbiter has a drop concept — this is where the docs' "Global Optimal / Greedy Backtrack / Desirable+Eviction" description breaks down. Both are exact per-router minimizers of preference-cost sums.

### 6.6 Protocols (`include/protocols/`)

Protocols are the experiment drivers: each owns one or more `Simulator`s and pumps the generator's schedule into them. Base virtuals: `getName()`, `run()`, `writeMetrics()` (defaults abort).

- **`RequestProtocol`** — 1 simulator, 1 network. Every generator entry becomes a plain request (the Read/Write label is **ignored**). `run()` loops `step()` until `currentCycle >= generationLimit && pureDelivered == pureGenerated`, asserting no drops. Name: `RequestProtocol_<graph>_<algo>_<arb>_<gen>_Repeat<r>`.
- **`ReqRepProtocol(nSims, targetSim[4])`** — `nSims` simulators; `targetSim` maps packet types (`READ_REQ/READ_REP/WRITE_REQ/WRITE_REP`) to simulator indices; chains `READ_REQ→READ_REP`, `WRITE_REQ→WRITE_REP`. A REQ delivery spawns the REP **with source/destination swapped** into the target simulator; a REP delivery is terminal. Compound packet IDs: `nSims*simPid + simId`; latencies are summed across legs; heatmap layers = `nSims`.
- **`CHIProtocol`** — 3 simulators, one per channel (`REQ`, `DAT`, `RSP`). Read: `MEM_READ_REQ` (REQ) → `MEM_READ_RSP` (DAT) → terminal. Write: `MEM_WRITE_REQ` (REQ) → `MEM_WRITE_BID` (RSP) → `MEM_WRITE_DAT` (DAT) → terminal. Replies spawn with swapped endpoints. Latency = 2 legs (read) or 3 legs (write). Final assert: `REQ.generatedPackets == DAT.deliveredPacketsCount`. PID encoding `3*pid + {0,1,2}`.
- **`RTTProtocol`** — **dead code, do not use**: header fully commented out, `.cpp` excluded from the build, no config token. (`plans/assumptions.txt` documents intended RTT semantics that were never realized.)

### 6.7 Generators (`include/generators/`)

Base `Generator` is concrete; its entire output is a schedule table `toGenerateAtCycle[cycle]` of `(destination, source, RequestType)` triples, plus `generationLimit` and `totalGeneratedPackets`. Concrete generators fill the table in their constructor. Injection semantics: each source independently draws **Bernoulli(rate) per cycle** — the per-cycle packet count is binomial, not a fixed `ceil(rate × numSources)` (the docs' description is wrong). Fixed-packet generators stop exactly at the target count.

Pattern classes:

- **All-to-all:** `AllToAllReadProbabilityGenerator` (random dest ≠ src over cores∪MCs), `PermutationGenerator` (cyclic permutation, Read only), plus the synthetic benchmarks `BitReversalGenerator`, `TornadoGenerator`, `TransposeGenerator` (these three assert mesh/torus graphs).
- **Core→MC:** `RateWithFixedCyclesGenerator`, `RateWithFixedPacketsGenerator`, `RateWithFixedPacketsReadProbabilityGenerator`, `CoreToMcPermutationGenerator` (each core alternates between two paired MCs; requires ≥ 2×#cores MCs).

Only the `*ReadProbability*` generators emit `Write` requests; every other generator is Read-only. `RequestProtocol` ignores the type anyway; `ReqRepProtocol`/`CHIProtocol` use it to pick the message chain.

### 6.8 Metrics and outputs (`include/Metrics.h`)

Per combination, files are written into the results directory, named by the protocol's `getName()`:

| File | Contents |
|---|---|
| `statistics_<name>` | `totalCycles`, `totalPackets`, `deliveredPackets`, average/min/max **network latency**, average/min/max **packet latency**, **Jain fairness** (over per-source average and max packet latency), average/min/max **injection delay**, average/min/max **deflections**, average/max **channel load** |
| `heatmap_<name>` | `Value nodeUsage` (node id + count), `Value edgeUsage<layer>` (u v usage/totalCycles), `Value packetLatencyPerSource` (node id + avg latency) |
| `animation_<name>` | Per cycle in window [0,100] by default: one line per active packet `pid source dest 0 currentNode`, `!!!` as cycle separator |
| `<graphName>` | Copy of the graph in HeadLine/NodeLine/EdgeLine format |
| `config.txt` | Copy of the config |

Definitions: **network latency** = delivery − injection; **packet latency** = delivery − generation; **injection delay** = injection − generation; **deflections** = number of hops a packet took a non-minimum-cost direction; **channel load** = fraction of cycles a directed link carried a packet. Averages divide by `totalPackets` (safe only because protocols assert zero drops). There is no throughput metric and no per-packet output table (both exist only in the docs).

Python tooling (requires Python ≥ 3.12; deps in `pyproject.toml`: marimo, matplotlib, networkx, numpy, plotly, tqdm): `visualization/plot_statistics.py`, `plot_heatmaps.py`, `plot_animations.py` are marimo notebooks; `scripts/aggregate_sweep.py` aggregates `statistics_*` files into CSV; `scripts/run_locally.py` drives build+run locally.

---

## 7. How to extend the simulator

The pattern for every axis is identical — write the class, then register it in two places:

1. **Class:** put the header in the matching `include/<axis>/` directory (implementation in `src/<axis>/` if it needs a `.cpp`; header-only classes need no CMake change since `ConfigParser.cpp` includes them).
2. **Config registration:** add an `else if (token == "MyThing")` branch in `src/ConfigParser.cpp` pushing a creator lambda onto the right list.
3. **CMake:** add the `.cpp` (if any) to `SIMULATOR_SOURCES` in `CMakeLists.txt`.

Interfaces to implement:

- **Routing algorithm:** `getPreferences` (required), optionally `updateWeights`/`clear` (defaults abort — implement them even as no-ops).
- **Arbiter:** `arbitrate(packets, indices, node)` → one direction per packet.
- **Protocol:** `getName()`, `run()`, `writeMetrics()`; drive `Simulator::generatePacket(dest, src)` + `step()`, read `deliveredLastCycle`.
- **Generator:** fill `toGenerateAtCycle` via `loadPacket(dest, src, type, cycle)` in the constructor; override `getName()`.
- **Graph:** subclass `Graph`, build `adjacencyList` via `addNode`/`addDirectedLink`.

---

## 8. Gotchas and invariants

- **Errors abort.** The `ASSERT` macro (`include/Utils.h`) prints and calls `std::abort()` — not exceptions. Unknown config tokens are the one exception path (`throw std::runtime_error`).
- **`numRepeats` defaults to 0** — forget it and nothing runs.
- **Dijkstra tables are only built for destinations that are `Core`/`MeshCore`/`MemoryController`/`MeshMC`** — sending packets to any other node type will never deliver.
- **DijkstraRouting assumes an undirected graph** (one-direction links in hand-made graphs would break it).
- **Per-combination cost:** algorithm instances (and Dijkstra precomputation) are constructed per (graph × protocol × algo × arb × generator × repeat) combination, and `updateWeights` is invoked for every node every cycle — propagation variants with large `maxDepth` can dominate runtime.
- **No packet loss is modeled.** Simulator asserts feasibility of every arbitration; protocols assert generation == delivery.
- **Direction/axis quirks:** `opposite(dir) = (dir+2)%4` (E↔W, N↔S); in `Mesh`/`Torus`, East/West run along the **y** axis and North/South along the **x** axis; `DirectionalArbiter` ranks entry ports against the reference order `"ESWN"`.
- **`Graph::getName()` strips only `/`** — a Windows backslash path would leak the full path into output filenames.
- **`DijkstraRoutingThresholdPropagation::clear()` does not reset weights** (it's a debug dump).
- **Legacy traps:** `src/legacy_topology/` and `include/PacketScheduler.h` will not compile (missing `Traffic.h`, `SimulatorTypes.h`, old `Graph` API). `tests/` will not compile. Do not "fix" them unless restoring the old design is the actual goal.
- **Animation window** is cycles [0,100] by default (`Metrics::animationBeginning/End`) and is not config-driven.

## 9. Composable fabric layer and multi-ring (DV200) topology

Added alongside the engine above; nothing in sections 1-8 changed. Full
description: `docs/DV200_IMPLEMENTATION.md`.

- `include/fabric/`: topology-independent node interface. `SimKernel`
  (multi-clock + events, two-phase evaluate/commit), `Transaction`
  (CHI-style REQ/RSP/SNP/DAT), `NocPort` (credit send / sink delivery),
  `CycleEndpoint` (cycle-accurate nodes) and `TlmEndpoint` (transaction-level
  nodes), `Fabric`. Node models include only these headers.
- `include/graphs/ring/`: multi-ring topology at the same level as Mesh/Torus:
  ESL loaders (`manyring.csv`, `Network_parameter*.csv`, `port_*.toml`,
  `system.cfg`), routing (0/1/2-hop), and a separate ring timing engine
  (cross stations, NIs, ring bridges, device bridges, 3DIO links) with the
  i-tag / e-tag / L1-L2 swap / cbusy / leaf-tag / flow-control mechanisms in
  `policies/`. It does not use `Simulator`, `Arbiter` or `RoutingAlgorithm`.
- `include/graphs/GraphFabric.h`: the same `Fabric` interface over the
  existing engine (one `Simulator` per channel), so traffic written against
  `fabric/` runs on Mesh/Torus/TileGraph/Graph too.
- Config: `MultiRing <system.cfg>` (topology) and `FabricProtocol key=value...`
  (traffic; grid topologies also need `NoOpGenerator`). Example:
  `experiments/dv200/config.txt`; DV200 data: `data/dv200/`.
- Tests: `build/fabric_tests` (`tests/fabric/`, no external dependencies,
  option `BUILD_FABRIC_TESTS`, ON by default).
