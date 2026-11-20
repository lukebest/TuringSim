"""Core-level topology mapper: WSE system.json -> placement of units on the NoC mesh.

One NoC node per core+bank pair. The NoC topology is the standard flat mesh of
node_cols*core_cols columns x node_rows*core_rows rows of MeshCore nodes
(noc-simulator/data/Cores<total>); this script only places the units (WSE
global core/bank ids, node_id * cores_per_node + core_local, as used by the
DAGs) on its nodes, writing the mapping CSV TraceProtocol reads:

    logical,physical
    <unit>,<NoC node id>

Without --mapping the placement is the identity block layout: row-major node
blocks of core_rows x core_cols (CORE_INTEGRATION_PLAN.md section 4). With
--mapping <mapping.json> (from mapping_optimizer.py) each unit goes to the grid
cell given there.
"""
import argparse
import json
import sys
from pathlib import Path

from mapping_artifacts import load_json
from placement import unique_json_object, validate_layout, validate_mapping
from unit_mapping import unit_to_grid


def identity_positions(num_nodes, node_rows, node_cols, core_rows, core_cols):
    """{unit: (x, y)} for the identity block layout."""
    total = num_nodes * core_rows * core_cols
    return {unit: unit_to_grid(unit, node_cols, core_cols, core_rows)
            for unit in range(total)}


def load_mapping(path, num_nodes, node_rows, node_cols, core_rows, core_cols):
    """Load mapping.json; enforce fixed dimensions and complete node blocks."""
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"),
                          object_pairs_hook=unique_json_object)
        return validate_mapping(data, num_nodes, node_rows, node_cols, core_rows, core_cols)
    except (OSError, ValueError) as exc:
        sys.exit(f"ERROR: invalid mapping {path}: {exc}")


def validate(total, flat_rows, flat_cols, positions):
    """Fail loudly before anything is written (mapper's own asserts)."""
    assert sorted(positions) == list(range(total)), "unit count mismatch"
    cells = sorted(positions.values())
    assert cells == sorted((x, y) for y in range(flat_rows) for x in range(flat_cols)), \
        "positions are not a bijection onto the grid cells"


def write_mapping(out_path: Path, positions, flat_cols):
    """Write the logical,physical CSV for {unit: (x, y)}."""
    # WARNING: assumes the NoC mesh numbers its nodes row by row
    # (id = y * flat_cols + x), as the simulator's Mesh and data/Cores2016 do.
    lines = ["logical,physical"]
    lines += [f"{unit},{y * flat_cols + x}" for unit, (x, y) in sorted(positions.items())]
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description="WSE system.json -> core-level NoC mapping CSV")
    ap.add_argument("--system_config", default="../../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--out", default="mapping.csv")
    ap.add_argument("--mapping", default=None,
                    help="mapping.json from mapping_optimizer.py (unit coordinates); "
                         "default: identity block layout")
    args = ap.parse_args()

    cfg = load_json(args.system_config)[args.section]
    if "core_grid" not in cfg:
        sys.exit(f"ERROR: [{args.section}] section has no core_grid - a core-level mapping "
                 "cannot be built from this config")
    num_nodes = cfg["num_nodes"]
    node_rows, node_cols = cfg["node_grid"]
    core_rows, core_cols = cfg["core_grid"]
    try:
        total, flat_rows, flat_cols = validate_layout(
            num_nodes, node_rows, node_cols, core_rows, core_cols)
    except ValueError as exc:
        sys.exit(f"ERROR: {exc}")
    if args.mapping:
        positions = load_mapping(args.mapping, num_nodes, node_rows, node_cols, core_rows, core_cols)
    else:
        positions = identity_positions(num_nodes, node_rows, node_cols, core_rows, core_cols)
    validate(total, flat_rows, flat_cols, positions)

    out = Path(args.out)
    write_mapping(out, positions, flat_cols)
    print(f"[flat] {total} units ({flat_rows}x{flat_cols}: {num_nodes} nodes "
          f"{node_rows}x{node_cols} x {core_rows * core_cols} cores {core_rows}x{core_cols}) -> {out}"
          + (f" [mapping: {args.mapping}]" if args.mapping else ""))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError) as exc:
        raise SystemExit(f"ERROR: {exc}") from None
