"""Topology mapper: WSE system.json -> NoC graph file (HeadLine/NodeLine/EdgeLine).

Internode mode: one MeshCore node per WSE node, wired as a rows x cols grid.
NoC axis quirk (as the built-in meshes): South = neighbor at (x+1, y), East = (x, y+1);
every link is written in both directions (DijkstraRouting assumes undirected graphs).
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


def write_graph(out_path: Path, num_nodes, max_x, max_y, rows, cols, nodes, links):
    lines = [
        f"# Wafer{num_nodes} — {rows}x{cols} inter-node grid, one NoC node per WSE node",
        "# id = WSE node id, row-major: x = id % cols, y = id // cols",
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
    ap.add_argument("--system_config", default="../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--mode", default="internode", choices=["internode"])
    ap.add_argument("--out", default=None, help="default: ../noc-simulator/data/Wafer<num_nodes>")
    args = ap.parse_args()

    cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
    num_nodes = cfg["num_nodes"]
    rows, cols = cfg["node_grid"]

    nodes, links = build_grid(num_nodes, rows, cols)
    max_x, max_y = validate(num_nodes, rows, cols, nodes, links)

    out = Path(args.out or f"../noc-simulator/data/Wafer{num_nodes}")
    write_graph(out, num_nodes, max_x, max_y, rows, cols, nodes, links)
    print(f"[{args.mode}] {num_nodes} nodes ({rows}x{cols}), "
          f"{len(links)} links = {2 * len(links)} EdgeLines -> {out}")


if __name__ == "__main__":
    main()
