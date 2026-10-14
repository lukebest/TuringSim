"""Phase 3: initialize intact node blocks using the reusable node placement search.

Aggregated core-DAG node traffic drives an anisotropic block-distance surrogate.
Constructions/refinements are expanded with unchanged local core order, ranked
by the exact core endpoint objective, and compared against identity. This module
does not run WG/NoC or change wrapper artifacts; wrapper wiring is phase 5.
"""

import argparse
from dataclasses import dataclass
import importlib.util
import json
import math
from pathlib import Path
import sys
import time

from placement import validate_layout, validate_positions
from traffic import PacketHopCostModel, read_dag_traffic


def _load_node_search():
    # The sibling scripts share names (mapping_optimizer/unit_mapping). Import by
    # a private, cached module name, not a sys.path edit or an ambiguous import.
    name = "_core_mapping_node_search"
    if name not in sys.modules:
        path = Path(__file__).resolve().parents[1] / "node_level" / "mapping_optimizer.py"
        spec = importlib.util.spec_from_file_location(name, path)
        module = importlib.util.module_from_spec(spec)
        sys.modules[name] = module  # dataclasses need the module during execution
        try:
            spec.loader.exec_module(module)
        except BaseException:
            del sys.modules[name]
            raise
    return sys.modules[name]


node_search = _load_node_search()


def expand_node_positions(node_positions, node_rows, node_cols, core_rows, core_cols):
    """Expand a node-grid bijection, preserving every node's local core ordering."""
    count = len(node_positions)
    validate_layout(count, node_rows, node_cols, core_rows, core_cols)
    cells = []
    for cell in node_positions:
        if (not isinstance(cell, (list, tuple)) or len(cell) != 2 or
                any(type(value) is not int for value in cell)):
            raise ValueError("node positions need two integer coordinates")
        x, y = cell
        if not (0 <= x < node_cols and 0 <= y < node_rows):
            raise ValueError("node position outside node_grid")
        cells.append((x, y))
    if len(set(cells)) != count:
        raise ValueError("node positions must be a grid bijection")
    cpp = core_rows * core_cols
    positions = {node * cpp + local: (bx * core_cols + local % core_cols,
                                      by * core_rows + local // core_cols)
                 for node, (bx, by) in enumerate(cells) for local in range(cpp)}
    return validate_positions(positions, count, node_rows, node_cols, core_rows, core_cols)


def _hints(cfg, count):
    """Parallel groups are optional construction hints, never hard restrictions."""
    keys = ("dp_attn", "tp_attn", "sp")
    present = [key in cfg for key in keys]
    if any(present) and not all(present):
        raise ValueError("parallel hints require dp_attn, tp_attn and sp together")
    if all(present):
        if any(type(cfg[key]) is not int or cfg[key] <= 0 for key in keys):
            raise ValueError("parallel hints must be positive integers")
        size = cfg["tp_attn"] * cfg["sp"]
        if cfg["dp_attn"] * size != count:
            raise ValueError("dp_attn * tp_attn * sp must equal num_nodes")
        clusters = [list(range(group * size, (group + 1) * size))
                    for group in range(cfg["dp_attn"])]
    else:
        clusters = [list(range(count))]
    copies = cfg.get("n_redundant_shared_exp", 0)
    if type(copies) is not int or copies < 0 or (copies and count % copies):
        raise ValueError("n_redundant_shared_exp must be zero or a positive divisor of num_nodes")
    se_nodes = [index * (count // copies) for index in range(copies)] if copies else []
    return clusters, se_nodes


@dataclass(frozen=True)
class NodeInitialization:
    node_positions: tuple
    positions: dict
    cost_identity: int
    cost_node_only: int
    identity_breakdown: dict
    node_only_breakdown: dict
    candidate_costs: tuple
    selected_candidate: int
    sa_iterations: int
    search_skipped: bool

    def summary(self):
        return {"stage": "node_initialization", "core_order_optimized": False,
                "cost_identity": self.cost_identity, "cost_node_only": self.cost_node_only,
                "identity_packet_hops": self.identity_breakdown,
                "node_only_packet_hops": self.node_only_breakdown,
                "candidate_costs": self.candidate_costs,
                "selected_candidate": self.selected_candidate,
                "sa_iterations": self.sa_iterations, "search_skipped": self.search_skipped,
                "node_positions": {str(node): cell for node, cell in enumerate(self.node_positions)}}


def initialize_node_blocks(traffic, cfg, *, beam=32, top_k=4, sa_iters=120000,
                           compact_factor=1.20, seed=42, logger=None):
    """Choose an exact-cost no-worse-than-identity node-block initialization.

    The search itself uses aggregate packet counts and physical block spacing.
    Its surrogate is not the exact endpoint cost: local endpoint offsets matter.
    Identity and every retained construction/refinement are therefore compared
    using PacketHopCostModel, without shared-expert weights or UID heuristics.
    """
    try:
        count = cfg["num_nodes"]
        nr, nc = cfg["node_grid"]
        cr, cc = cfg["core_grid"]
    except (KeyError, TypeError, ValueError) as exc:
        raise ValueError(f"invalid placement configuration: {exc}") from None
    total, _, _ = validate_layout(count, nr, nc, cr, cc)
    if (traffic.num_nodes != count or traffic.cores_per_node != cr * cc or
            traffic.units.size != total or traffic.nodes.size != count):
        raise ValueError("traffic dimensions do not match placement configuration")
    for name, value in (("beam", beam), ("top_k", top_k)):
        if type(value) is not int or value <= 0:
            raise ValueError(f"{name} must be a positive integer")
    if type(sa_iters) is not int or sa_iters < 0:
        raise ValueError("sa_iters must be a nonnegative integer")
    if type(seed) is not int:
        raise ValueError("seed must be an integer")
    if (isinstance(compact_factor, bool) or not isinstance(compact_factor, (int, float)) or
            not math.isfinite(compact_factor) or compact_factor <= 0):
        raise ValueError("compact_factor must be a positive finite number")
    clusters, se_nodes = _hints(cfg, count)
    identity_nodes = tuple((node % nc, node // nc) for node in range(count))
    exact = PacketHopCostModel(traffic.units, cr * cc)
    identity = expand_node_positions(identity_nodes, nr, nc, cr, cc)
    exact.set_positions(identity)
    identity_breakdown = exact.breakdown()

    def score(nodes):
        exact.set_positions(expand_node_positions(nodes, nr, nc, cr, cc))
        return exact.total()

    candidates = [identity_nodes]
    iterations = 0
    skipped = not traffic.inter_node_packets
    if not skipped:
        surrogate = node_search.CostModel(traffic.nodes, count,
                                          distance_weights=(cc, cr), integer_weights=True)
        result = node_search.search_placements(
            surrogate, clusters, nr, nc, beam=beam, top_k=top_k, sa_iters=sa_iters,
            compact_factor=compact_factor, seed=seed, se_nodes=se_nodes,
            candidate_score=score, translated_centroids=True, strict_budget=True, logger=logger)
        candidates.extend(result.candidates)
        iterations = result.sa_iterations
    costs = tuple(score(candidate) for candidate in candidates)
    selected = min(range(len(costs)), key=costs.__getitem__)  # prefer identity on a tie
    nodes = tuple(candidates[selected])
    positions = expand_node_positions(nodes, nr, nc, cr, cc)
    exact.set_positions(positions)
    breakdown = exact.breakdown()
    return NodeInitialization(nodes, positions, identity_breakdown["total"], breakdown["total"],
                              identity_breakdown, breakdown, costs, selected, iterations, skipped)


def main():
    ap = argparse.ArgumentParser(description="Inspect intact node-block initialization from a core DAG")
    ap.add_argument("--dag", required=True)
    ap.add_argument("--system_config", required=True)
    ap.add_argument("--section", choices=["decode", "prefill"], default="decode")
    ap.add_argument("--beam", type=int, default=32)
    ap.add_argument("--top_k", type=int, default=4)
    ap.add_argument("--sa_iters", type=int, default=120000)
    ap.add_argument("--compact_factor", type=float, default=1.20)
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()
    started = time.perf_counter()

    def emit(message):
        print(message, file=sys.stderr, flush=True)

    def progress(info):
        emit(f"[traffic] {info['lines']:,} lines; {info['packets']:,} packets; {info['elapsed_s']:.1f}s")

    try:
        cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
        count = cfg["num_nodes"]
        nr, nc = cfg["node_grid"]
        cr, cc = cfg["core_grid"]
        validate_layout(count, nr, nc, cr, cc)
        traffic = read_dag_traffic(args.dag, count, cr * cc, progress=progress, progress_lines=5_000_000)
        read_done = time.perf_counter()
        result = initialize_node_blocks(traffic, cfg, beam=args.beam, top_k=args.top_k,
                                        sa_iters=args.sa_iters, compact_factor=args.compact_factor,
                                        seed=args.seed, logger=emit)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        ap.exit(1, f"ERROR: {exc}\n")
    summary = result.summary()
    summary.update(traffic=traffic.summary(), read_s=read_done - started,
                   initialization_s=time.perf_counter() - read_done)
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
