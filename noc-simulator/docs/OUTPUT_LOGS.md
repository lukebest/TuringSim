# Output Logs Reference

> **Navigation:** [README](../README.md) | [Main Page](MAINPAGE.md) | [Configuration](CONFIG.md) | [Routing Algorithms](COMPARISON.md) | **Output Logs** | [Visualization](VISUALIZATION.md)

All output files are written to the working directory (or `--outputDir`). With Docker, they end up in `output/results-N/`.

---

## File Types

| File pattern | When created | Contents |
|-------------|-------------|----------|
| `simulation_results_*.txt` | Every run | Summary metrics + per-packet table |
| `simulation_log_*.json` | `viz_frames 1` | Per-cycle state for frame animation |
| `*_heatmap.json` | `viz_heatmap 1` | Packet counts per link and node |
| `Generated_Topology_*.txt` | Every run | Network topology definition |
| `GeneratedTraffic_repeat*.txt` | Every run | Traffic trace (packet list) |
| `*_packet_paths.txt` | Trace mode 2 | Per-packet hop-by-hop paths |
| `*_congestion_log.txt` | Trace mode 2 | Every contention event |

---

## 1. simulation_results_*.txt

The main results file. Filename encodes the algorithm, scenario parameters, traffic pattern, and topology:

```
simulation_results_shortest_path_cnt100000_rate0.05_C2M_WithoutUTurn.txt
                   ^^^^^^^^^^^^^^^  ^^^^^^^^ ^^^^^^^^ ^^^ ^^^^^^^^^^^^^
                   algorithm        packets  rate     pattern  topology
```

### Summary Metrics

The file header contains aggregate statistics. When `num_repeats > 1`, these are averaged across all repeats.

**Traffic line – rate:** The `rate=` value is the *actual* per-core injection rate (packets/cycle/Core) used in the simulator. It may differ from the rate configured in `config.txt` because traffic generation uses `k = round(configured_rate × numSources)` packets per cycle, so the true rate is `k/numSources` (e.g. configured 0.2 with 24 cores yields k=5, rate=5/24≈0.208).

| Metric | What it measures |
|--------|-----------------|
| **Total Cycles** | How many cycles the simulation ran (or timed out at) |
| **Total Packets** | Packets generated for this scenario |
| **Delivered Packets** | Packets that reached their destination |
| **Lost Packets** | Packets dropped due to congestion (no valid output link and no eviction target) |
| **Average Network Latency** | Mean cycles from *leaving the injection buffer* to *arriving at destination*. This is purely network transit time — excludes waiting at the source. |
| **Average Packet Latency** | Mean cycles from *generation* to *arrival*. Includes time waiting in the source queue and injection buffer. |
| **Average Baseline Latency** | Mean shortest-path latency assuming zero congestion. Computed via Dijkstra on the topology graph. Useful as a lower bound. |
| **Max Baseline Latency** | Longest shortest path across all packets. Sets the theoretical floor for max latency. |
| **Min/Max Network Latency** | Range of observed network latencies. |
| **Min/Max Packet Latency** | Range of observed end-to-end latencies. |
| **Throughput** | Packets per cycle per source (Core), counting only packets whose *whole lifetime* falls within the measurement window: both generation time and delivery time must lie in `[warmup, warmup+measurement)`. Formula: `completedInWindow / measurementCycles / numSources`. Higher is better. |
| **Max Pending Queue Size** | Largest backlog observed at any injection point (source queue + router injection buffer combined). Indicates worst-case buffering demand. |
| **Max Injection Delay** | Longest time any packet waited between generation and entering the network. High values indicate head-of-line blocking at the source. |
| **Total Non-Preferred Hops** | Count of times a packet took a suboptimal link because its preferred link was busy. A measure of how much congestion is distorting routes from their ideal paths. |
| **Max Injection Buffer Size** | Peak occupancy of any router's injection buffer. |

### Per-Packet Detail Table

Below the summary, the file may contain a table with one row per packet:

| Column | Meaning |
|--------|---------|
| **ID** | Packet identifier |
| **Source(x,y)** | Source node coordinates |
| **Dest(x,y)** | Destination node coordinates |
| **Gen** | Cycle when the packet was generated |
| **Inj** | Cycle when the packet left the injection buffer and entered the network |
| **Deliv** | Cycle when the packet arrived at its destination |
| **NetLat** | Network latency: `Deliv - Inj` |
| **PktLat** | Packet latency: `Deliv - Gen` |
| **InjDelay** | Injection delay: `Inj - Gen` (time spent waiting at the source) |
| **OptLat** | Shortest-path latency for this source-destination pair (zero-congestion baseline) |
| **NonPref** | Number of non-preferred hops this packet took |
| **FwdLat** | Forward trip latency (RTT mode only: latency of the outbound leg) |

---

## 2. simulation_log_*.json

One JSON object per line, one line per simulation cycle. Used by `visualize.py` to render frame-by-frame animations.

```json
{"cycle":42,"packets":[{"id":5,"src":12,"dst":34,"loc_type":"node","loc_id":45}],"links":[1,3,5],"nodes":[2,4,6]}
```

| Field | Content |
|-------|---------|
| `cycle` | Simulation cycle number |
| `packets` | Array of packets currently in the network |
| `packets[].id` | Packet ID |
| `packets[].src`, `dst` | Source and destination node IDs |
| `packets[].loc_type` | `"node"` (at a router or PE) or `"link"` (traversing a link) |
| `packets[].loc_id` | The node ID or link ID where the packet currently is |
| `links` | Link IDs that are busy this cycle |
| `nodes` | Node IDs (routers) that are busy this cycle |

**Warning:** These files grow fast — one line per cycle, with every in-flight packet listed. Keep simulations short when frame logging is enabled.

---

## 3. *_heatmap.json

Cumulative packet counts over the entire simulation. See [Visualization](VISUALIZATION.md) for rendering and interpretation.

```json
{
  "links": { "0": {"count": 1523, "src": 0, "dst": 1} },
  "nodes": { "0": {"count": 2145, "type": "LargeRouter", "x": 0.0, "y": 0.0} }
}
```

| Field | Meaning |
|-------|---------|
| `links[id].count` | Packets that traversed this link |
| `links[id].src`, `dst` | Source and destination node IDs of the link |
| `nodes[id].count` | Packets that passed through this node |
| `nodes[id].type` | Node type (LargeRouter, SmallRouter, Core, etc.) |
| `nodes[id].x`, `y` | Node coordinates |

---

## 4. Generated_Topology_*.txt

Defines the network graph. Written once per topology type per run.

```
# Nodes: type id x y cycles faulty quadrant
LargeRouter 0 1.0 1.0 1 0 1
SmallRouter 42 0.5 1.0 0 0 1
Core 100 0.25 0.25 0 0 1
# Links: type id source_id destination_id
Link 0 0 42
Link 1 42 0
```

Node fields:

| Field | Meaning |
|-------|---------|
| `type` | LargeRouter, SmallRouter, UTurnRouter, Core, MemoryController |
| `id` | Unique node ID |
| `x`, `y` | Position coordinates |
| `cycles` | Processing delay in cycles (how long the node holds a packet) |
| `faulty` | `0` = functional, `1` = faulty (packets can't route through) |
| `quadrant` | Grid quadrant index (used by topology generator) |

Link fields:

| Field | Meaning |
|-------|---------|
| `id` | Unique link ID |
| `source_id` | Source node ID |
| `destination_id` | Destination node ID |

Links are directional. A bidirectional connection is two separate Link entries.

---

## 5. GeneratedTraffic_repeat*.txt

The packet list fed into the simulator. One file per repeat (repeat 0, 1, ...).

```
# Packets: packetId sourceId destId generationTime
0 1765 1385 0
1 1388 631 0
2 1678 1353 1
```

| Field | Meaning |
|-------|---------|
| `packetId` | Sequential packet index |
| `sourceId` | Source node ID |
| `destId` | Destination node ID |
| `generationTime` | Cycle when this packet should be generated |

The traffic file is deterministic for a given seed. When `num_repeats > 1`, each repeat gets a different seed and writes a separate file.

---

## 6. Trace Mode 2 Outputs

### *_packet_paths.txt

For each packet in the simulation, lists its source, destination, delivery status, timing, and every node it visited:

```
Packet 0: src=100 dst=200 status=DELIVERED gen=0 inj=0 deliv=15
  Path: 100(c0) -> 42(c1) -> 7(c3) -> 200(c15)
```

### *_congestion_log.txt

Every cycle where two or more packets competed for output links at the same router:

```
Cycle 5 @ Router 42: 3 packets contending
  Pkt 12 (src=100 dst=200) -> assigned link 7 to node 8
  Pkt 45 (src=150 dst=300) -> assigned link 9 to node 10
  Pkt 78 (src=200 dst=100, return) -> dropped
```

Useful for understanding where and why packets get delayed or dropped.
