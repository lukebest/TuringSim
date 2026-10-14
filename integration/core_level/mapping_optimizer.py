"""Export deterministic hierarchical core placement and its SVG diagram.

Counts actual COMM packets, places complete node blocks, then permutes units
inside their owning blocks. Fixed grids and unit IDs are preserved. See
docs/MAPPING_INTEGRATION.md for controls, representative profiles and safe reuse.
"""
import argparse
import json
import math
from pathlib import Path
import tempfile

from core_search import optimize_hierarchical_mapping
from mapping_artifacts import (load_json, file_digest, request_manifest, seal, verify)
from mapping_profiles import load_profiles

from placement import validate_layout, validate_positions, validate_mapping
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


def write_svg(out_path, flat_rows, flat_cols, positions, num_nodes,
              cores_per_node, se_nodes, core_rows=None, core_cols=None):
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
             f'cores</text>',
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
    if core_rows and core_cols:
        for node in range(num_nodes):
            cells = [positions[u] for u in range(node * cores_per_node,
                                                (node + 1) * cores_per_node)]
            x, y = min(p[0] for p in cells), min(p[1] for p in cells)
            parts.append(f'<rect class="node-block" x="{margin + x * cell}" '
                         f'y="{top + y * cell}" width="{core_cols * cell}" '
                         f'height="{core_rows * cell}" fill="none" stroke="#111" '
                         f'stroke-width="2"><title>WSE node {node}</title></rect>')
    parts.append('</svg>')
    Path(out_path).write_text("\n".join(parts) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(
        description="Core-level hierarchical packet-distance mapping optimizer")
    ap.add_argument("--system_config",
                    default="../../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--out", default="results/map_opt/mapping.json")
    ap.add_argument("--dag", default=None, help="current run's dependency DAG")
    ap.add_argument("--identity", action="store_true", help="explicit identity baseline")
    ap.add_argument("--check_reuse", action="store_true", help="validate existing artifacts only")
    ap.add_argument("--core_rounds", type=int, default=10)
    ap.add_argument("--core_swaps_per_node", type=int, default=1000)
    ap.add_argument("--traffic_mode", choices=("packet_weighted", "equal_workload"),
                    default="packet_weighted")
    ap.add_argument("--profile", action="append", nargs=3, default=[],
                    metavar=("DAG", "SYSTEM", "SECTION"), help="additional representative profile")
    ap.add_argument("--beam", type=int, default=32)
    ap.add_argument("--top_k", type=int, default=4)
    ap.add_argument("--sa_iters", type=int, default=120000)
    ap.add_argument("--compact_factor", type=float, default=1.20)
    ap.add_argument("--se_weight", type=float, default=1.0)
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()

    if not args.identity and not args.dag:
        ap.error("--dag is required unless --identity is specified")
    if args.identity and (args.dag or args.profile):
        ap.error("--identity cannot be combined with traffic profiles")
    if args.se_weight != 1.0:
        ap.error("core mapping minimizes actual packet distance: --se_weight must be 1")
    for name, minimum in (("beam", 1), ("top_k", 1), ("sa_iters", 0),
                          ("core_rounds", 0), ("core_swaps_per_node", 1)):
        if getattr(args, name) < minimum:
            ap.error(f"--{name} must be >= {minimum}")
    if not math.isfinite(args.compact_factor) or args.compact_factor <= 0:
        ap.error("--compact_factor must be positive and finite")
    params = {key: getattr(args, key) for key in (
        "beam", "top_k", "sa_iters", "compact_factor", "se_weight", "seed",
        "core_rounds", "core_swaps_per_node")}
    profiles = [(args.dag, args.system_config, args.section), *map(tuple, args.profile)]
    if any(section not in ("decode", "prefill") for _, _, section in profiles):
        ap.error("profile section must be decode or prefill")
    out_path = Path(args.out)
    targets = {out_path.resolve(), out_path.with_suffix(".svg").resolve()}
    if len(targets) != 2:
        ap.error("mapping JSON and SVG must have different output paths")
    if any(Path(path).resolve() in targets for dag, system, _ in profiles
           for path in (dag, system) if path):
        ap.error("mapping output must not overwrite an input profile")
    request = request_manifest(profiles, params, args.traffic_mode, args.identity)
    cfg = load_json(args.system_config)[args.section]
    num_nodes = cfg["num_nodes"]
    node_rows, node_cols = cfg["node_grid"]
    core_rows, core_cols = cfg["core_grid"]
    try:
        num_units, flat_rows, flat_cols = validate_layout(
            num_nodes, node_rows, node_cols, core_rows, core_cols)
    except ValueError as exc:
        raise SystemExit(f"ERROR: {exc}") from None
    cores_per_node = core_rows * core_cols

    if args.check_reuse:
        doc = load_json(out_path)
        verify(doc)
        if doc.get("schema") != 1 or doc.get("request") != request:
            raise ValueError("stale or legacy mapping; rerun with skip_mapping=false")
        validate_mapping(doc, num_nodes, node_rows, node_cols, core_rows, core_cols)
        if doc.get("svg_sha256") != file_digest(out_path.with_suffix(".svg")):
            raise ValueError("mapping SVG does not match JSON; regenerate mapping")
        print("[map_opt] reuse verified: inputs, settings, code, placement and SVG", flush=True)
        return
    positions = identity_positions(num_nodes, node_cols, core_cols, core_rows)
    details, summary, denominator = [], {}, 1
    if not args.identity:
        cfg, traffic, details, denominator = load_profiles(
            profiles, args.traffic_mode, logger=lambda line: print(line, flush=True))
        result = optimize_hierarchical_mapping(
            traffic, cfg, beam=args.beam, top_k=args.top_k, sa_iters=args.sa_iters,
            compact_factor=args.compact_factor, seed=args.seed, rounds=args.core_rounds,
            swaps_per_node=args.core_swaps_per_node,
            logger=lambda line: print(line, flush=True))
        positions, summary = result.positions, result.summary()
        print(f"[map_opt] packet-hop costs: identity={summary['cost_identity']} "
              f"node-only={summary['cost_node_only']} final={summary['cost_final']}", flush=True)
    validate_positions(positions, num_nodes, node_rows, node_cols, core_rows, core_cols)

    n_red = cfg.get("n_redundant_shared_exp", 0)
    se_nodes = ([i * (num_nodes // n_red) for i in range(n_red)]
                if n_red > 0 and num_nodes % n_red == 0 else [])

    out = {
        "schema": 1,
        "tool": "core_hierarchical_mapping_optimizer",
        "placeholder": False,
        "kind": request["kind"],
        "system_config": str(args.system_config),
        "section": args.section,
        "grid": {"rows": flat_rows, "cols": flat_cols},
        "node_grid": [node_rows, node_cols],
        "core_grid": [core_rows, core_cols],
        "num_nodes": num_nodes,
        "cores_per_node": cores_per_node,
        "num_units": num_units,
        "params": params, "request": request,
        "traffic_mode": args.traffic_mode, "profiles": details,
        "objective_denominator": denominator, "search": summary,
        "node_positions": {str(n): [positions[n * cores_per_node][0] // core_cols,
                                    positions[n * cores_per_node][1] // core_rows]
                           for n in range(num_nodes)},
        "positions": {str(u): positions[u] for u in range(num_units)},
    }
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".mapping_", dir=out_path.parent) as tmp:
        staged = Path(tmp)
        write_svg(staged / "mapping.svg", flat_rows, flat_cols, positions, num_nodes,
                  cores_per_node, se_nodes, core_rows, core_cols)
        out["svg_sha256"] = file_digest(staged / "mapping.svg")
        if request_manifest(profiles, params, args.traffic_mode, args.identity) != request:
            raise ValueError("mapping inputs changed during optimization; rerun")
        (staged / "mapping.json").write_text(json.dumps(seal(out), indent=2) + "\n",
                                             encoding="utf-8")
        # JSON is the commit marker. Interrupted publication is detected by the SVG hash.
        (staged / "mapping.svg").replace(out_path.with_suffix(".svg"))
        (staged / "mapping.json").replace(out_path)
    print(f"[map_opt] wrote {out_path} and {out_path.with_suffix('.svg')}", flush=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError) as exc:
        raise SystemExit(f"ERROR: {exc}") from None
