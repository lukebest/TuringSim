# Visualization

> **Navigation:** [README](../README.md) | [Main Page](MAINPAGE.md) | [Configuration](CONFIG.md) | [Routing Algorithms](COMPARISON.md) | [Output Logs](OUTPUT_LOGS.md) | **Visualization**

The simulator produces raw data files. A set of Python scripts turn those into images and plots.

**Requirements:** Python 3.7+, `pip install matplotlib numpy`

With Docker, the full pipeline (simulate → visualize → plot) runs automatically via `entrypoint.py`.

---

## Scripts

| Script | What it does | Input | Output |
|--------|-------------|-------|--------|
| `visualization/visualize2.py` | Draws the network topology | `Generated_Topology_*.txt` | `topology_view_*.png` |
| `visualization/visualize.py` | Renders one frame per simulation cycle | `simulation_log_*.json` + topology | `frames/frame_XXXX.png` |
| `visualization/visualize_heatmap.py` | Generates a traffic intensity heatmap | `*_heatmap.json` + topology | Heatmap PNG |
| `process_scenarios.py` | Aggregates results into comparison plots | `simulation_results_*.txt` | Latency/throughput PNGs |

---

## Topology Images

```bash
python visualization/visualize2.py --results-dir output/results-0
```

Draws all `Generated_Topology_*.txt` files found in the directory. Nodes are color-coded by type:

| Node Type | Color |
|-----------|-------|
| LargeRouter | Blue |
| SmallRouter | Green |
| UTurnRouter | Red |
| Core | Orange |
| MemoryController | Purple |

Links are drawn as black lines (idle). Useful for sanity-checking that the topology looks right before running a long simulation.

---

## Frame-by-Frame Animation

Requires `viz_frames 1` in `config.txt`. The simulator writes a `simulation_log_*.json` file with one JSON object per cycle, recording every packet's position and which links/nodes are busy.

```bash
python visualization/visualize.py \
    --log output/results-0/simulation_log_shortest_path_*.json \
    --output frames/
```

This creates numbered PNGs (`frame_0001.png`, `frame_0002.png`, ...) that can be assembled into a video:

```bash
ffmpeg -framerate 10 -i frames/frame_%04d.png -c:v libx264 -pix_fmt yuv420p simulation.mp4
```

Active links are drawn in red, idle in black. Packets appear as dots at their current node or link position.

**Note:** Frame logging generates large JSON files. Only enable it for short simulations or specific debugging runs.

---

## Traffic Heatmaps

Requires `viz_heatmap 1` in `config.txt`. After simulation, the simulator exports a `*_heatmap.json` containing the total packet count for every link and node over the entire run.

```bash
python visualization/visualize_heatmap.py \
    --topology output/results-0/Generated_Topology_WithUTurn.txt \
    --heatmap output/results-0/ShortestPathRouting_cnt100000_rate0.05_C2M_WithoutUTurn_heatmap.json \
    --output heatmap.png \
    --dpi 300
```

### Reading a Heatmap

Links are drawn on a red scale — darker red and thicker lines mean more packets traversed that link. Nodes use a blue scale — darker blue and larger circles mean more packets passed through. Each element is labeled with its count.

The two scales are independent: link colors are normalized against other links, node colors against other nodes. This way you can see relative hot/cold spots within each category.

### What to Look For

- **Dark red links** are congestion bottlenecks. If a few links are much darker than the rest, traffic is funneling through them — consider a routing algorithm that spreads load better.
- **Dark blue nodes** are overloaded routers. Cross-reference with the topology to see if they're at critical junctions.
- **Pale or white areas** are underutilized. If large sections of the network carry almost no traffic, the routing algorithm isn't making good use of available paths.
- **Gradient patterns** reveal the dominant traffic flow directions.

### Heatmap JSON Format

```json
{
  "links": {
    "0": {"count": 1523, "src": 0, "dst": 1},
    "1": {"count": 892, "src": 1, "dst": 2}
  },
  "nodes": {
    "0": {"count": 2145, "type": "LargeRouter", "x": 0.0, "y": 0.0},
    "1": {"count": 1876, "type": "Core", "x": 1.0, "y": 0.0}
  }
}
```

---

## Comparison Plots

`process_scenarios.py` reads all `simulation_results_*.txt` files in a directory and groups them by algorithm, topology, and traffic pattern. It produces line plots comparing algorithms across injection rates.

```bash
python process_scenarios.py output/results-0
```

Which plots are generated depends on the `viz_*` flags in `config.txt`:

| Flag | Plot |
|------|------|
| `viz_network_latency 1` | Average network latency vs. injection rate |
| `viz_packet_latency 1` | Average packet latency vs. injection rate |
| `viz_max_net_latency 1` | Max network latency vs. injection rate |
| `viz_max_pkt_latency 1` | Max packet latency vs. injection rate |
| `viz_throughput 1` | Throughput vs. injection rate |
| `viz_non_pref_hops 1` | Non-preferred hops vs. injection rate |

To combine results from separate runs (e.g., different machines or time periods), copy all result files into the same directory and run `process_scenarios.py` on it.

---

## Troubleshooting

**No `simulation_log_*.json` files:** Set `viz_frames 1` in `config.txt`. Frame logging is off by default because the files are large.

**No `*_heatmap.json` files:** Set `viz_heatmap 1` in `config.txt`.

**Python import errors:** `pip install matplotlib numpy`. The scripts have no other dependencies.

**Heatmap shows all zeros:** The simulation either had no delivered packets or the topology/traffic setup is broken. Check the corresponding `simulation_results_*.txt` for metrics.

**Heatmap labels too small:** Increase `--dpi` (e.g., `--dpi 600`).
