"""Core-level topology mapper: WSE system.json -> NoC graph file (flat core layout).

One NoC node per core+bank pair: unit id == WSE global core/bank id
(node_id * cores_per_node + core_local), placed on a flat grid of
node_cols*core_cols columns x node_rows*core_rows rows as row-major node blocks
of core_rows x core_cols (CORE_INTEGRATION_PLAN.md section 4).

NoC axis quirk (as the built-in meshes and the node-level mapper):
South = neighbor at (x+1, y), East = neighbor at (x, y+1); every link is
written in both directions (DijkstraRouting assumes undirected graphs).
All nodes are MeshCore (legal Dijkstra destination + U-turn capable).
"""
import argparse
import json
import sys
from pathlib import Path

from unit_mapping import grid_to_unit, unit_to_grid

NODE_TYPE = "MeshCore"


def build_flat(num_nodes, node_rows, node_cols, core_rows, core_cols):
    """Return (nodes, links) for the flat core grid.

    nodes: list of (unit, x, y, type)
    links: list of ((src, dir), (dst, dir)) - both port names per undirected link
    """
    cores_per_node = core_rows * core_cols
    total = num_nodes * cores_per_node
    flat_rows, flat_cols = node_rows * core_rows, node_cols * core_cols

    nodes = []
    for unit in range(total):
        x, y = unit_to_grid(unit, node_cols, core_cols, core_rows)
        nodes.append((unit, x, y, NODE_TYPE))

    links = []
    for y in range(flat_rows):
        for x in range(flat_cols):
            unit = grid_to_unit(x, y, node_cols, core_cols, core_rows)
            if x + 1 < flat_cols:  # neighbor along the row (+x)
                links.append(((unit, "South"),
                              (grid_to_unit(x + 1, y, node_cols, core_cols, core_rows), "North")))
            if y + 1 < flat_rows:  # neighbor in the next row (+y)
                links.append(((unit, "East"),
                              (grid_to_unit(x, y + 1, node_cols, core_cols, core_rows), "West")))
    return nodes, links


def load_mapping(path, num_units, flat_rows, flat_cols):
    """mapping.json (mapping_optimizer.py) -> {unit: (x, y)}, validated."""
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    if data.get("num_units", num_units) != num_units:
        sys.exit(f"ERROR: mapping num_units {data.get('num_units')} != config {num_units}")
    grid = data.get("grid", {})
    if grid.get("rows", flat_rows) != flat_rows or grid.get("cols", flat_cols) != flat_cols:
        sys.exit(f"ERROR: mapping grid [{grid.get('rows')},{grid.get('cols')}] "
                 f"!= flat grid [{flat_rows},{flat_cols}]")
    positions = {}
    for k, xy in data["positions"].items():
        unit = int(k)
        x, y = int(xy[0]), int(xy[1])
        if not (0 <= x < flat_cols and 0 <= y < flat_rows):
            sys.exit(f"ERROR: mapping puts unit {unit} out of bounds at ({x},{y})")
        positions[unit] = (x, y)
    if sorted(positions) != list(range(num_units)):
        sys.exit(f"ERROR: mapping does not cover exactly the unit ids 0..{num_units - 1}")
    cells = sorted(positions.values())
    if cells != sorted((x, y) for y in range(flat_rows) for x in range(flat_cols)):
        sys.exit("ERROR: mapping is not a bijection onto the grid cells")
    return positions


def build_flat_mapped(positions, flat_rows, flat_cols):
    """Like build_flat, but NodeLine coordinates come from the mapping table.

    Links are derived from grid adjacency (same port convention), so any
    placement yields the same link count. Unit ids never change - only
    coordinates - so DAGs, the adapter, and TraceProtocol stay valid.
    """
    at = {cell: unit for unit, cell in positions.items()}
    nodes = [(unit, positions[unit][0], positions[unit][1], NODE_TYPE)
             for unit in range(len(positions))]
    links = []
    for y in range(flat_rows):
        for x in range(flat_cols):
            unit = at[(x, y)]
            if x + 1 < flat_cols:  # neighbor along the row (+x)
                links.append(((unit, "South"), (at[(x + 1, y)], "North")))
            if y + 1 < flat_rows:  # neighbor in the next row (+y)
                links.append(((unit, "East"), (at[(x, y + 1)], "West")))
    return nodes, links


def validate(total, flat_rows, flat_cols, nodes, links):
    """Fail loudly before anything is written (mapper's own asserts)."""
    max_x, max_y = flat_cols - 1, flat_rows - 1
    for unit, x, y, _ in nodes:
        assert 0 <= x <= max_x and 0 <= y <= max_y, f"unit {unit} out of bounds ({x},{y})"
    assert len(nodes) == total, "node count mismatch"
    cells = sorted((x, y) for _, x, y, _ in nodes)
    assert cells == sorted((x, y) for y in range(flat_rows) for x in range(flat_cols)), \
        "positions are not a bijection onto the grid cells"

    expected = (flat_cols - 1) * flat_rows + flat_cols * (flat_rows - 1)
    assert len(links) == expected, f"expected {expected} links, built {len(links)}"

    degree = {}
    for (a, _), (b, _) in links:
        degree[a] = degree.get(a, 0) + 1
        degree[b] = degree.get(b, 0) + 1
    worst = max(degree.values(), default=0)  # default: 1x1 grid has no links
    assert worst <= 4, f"degree-{worst} node violates the degree-4 constraint"
    return max_x, max_y


def write_graph(out_path: Path, total, max_x, max_y, flat_rows, flat_cols,
                num_nodes, node_rows, node_cols, core_rows, core_cols, nodes, links,
                mapping=None):
    lines = [
        f"# Cores{total} - flat core/bank grid {flat_rows}x{flat_cols}, one NoC node per core+bank pair",
        f"# {num_nodes} WSE nodes ({node_rows}x{node_cols} row-major blocks) x "
        f"{core_rows * core_cols} cores ({core_rows}x{core_cols})",
        (f"# placement from {mapping} (unit ids unchanged, coordinates remapped)"
         if mapping else "# id = WSE global core/bank id (node_id * cores_per_node + core_local)"),
        "# axis convention (as built-in Mesh): South = +x along row, East = +y next row",
        f"HeadLine {total} {max_x} {max_y}",
    ]
    lines += [f"NodeLine {unit} {x} {y} {t}" for unit, x, y, t in nodes]
    for (a, dir_ab), (b, dir_ba) in links:
        lines.append(f"EdgeLine {a} {dir_ab} {b}")
        lines.append(f"EdgeLine {b} {dir_ba} {a}")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description="WSE system.json -> flat core-level NoC graph file")
    ap.add_argument("--system_config", default="../../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--out", default=None,
                    help="default: graphs/Cores<total units> (integration-local)")
    ap.add_argument("--mapping", default=None,
                    help="mapping.json from mapping_optimizer.py (unit coordinates); "
                         "default: identity block layout")
    args = ap.parse_args()

    cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
    if "core_grid" not in cfg:
        sys.exit(f"ERROR: [{args.section}] section has no core_grid - a core-level graph "
                 "cannot be built from this config")
    num_nodes = cfg["num_nodes"]
    node_rows, node_cols = cfg["node_grid"]
    core_rows, core_cols = cfg["core_grid"]
    if node_rows * node_cols != num_nodes:
        sys.exit(f"ERROR: node_grid [{node_rows},{node_cols}] = {node_rows * node_cols} nodes, "
                 f"but num_nodes = {num_nodes}. Fix system.json or the mapper.")

    total = num_nodes * core_rows * core_cols
    flat_rows, flat_cols = node_rows * core_rows, node_cols * core_cols
    if args.mapping:
        positions = load_mapping(args.mapping, total, flat_rows, flat_cols)
        nodes, links = build_flat_mapped(positions, flat_rows, flat_cols)
    else:
        nodes, links = build_flat(num_nodes, node_rows, node_cols, core_rows, core_cols)
    max_x, max_y = validate(total, flat_rows, flat_cols, nodes, links)

    out = Path(args.out or f"graphs/Cores{total}")
    write_graph(out, total, max_x, max_y, flat_rows, flat_cols,
                num_nodes, node_rows, node_cols, core_rows, core_cols, nodes, links,
                mapping=args.mapping)
    print(f"[flat] {total} units ({flat_rows}x{flat_cols}: {num_nodes} nodes "
          f"{node_rows}x{node_cols} x {core_rows * core_cols} cores {core_rows}x{core_cols}), "
          f"{len(links)} links = {2 * len(links)} EdgeLines -> {out}"
          + (f" [mapping: {args.mapping}]" if args.mapping else ""))


if __name__ == "__main__":
    main()