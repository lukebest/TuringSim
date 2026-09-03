# Configuration Reference

> **Navigation:** [README](../README.md) | [Main Page](MAINPAGE.md) | **Configuration** | [Routing Algorithms](COMPARISON.md) | [Output Logs](OUTPUT_LOGS.md) | [Visualization](VISUALIZATION.md)

The simulator reads `config.txt` from the working directory. Lines starting with `#` are comments. Blank lines are ignored. Order of keys doesn't matter, except that scenario lines must come at the end.

---

## Algorithms

Enable one or more routing algorithms. Each enabled algorithm runs independently on every scenario/topology combination. See [Routing Algorithms](COMPARISON.md) for how they differ.

| Key | Description |
|-----|-------------|
| `ShortestPathRouting 1` | Dijkstra shortest path, global optimal contention solver |
| `GreedyManhattanRouting 1` | Manhattan distance heuristic, no routing tables |
| `GreedyLifetimeRouting 1` | Minimizes age + remaining distance (fairness-oriented) |
| `GreedyAgeRouting 1` | Prioritizes oldest packets |
| `StaticShortestPathRouting 1` | Shortest path with desirable/emergency eviction |
| `StaticAgePriorityRouting 1` | Age-priority eviction |
| `DistanceToDestPriorityRouting 1` | Closest-to-destination gets priority |
| `GreedyBacktrackDistancePriorityRouting 1` | Backtracking with distance ordering |

Set value to `0` to disable. At least one algorithm must be enabled.

---

## Traffic

| Key | Values | Default | Description |
|-----|--------|---------|-------------|
| `traffic_pattern` | `0`, `1` | `0` | `0` = All-to-All (any Core/MC to any other). `1` = Core-to-Memory (Cores send to MemoryControllers only). |
| `injection_mode` | `0`, `1`, `2` | `0` | Controls how scenario lines are interpreted (see Scenarios section below). |
| `enable_rtt` | `0`, `1` | `0` | Round-trip mode: delivered packets are re-injected back to their source. |
| `num_repeats` | integer ≥ 1 | `1` | Run each scenario N times with different random traffic. Results are averaged. With OpenMP, repeats run in parallel. |

---

## Measurement Phases

| Key | Values | Default | Description |
|-----|--------|---------|-------------|
| `warmup_cycles` | integer ≥ 0 | `0` | Cycles of traffic at the start that are excluded from metrics. Lets the network fill up before measurement begins. |
| `cooldown_max_cycles` | integer ≥ 0 | `0` | After the measurement window, continue injecting traffic for up to this many cycles. Maintains realistic network pressure while measurement packets drain. `0` = no cooldown traffic (just wait for in-flight packets to finish). |

---

## Topology

Multiple topologies can be enabled at the same time. The simulator runs every enabled topology in sequence.

| Key | Values | Default | Description |
|-----|--------|---------|-------------|
| `WithUTurnRouters` | `0` / `1` | `1` | Hierarchical topology with UTurnRouter nodes |
| `WithoutUTurnRouters` | `0` / `1` | `0` | Same structure but without U-turn capability |
| `UTurnWithExtraLinks` | `0` / `1` | `0` | U-turn topology plus additional shortcut links |
| `Mesh2D` | `0` / `1` | `0` | Standard 2D mesh |
| `Mesh2DLike` | `0` / `1` | `0` | Mesh-like connectivity on hierarchical nodes |
| `Mesh2DEx` | `rows cols uturns 0/1` | — | Extended mesh. E.g. `Mesh2DEx 4 6 2 1` creates a 4×6 core grid with 2 U-turn routers between adjacent cores. Multiple `Mesh2DEx` lines are allowed for sweeping different sizes. |

---

## Trace Mode

Trace modes skip the normal scenario-driven simulation and instead run targeted packet injections for debugging routing behavior.

| Key | Values | Default | Description |
|-----|--------|---------|-------------|
| `trace_mode` | `0`, `1`, `2` | `0` | `0` = disabled (normal simulation). `1` = single packet trace. `2` = inline flow traffic. |
| `trace_src` | `<x> <y>` | — | Source coordinates for trace mode 1 |
| `trace_dst` | `<x> <y>` | — | Destination coordinates for trace mode 1 |

**Trace mode 1** injects one packet from `trace_src` to `trace_dst` and prints its hop-by-hop path. Only the first enabled algorithm and first enabled topology are used.

**Trace mode 2** takes a cycle count on the same line and flow definitions on subsequent lines:

```
trace_mode 2 100
1.0 2.0 3.0 4.0
0.5 0.5 2.5 2.5
```

Each flow line (`srcX srcY dstX dstY`) generates one packet per cycle for the specified number of cycles. The simulator exports per-packet path traces and a congestion log.

---

## Visualization

These flags control what data the simulator exports. The `viz_frames` and `viz_heatmap` flags affect the C++ simulator. The `viz_*_latency`, `viz_throughput`, and `viz_non_pref_hops` flags are read by `process_scenarios.py` when generating plots.

| Key | Default | Description |
|-----|---------|-------------|
| `viz_frames` | `0` | Write per-cycle JSON log for frame-by-frame animation |
| `viz_heatmap` | `0` | Write heatmap JSON with per-link/node packet counts |
| `viz_network_latency` | `0` | Plot average network latency vs. load |
| `viz_packet_latency` | `0` | Plot average packet latency vs. load |
| `viz_max_net_latency` | `0` | Plot max network latency vs. load |
| `viz_max_pkt_latency` | `0` | Plot max packet latency vs. load |
| `viz_throughput` | `0` | Plot throughput vs. load |
| `viz_non_pref_hops` | `0` | Plot non-preferred hops vs. load |

---

## Scenarios

Scenario lines go at the end of `config.txt`, after all other settings. Each line defines one simulation run. Multiple lines create a parameter sweep.

The line format depends on `injection_mode`:

| Mode | Line format | Example | What happens |
|------|-------------|---------|-------------|
| `0` (Legacy) | `<cycles> <numerator> <denominator>` | `100 1 2` | Inject 1 packet per source every 2 cycles, for 100 cycles |
| `1` (Rate) | `<cycles> <rate>` | `1000 0.5` | Each source injects with probability 0.5 per cycle, for 1000 cycles |
| `2` (Fixed) | `<totalPackets> <rate>` | `50000 0.6` | Generate until 50000 packets exist, at rate 0.6 per source per cycle |

**Rate in results:** The `rate=` shown in `simulation_results_*.txt` is the *actual* injection rate (packets/cycle/Core), not the configured value. Traffic generation uses `k = round(configured_rate × numSources)` packets per cycle, so the true rate is `k/numSources`. With few sources, rounding can make the actual rate slightly higher than configured (e.g. rate 0.2 with 24 cores → 5/24 ≈ 0.208).

A typical sweep for mode 2:

```
100000 0.01
100000 0.05
100000 0.10
100000 0.20
100000 0.40
100000 0.60
```

This runs six scenarios with increasing injection rate, all targeting 100k total packets. Combined with multiple algorithms and `num_repeats`, this produces the data needed for latency-vs-load comparison plots.
