"""Topology mapper: WSE system.json -> placement of WSE nodes on the NoC mesh.

Internode mode: the NoC topology is the standard rows x cols mesh of MeshCore
nodes (noc-simulator/data/Wafer<num_nodes>); this script only places the WSE
nodes (the logical ids used by the DAGs) on its nodes, writing the mapping CSV
TraceProtocol reads:

    logical,physical
    <WSE node id>,<NoC node id>

Without --mapping the placement is the identity (x = id % cols, y = id // cols).
With --mapping <mapping.json> (from mapping_optimizer.py) each WSE node goes to
the grid cell given there.
"""

import argparse
import json
import sys
from pathlib import Path

from unit_mapping import wse_node_to_grid


def identity_positions(num_nodes: int, rows: int, cols: int):
    """{node_id: (x, y)} for the row-major identity placement."""
    if rows * cols != num_nodes:
        sys.exit(
            f"ERROR: node_grid [{rows},{cols}] = {rows * cols} nodes, "
            f"but num_nodes = {num_nodes}. Fix system.json or the mapper."
        )
    return {nid: wse_node_to_grid(nid, cols) for nid in range(num_nodes)}


def load_mapping(path, num_nodes, rows, cols):
    """mapping.json (mapping_optimizer.py) -> {node_id: (x, y)}, validated."""
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    if data.get("num_nodes", num_nodes) != num_nodes:
        sys.exit(f"ERROR: mapping num_nodes {data.get('num_nodes')} != config {num_nodes}")
    grid = data.get("grid", {})
    if grid.get("rows", rows) != rows or grid.get("cols", cols) != cols:
        sys.exit(f"ERROR: mapping grid [{grid.get('rows')},{grid.get('cols')}] "
                 f"!= config node_grid [{rows},{cols}]")
    positions = {}
    for k, xy in data["positions"].items():
        nid = int(k)
        x, y = int(xy[0]), int(xy[1])
        if not (0 <= x < cols and 0 <= y < rows):
            sys.exit(f"ERROR: mapping puts node {nid} out of bounds at ({x},{y})")
        positions[nid] = (x, y)
    if sorted(positions) != list(range(num_nodes)):
        sys.exit("ERROR: mapping does not cover exactly the node ids 0..num_nodes-1")
    cells = sorted(positions.values())
    if cells != sorted((x, y) for y in range(rows) for x in range(cols)):
        sys.exit("ERROR: mapping is not a bijection onto the grid cells")
    return positions


def write_mapping(out_path: Path, positions, cols):
    """Write the logical,physical CSV for {node_id: (x, y)}."""
    # WARNING: assumes the NoC mesh numbers its nodes row by row
    # (id = y * cols + x), as the simulator's Mesh and data/Wafer56 do.
    lines = ["logical,physical"]
    lines += [f"{nid},{y * cols + x}" for nid, (x, y) in sorted(positions.items())]
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description="WSE system.json -> NoC mapping CSV")
    ap.add_argument("--system_config", default="../../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--mode", default="internode", choices=["internode"])
    ap.add_argument("--out", default="mapping.csv")
    ap.add_argument("--mapping", default=None,
                   help="mapping.json from mapping_optimizer.py (optimized coordinates); "
                        "default: identity placement (x = id %% cols)")
    args = ap.parse_args()

    cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
    num_nodes = cfg["num_nodes"]
    rows, cols = cfg["node_grid"]

    if args.mapping:
        positions = load_mapping(args.mapping, num_nodes, rows, cols)
    else:
        positions = identity_positions(num_nodes, rows, cols)

    out = Path(args.out)
    write_mapping(out, positions, cols)
    print(f"[{args.mode}] {num_nodes} nodes ({rows}x{cols}) -> {out}"
          + (f" [mapping: {args.mapping}]" if args.mapping else ""))


if __name__ == "__main__":
    main()
