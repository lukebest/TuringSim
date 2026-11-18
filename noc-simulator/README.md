# NoC Simulator

Cycle-accurate, bufferless, deflection-routed Network-on-Chip simulator. C++17.

## Build

C++17 compiler, CMake ≥ 3.14. OpenMP optional.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Run

Reads `config.txt` from the current directory. The results directory must exist.

```bash
./build/simulator --results-dir output/results-0
```

## Configuration

One token per line. Lines starting with `#` are ignored. Every line adds an option; the
simulator runs every protocol × routing × arbiter × generator × repeat, for
each graph.

| Category | Tokens |
|----------|--------|
| Protocols | `RequestProtocol` · `ReqRepProtocol <nSims> <t0> <t1> <t2> <t3>` · `CHIProtocol` · `TraceProtocol <dagFile>` (DAG path as given, not under `data/`) · `FabricProtocol key=value...` |
| Graphs | `Mesh <X> <Y>` · `Torus <X> <Y>` · `Graph <file>` · `TileGraph <file> <n> <m>` · `MultiRing <system.cfg>` |
| Routing | `DijkstraRouting` · `BestEffortXYRouting [XY\|YX]` · `DijkstraRoutingPropagateQueueSize <maxDepth>` · `DijkstraRoutingPropagateDeflectionValues <maxDepth>` · `DijkstraRoutingThresholdPropagation <ints...>` |
| Arbiters | `MinimumAverageArbiter` · `DirectionalArbiter <order>` |
| Generators (core→MC) | `RateWithFixedCyclesGenerator <cycles> <rate>` · `RateWithFixedPacketsGenerator <packets> <rate>` · `RateWithFixedPacketsReadProbabilityGenerator <packets> <rate> <readProb>` · `CoreToMcPermutationGenerator <packets> <rate>` |
| Generators (all-to-all) | `AllToAllReadProbabilityGenerator <packets> <rate> <readProb>` · `PermutationGenerator <packets> <rate>` · `TransposeGenerator <packets> <rate>` · `BitReversalGenerator <packets> <rate>` · `TornadoGenerator <packets> <rate>` |
| Generators (none) | `NoOpGenerator` (no traffic; use with `TraceProtocol`, and with `FabricProtocol` on a grid) |
| Other | `numRepeats <k>` (default 0; seed = `42 + repeat`) |

`Graph`/`TileGraph` read files from `data/` (`HeadLine`/`NodeLine`/`EdgeLine` format).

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
