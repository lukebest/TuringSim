# NoC Simulator

Cycle-accurate, bufferless, deflection-routed Network-on-Chip simulator. C++17.

## Build

C++17 compiler, CMake ≥ 3.14. OpenMP optional.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Run

From a folder with a `config.txt` and a `data/` folder (such as `noc-simulator/`):

```bash
scripts/compile_and_run.sh
```

Builds the simulator, runs it, and writes the results to the next free `./output/results-N`.

### In detail:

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
| `scripts/run_tests.py [--simulator S]` | Runs the tests (see [Tests](#tests)). Default simulator: `build/simulator`. |

## Configuration

One token per line. Lines starting with `#` are ignored. Every line adds an option; the
simulator runs every protocol × routing × arbiter × generator × repeat, for
each graph.

| Category | Tokens |
|----------|--------|
| Protocols | `RequestProtocol` · `ReqRepProtocol <nSims> <t0> <t1> <t2> <t3>` · `CHIProtocol` · `TraceProtocol <dagFile> [<mappingFile>]` · `CollectiveProtocol <file> <addCycles>` (transactions `id, opid, nodes, flit, tags, dependencies`, ids `0..n-1`: `send a b` is a packet from `a` to `b`; `add n` takes `addCycles` at `n`, one at a time per node, or no time with 0; use with `NoOpGenerator`) · `FabricProtocol key=value...` |
| Graphs | `Mesh <X> <Y>` · `StripedMesh <X> <Y>` · `Graph <file>` · `TileGraph <file> <n> <m>` · `MultiRing <system.cfg>` |
| Routing | `DijkstraRouting` · `BestEffortXYRouting [XY\|YX]` · `DijkstraRoutingPropagateQueueSize <maxDepth>` · `DijkstraRoutingPropagateDeflectionValues <maxDepth>` · `DijkstraRoutingThresholdPropagation <ints...>` |
| Arbiters | `MinimumAverageArbiter` · `DirectionalArbiter <order>` |
| Generators (core→MC) | `RateWithFixedCyclesGenerator <cycles> <rate>` · `RateWithFixedPacketsGenerator <packets> <rate>` · `RateWithFixedPacketsReadProbabilityGenerator <packets> <rate> <readProb>` · `CoreToMcPermutationGenerator <packets> <rate>` |
| Generators (all-to-all) | `AllToAllReadProbabilityGenerator <packets> <rate> <readProb>` · `PermutationGenerator <packets> <rate>` · `TransposeGenerator <packets> <rate>` · `BitReversalGenerator <packets> <rate>` · `TornadoGenerator <packets> <rate>` |
| Generators (none) | `NoOpGenerator` (no traffic; use with `TraceProtocol`, `CollectiveProtocol`, or `FabricProtocol` on a grid) |
| Other | `numRepeats <k>` (default 0; seed = `42 + repeat`) |

File paths (`Graph`, `TileGraph`, `TraceProtocol` and its optional mapping file, `CollectiveProtocol`) are relative to `--data`. `Graph`/`TileGraph` read topology files (see [Topology files](#topology-files)). `MultiRing` system files are paths as written.

## Topology files

One record per line, every field `key=value`; lines starting with `#` are ignored.

```
topology version=2 name=Wafer56
default node role=MeshCore
node id=0 x=0 y=0
node id=1 x=1 y=0 role=MeshMC
link from=0 to=1 direction=south
link from=1 to=0 direction=north
```

| Record | Meaning |
|--------|---------|
| `topology version=2 name=<name>` | First record. `name` names the graph in output files. |
| `default node <key>=<value>` | Default for one node parameter (one line per parameter). |
| `default link <key>=<value>` | Default for one link parameter (one line per parameter). |
| `node id=<id> x=<x> y=<y> [role=<role>] [ejectionLatency=<n>]` | A node; parameters override the defaults. Ids are `0..n-1`. |
| `link from=<id> to=<id> direction=<dir> [latency=<n>]` | One direction of a connection; `direction` (`east`, `north`, `west`, `south`) is the output port at `from`; parameters override the defaults. |

Node parameters: `role` (`MeshCore`, `MeshMC`, `Core`, `MemoryController`, `UTurnRouter`, `LargeRouter`, `LargeRouterLeft`, `LargeRouterRight`, `SmallRouter`, `UB`, `Dummy`) · `ejectionLatency` (cycles from a packet reaching this node, its destination, until it is delivered; default 1, 0 in `Mesh`/`StripedMesh`; latency = link latencies along the path + n).

Link parameters: `latency` (cycles to cross the link, at least 1; default 1). A link carries one packet per cycle; packets cross it in `latency` cycles. `TileGraph` gives the links between tiles the file's default.

The node count and grid size are derived from the nodes. In `Mesh`/`StripedMesh`, `east`/`west` run along y and `north`/`south` along x.

Convert files in the old `HeadLine`/`NodeLine`/`EdgeLine` format with `scripts/convert_topology.py OLD NEW`.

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
| `collective_timing_<runName>` | `CollectiveProtocol` only: per transaction `id op nodes fireCycle endCycle` |

When `TraceProtocol` receives a mapping file, its run name includes
`_Map<16 hex digits>` before the optional repeat suffix. This is the FNV-1a
64-bit fingerprint of the file's raw bytes, so different placements do not
overwrite each other's results even when their files share the same basename.
Names without a mapping file are unchanged. Identical mapping-file contents
share a fingerprint; use `numRepeats` for repeated simulations of the same setup.

## Tests

```bash
scripts/compile.sh
scripts/run_tests.py
```

Each folder in `tests/` holds a `config.txt` and, in `expected/`, the files the simulator must output for it. The script runs every config and fails on any difference.

## Layout

| Path | Content |
|------|---------|
| `include/`, `src/` | Engine: `Simulator`, `Graph`, `RoutingAlgorithm`, `Arbiter`, `Protocol`, `Generator`, `Metrics`. `fabric/` and `graphs/ring/` are the composable fabric and multi-ring topology |
| `data/` | Topology files. `data/tests/` holds the regression inputs; DV200 multi-ring inputs are in `data/dv200/` |
| `scripts/` | `compile.sh`, `compile_and_run.sh`, `run_locally.py`, `run_tests.py`, `aggregate_sweep.py`, `convert_topology.py` |
| `experiments/` | `experiments/dv200/config.txt` is the multi-ring example |
| `tests/` | Regression cases: `config.txt` and `expected/` outputs |
| `tests/fabric/` | Fabric and multi-ring tests (`./build/fabric_tests`, on by default) |
| `docs/DV200_IMPLEMENTATION.md` | Fabric and multi-ring design |
| `visualization/` | marimo notebooks (`uv run marimo edit visualization/<file>.py`); `plot_multiring_topology.py` renders a `MultiRing` system to one interactive HTML (`dv200_topology.html`, top and bottom die views) |
