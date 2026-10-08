"""Core-level mapping optimizer PLACEHOLDER (CORE_INTEGRATION_PLAN.md section 12, C4b).

Performs NO optimization: it emits the transparent identity mapping - every
unit (core+bank pair, NoC node id == WSE global core/bank id) stays at its
block-layout position (unit_mapping.unit_to_grid: node blocks row-major over
node_grid, cores row-major over core_grid inside each block). This is exactly
the placement the core-level topology_mapper.py produces by default, so the
mapper's --mapping support (future) is a no-op with this file until the real
optimizer lands.

Outputs (node-level-compatible artifact contract):
  - mapping.json: grid/num_nodes/cores_per_node/num_units, echoed params,
    placeholder: true, and positions {unit_id: [x, y]} for ALL units.
  - mapping.svg:  pure-SVG placement diagram (no rendering dependencies,
    deterministic) - one square per core+bank unit on the flat grid, the unit
    id inside, fill color = WSE node (56 golden-angle hues; NO cluster
    coloring), red border on shared-expert copy nodes' units.

The CLI mirrors integration/node_level/mapping_optimizer.py so the future
wrapper integration and the real optimizer keep the same command surface;
the search knobs are accepted but are documented no-ops here.

Run from anywhere:  python mapping_optimizer.py [--system_config ...] [--out ...]
"""
import argparse
import json
from pathlib import Path

from unit_mapping import unit_to_grid

# golden-angle hue stepping: 56 visually distinct colors, deterministic
_HUE_STEP = 137.508


def _hsl_hex(h, s, l):
    """h in [0,360), s/l in [0,1] -> "#rrggbb" (no color dependencies)."""
    def f(n):
        k = (n + h / 30) % 12
        a = s * min(l, 1 - l)
        return l - a * max(-1, min(k - 3, 9 - k, 1))

    r, g, b = (int(255 * f(i)) for i in (0, 8, 4))
    return f"#{r:02x}{g:02x}{b:02x}"


def identity_positions(num_nodes, node_cols, core_cols, core_rows):
    """unit id -> (x, y) block-layout position for every unit (the identity)."""
    return {unit: list(unit_to_grid(unit, node_cols, core_cols, core_rows))
            for unit in range(num_nodes * core_cols * core_rows)}


def validate_positions(positions, num_units, flat_rows, flat_cols,
                       num_nodes, node_cols, core_cols, core_rows):
    """Fail loudly: bijection onto all cells AND equal to the block layout."""
    if len(positions) != num_units or sorted(map(int, positions)) != list(range(num_units)):
        raise SystemExit(f"ERROR: positions must cover exactly unit ids 0..{num_units - 1}")
    cells = sorted(tuple(p) for p in positions.values())
    if cells != sorted((x, y) for y in range(flat_rows) for x in range(flat_cols)):
        raise SystemExit("ERROR: positions are not a bijection onto the grid cells")
    for unit, (x, y) in positions.items():
        want = unit_to_grid(int(unit), node_cols, core_cols, core_rows)
        if (x, y) != want:
            raise SystemExit(f"ERROR: unit {unit} at ({x},{y}) != block layout {want}")


def write_svg(out_path, flat_rows, flat_cols, positions, num_nodes,
              cores_per_node, se_nodes):
    """One square per unit: id inside, fill = WSE node hue, red border on SE."""
    cell, margin, top = 26, 16, 84
    width = 2 * margin + flat_cols * cell
    height = top + flat_rows * cell + margin
    node_of = {u: u // cores_per_node for u in positions}
    at = {tuple(xy): u for u, xy in positions.items()}
    se = set(se_nodes)

    parts = ['<svg xmlns="http://www.w3.org/2000/svg" '
             f'width="{width}" height="{height}" font-family="Consolas,monospace">',
             f'<rect width="{width}" height="{height}" fill="white"/>',
             f'<text x="{margin}" y="28" font-size="18">core-level placement '
             f'{flat_rows}x{flat_cols} - {num_nodes} WSE nodes x {cores_per_node} '
             f'cores (identity, placeholder)</text>',
             f'<text x="{margin}" y="50" font-size="13" fill="#444">fill = WSE node '
             f'(one hue per node), red border = shared-expert copy node</text>']
    for y in range(flat_rows):
        for x in range(flat_cols):
            unit = at[(x, y)]
            node = node_of[unit]
            color = _hsl_hex((node * _HUE_STEP) % 360, 0.62, 0.72)
            px, py = margin + x * cell, top + y * cell
            parts.append(
                f'<rect x="{px}" y="{py}" width="{cell - 2}" height="{cell - 2}" '
                f'fill="{color}" stroke="{"#c00000" if node in se else "#333"}" '
                f'stroke-width="{2 if node in se else 1}" rx="3"/>')
            parts.append(
                f'<text x="{px + cell // 2}" y="{py + cell // 2 + 4}" font-size="9" '
                f'text-anchor="middle">{unit}</text>')
    parts.append('</svg>')
    Path(out_path).write_text("\n".join(parts) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(
        description="Core-level mapping optimizer PLACEHOLDER: identity "
                    "block-layout mapping + placement diagram (no optimization)")
    ap.add_argument("--system_config",
                    default="../../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--out", default="results/map_opt/mapping.json")
    ap.add_argument("--dag", default=None,
                    help="accepted for CLI compatibility with the node-level optimizer "
                         "and the future wrapper call; UNUSED - the placeholder does "
                         "no traffic parsing")
    # node-level-compatible knobs: accepted, echoed, but NO-OPS in the placeholder
    ap.add_argument("--beam", type=int, default=32)
    ap.add_argument("--top_k", type=int, default=4)
    ap.add_argument("--sa_iters", type=int, default=120000)
    ap.add_argument("--compact_factor", type=float, default=1.20)
    ap.add_argument("--se_weight", type=float, default=1.0)
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()

    cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
    num_nodes = cfg["num_nodes"]
    node_rows, node_cols = cfg["node_grid"]
    core_rows, core_cols = cfg["core_grid"]
    cores_per_node = core_rows * core_cols
    num_units = num_nodes * cores_per_node
    flat_rows, flat_cols = node_rows * core_rows, node_cols * core_cols
    if node_rows * node_cols != num_nodes:
        raise SystemExit(f"ERROR: node_grid [{node_rows},{node_cols}] = "
                         f"{node_rows * node_cols} nodes, but num_nodes = {num_nodes}")

    positions = identity_positions(num_nodes, node_cols, core_cols, core_rows)
    validate_positions(positions, num_units, flat_rows, flat_cols,
                       num_nodes, node_cols, core_cols, core_rows)

    n_red = cfg.get("n_redundant_shared_exp", 0)
    se_nodes = ([i * (num_nodes // n_red) for i in range(n_red)]
                if n_red > 0 and num_nodes % n_red == 0 else [])

    out = {
        "tool": "mapping_optimizer_placeholder",
        "placeholder": True,
        "system_config": str(args.system_config),
        "section": args.section,
        "grid": {"rows": flat_rows, "cols": flat_cols},
        "num_nodes": num_nodes,
        "cores_per_node": cores_per_node,
        "num_units": num_units,
        "params": {"beam": args.beam, "top_k": args.top_k,
                   "sa_iters": args.sa_iters, "compact_factor": args.compact_factor,
                   "se_weight": args.se_weight, "seed": args.seed},
        "positions": {str(u): positions[u] for u in range(num_units)},
    }
    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(out, indent=2) + "\n", encoding="utf-8")
    print(f"[map_opt] identity mapping (placeholder, no optimization): "
          f"{num_units} units on {flat_rows}x{flat_cols} -> {out_path}")

    svg_path = out_path.with_suffix(".svg")
    write_svg(svg_path, flat_rows, flat_cols, positions, num_nodes,
              cores_per_node, se_nodes)
    print(f"[map_opt] placement diagram -> {svg_path}"
          + (f" (SE copy nodes highlighted: {se_nodes})" if se_nodes else ""))


if __name__ == "__main__":
    main()