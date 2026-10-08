"""Topology mapper: WSE system.json -> NoC graph file (HeadLine/NodeLine/EdgeLine).

Internode mode: one MeshCore node per WSE node, wired as a rows x cols grid.
NoC axis quirk (as the built-in meshes): South = neighbor at (x+1, y), East = (x, y+1);
every link is written in both directions (DijkstraRouting assumes undirected graphs).

Without --mapping the placement is the identity (x = id % cols, y = id // cols).
With --mapping <mapping.json> (from mapping_optimizer.py) only the NodeLine
coordinates change: NoC node id stays == WSE node id, so DAGs and the adapter
remain valid for the same graph.
"""

import argparse
import json
import sys
from pathlib import Path

from unit_mapping import wse_node_to_grid

NODE_TYPE = "MeshCore"


def build_grid(num_nodes: int, rows: int, cols: int):
    """Return (nodes, links) for a rows x cols grid.

    nodes: list of (id, x, y, type)
    links: list of ((src, dir), (dst, dir)) — both port names per undirected link
    """
    if rows * cols != num_nodes:
        sys.exit(
            f"ERROR: node_grid [{rows},{cols}] = {rows * cols} nodes, "
            f"but num_nodes = {num_nodes}. Fix system.json or the mapper."
        )

    nodes = []
    for nid in range(num_nodes):
        x, y = wse_node_to_grid(nid, cols)
        nodes.append((nid, x, y, NODE_TYPE))

    links = []
    for nid, x, y, _ in nodes:
        if x + 1 < cols:  # neighbor along the row (+x)
            links.append(((nid, "South"), (nid + 1, "North")))
        if y + 1 < rows:  # neighbor in the next row (+y)
            links.append(((nid, "East"), (nid + cols, "West")))
    return nodes, links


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


def build_grid_mapped(num_nodes, rows, cols, positions):
    """Like build_grid, but NodeLine coordinates come from the mapping table.

    Links are derived from grid adjacency (same port convention), so any placement
    yields the same rows*(cols-1) + cols*(rows-1) undirected links.
    """
    at = {cell: nid for nid, cell in positions.items()}
    nodes = [(nid, positions[nid][0], positions[nid][1], NODE_TYPE)
             for nid in range(num_nodes)]
    links = []
    for y in range(rows):
        for x in range(cols):
            nid = at[(x, y)]
            if x + 1 < cols:  # neighbor along the row (+x)
                links.append(((nid, "South"), (at[(x + 1, y)], "North")))
            if y + 1 < rows:  # neighbor in the next row (+y)
                links.append(((nid, "East"), (at[(x, y + 1)], "West")))
    return nodes, links


def validate(num_nodes, rows, cols, nodes, links):
    """Fail loudly before anything is written (mapper's own asserts)."""
    max_x, max_y = cols - 1, rows - 1
    for nid, x, y, _ in nodes:
        assert 0 <= x <= max_x and 0 <= y <= max_y, f"node {nid} out of bounds ({x},{y})"
    assert len(nodes) == num_nodes, "node count mismatch"

    expected = (cols - 1) * rows + cols * (rows - 1)
    assert len(links) == expected, f"expected {expected} links, built {len(links)}"

    degree = {}
    for (a, _), (b, _) in links:
        degree[a] = degree.get(a, 0) + 1
        degree[b] = degree.get(b, 0) + 1
    worst = max(degree.values(), default=0)  # default: 1x1 grid has no links
    assert worst <= 4, f"degree-{worst} node violates the degree-4 constraint"
    return max_x, max_y


def write_graph(out_path: Path, num_nodes, max_x, max_y, rows, cols, nodes, links,
               mapping=None):
    lines = [
        f"# Wafer{num_nodes} — {rows}x{cols} inter-node grid, one NoC node per WSE node",
        (f"# optimized placement from {mapping} (id = WSE node id, coordinates remapped)"
         if mapping else "# id = WSE node id, row-major: x = id % cols, y = id // cols"),
        "# axis convention (as built-in Mesh): South = +x along row, East = +y next row",
        f"HeadLine {num_nodes} {max_x} {max_y}",
    ]
    lines += [f"NodeLine {nid} {x} {y} {t}" for nid, x, y, t in nodes]
    for (a, dir_ab), (b, dir_ba) in links:
        lines.append(f"EdgeLine {a} {dir_ab} {b}")
        lines.append(f"EdgeLine {b} {dir_ba} {a}")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description="WSE system.json -> NoC data/ graph file")
    ap.add_argument("--system_config", default="../../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--mode", default="internode", choices=["internode"])
    ap.add_argument("--out", default=None, help="default: graphs/Wafer<num_nodes> (integration-local)")
    ap.add_argument("--mapping", default=None,
                   help="mapping.json from mapping_optimizer.py (optimized coordinates); "
                        "default: identity placement (x = id %% cols)")
    args = ap.parse_args()

    cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
    num_nodes = cfg["num_nodes"]
    rows, cols = cfg["node_grid"]

    if args.mapping:
        positions = load_mapping(args.mapping, num_nodes, rows, cols)
        nodes, links = build_grid_mapped(num_nodes, rows, cols, positions)
    else:
        nodes, links = build_grid(num_nodes, rows, cols)
    max_x, max_y = validate(num_nodes, rows, cols, nodes, links)

    out = Path(args.out or f"graphs/Wafer{num_nodes}")
    write_graph(out, num_nodes, max_x, max_y, rows, cols, nodes, links,
                mapping=args.mapping)
    print(f"[{args.mode}] {num_nodes} nodes ({rows}x{cols}), "
          f"{len(links)} links = {2 * len(links)} EdgeLines -> {out}"
          + (f" [mapping: {args.mapping}]" if args.mapping else ""))


if __name__ == "__main__":
    main()
