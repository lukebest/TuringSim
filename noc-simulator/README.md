# NoC Simulator

Cycle-accurate, bufferless, deflection-routed Network-on-Chip simulator. C++17.

## Build

C++17 compiler, CMake ≥ 3.14. OpenMP optional.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Run

```bash
./build/simulator --config <file> --data <dir> --results-dir <dir>
```

| Flag | Meaning |
|------|---------|
| `--config <file>` | Simulation config. Required. |
| `--data <dir>` | Base folder for relative paths in the config (`Graph`, `TileGraph`, `TraceProtocol`). Required. |
| `--results-dir <dir>` | Output folder. Required; must exist. |

Absolute paths in the config are used as is. A missing referenced file is an error at startup.

Scripts (Linux, from any folder):

| Script | Does |
|--------|------|
| `scripts/compile.sh [Release\|Debug] [build-dir]` | Builds the simulator |
| `scripts/run_locally.py [--config F] [--data D] [--results-dir R]` | Runs it. Defaults: `./config.txt`, `./data`, next free `./output/results-N`. Creates the results folder. |
| `scripts/compile_and_run.sh [args]` | Both; arguments go to `run_locally.py` |

## Configuration

One token per line. Lines starting with `#` are ignored. Every line adds an option; the
simulator runs every protocol × routing × arbiter × generator × repeat, for
each graph.

| Category | Tokens |
|----------|--------|
| Protocols | `RequestProtocol` · `ReqRepProtocol <nSims> <t0> <t1> <t2> <t3>` · `CHIProtocol` · `TraceProtocol <dagFile>` · `CollectiveProtocol <file> <addCycles>` (transactions `id, opid, nodes, flit, tags, dependencies`: `send a b` is a packet from `a` to `b`; `add n` takes `addCycles` at `n`, one at a time per node, or no time with 0; use with `NoOpGenerator`) · `FabricProtocol key=value...` |
| Graphs | `Mesh <X> <Y>` · `Torus <X> <Y>` · `Graph <file>` · `TileGraph <file> <n> <m>` · `MultiRing <system.cfg>` |
| Routing | `DijkstraRouting` · `BestEffortXYRouting [XY\|YX]` · `DijkstraRoutingPropagateQueueSize <maxDepth>` · `DijkstraRoutingPropagateDeflectionValues <maxDepth>` · `DijkstraRoutingThresholdPropagation <ints...>` |
| Arbiters | `MinimumAverageArbiter` · `DirectionalArbiter <order>` |
| Generators (core→MC) | `RateWithFixedCyclesGenerator <cycles> <rate>` · `RateWithFixedPacketsGenerator <packets> <rate>` · `RateWithFixedPacketsReadProbabilityGenerator <packets> <rate> <readProb>` · `CoreToMcPermutationGenerator <packets> <rate>` |
| Generators (all-to-all) | `AllToAllReadProbabilityGenerator <packets> <rate> <readProb>` · `PermutationGenerator <packets> <rate>` · `TransposeGenerator <packets> <rate>` · `BitReversalGenerator <packets> <rate>` · `TornadoGenerator <packets> <rate>` |
| Generators (none) | `NoOpGenerator` (no traffic; use with `TraceProtocol`, `CollectiveProtocol`, or `FabricProtocol` on a grid) |
| Other | `numRepeats <k>` (default 0; seed = `42 + repeat`) · `ejectionLatency <n>` (cycles a packet takes to be delivered from the destination router; default 1; latency = hops + n) |

File paths (`Graph`, `TileGraph`, `TraceProtocol`) are relative to `--data`. Graph files use the `HeadLine`/`NodeLine`/`EdgeLine` format.

## Outputs

Per run, in the results directory:

| File | Content |
|------|---------|
| `config.txt` | Copy of the config |
| `<GraphName>` | Topology dump |
| `statistics_<runName>` | Cycles, packets, network/packet latency, injection delay, deflections, Jain fairness, channel load |
| `heatmap_<runName>` | Node usage, edge usage per layer, per-source packet latency |
| `trace_timing_<runName>` | `TraceProtocol` only: per op `uid type src dst fireCycle endCycle` |
| `trace_validation_<runName>` | `TraceProtocol` only: `status PASS\|FAIL`, op counts, violation counters, makespan |

## Layout

| Path | Content |
|------|---------|
| `include/`, `src/` | Engine: `Simulator`, `Graph`, `RoutingAlgorithm`, `Arbiter`, `Protocol`, `Generator`, `Metrics`. `fabric/` and `graphs/ring/` are the composable fabric and multi-ring topology |
| `data/` | Topology files. DV200 multi-ring inputs are in `data/dv200/` |
| `scripts/` | `compile.sh`, `compile_and_run.sh`, `run_locally.py`, `run_sweep_and_csv.sh`, `aggregate_sweep.py` |
| `experiments/` | `reqrep_sweep/` configs. `experiments/dv200/config.txt` is the multi-ring example |
| `tests/fabric/` | Fabric and multi-ring tests (`./build/fabric_tests`, on by default) |
| `docs/DV200_IMPLEMENTATION.md` | Fabric and multi-ring design |
| `visualization/` | marimo notebooks (`uv run marimo edit visualization/<file>.py`); `plot_multiring_topology.py` renders a `MultiRing` system to one interactive HTML (`dv200_topology.html`, top and bottom die views) |
