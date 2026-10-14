"""Phase 4: seeded core/bank-pair search within fixed node blocks.

The cost model includes ALL directed traffic, including inter-node pairs. A
single wafer-wide working placement and best checkpoint are retained; nodes are
not solved independently. No WG/NoC or saved wrapper artifacts are changed.
"""

import argparse
from dataclasses import dataclass
import json
import math
from pathlib import Path
import random
import sys
import time

from node_initialization import NodeInitialization, expand_node_positions, initialize_node_blocks
from placement import validate_layout, validate_positions
from traffic import PacketHopCostModel, read_dag_traffic


def _dimensions(traffic, cfg):
    try:
        nodes = cfg["num_nodes"]
        nr, nc = cfg["node_grid"]
        cr, cc = cfg["core_grid"]
    except (KeyError, TypeError, ValueError) as exc:
        raise ValueError(f"invalid placement configuration: {exc}") from None
    total, _, _ = validate_layout(nodes, nr, nc, cr, cc)
    if (traffic.num_nodes != nodes or traffic.cores_per_node != cr * cc or
            traffic.units.size != total or traffic.nodes.size != nodes):
        raise ValueError("traffic dimensions do not match placement configuration")
    return nodes, nr, nc, cr, cc


def _controls(rounds, swaps_per_node, seed):
    if type(rounds) is not int or rounds < 0:
        raise ValueError("rounds must be a nonnegative integer")
    if type(swaps_per_node) is not int or swaps_per_node <= 0:
        raise ValueError("swaps_per_node must be a positive integer")
    if type(seed) is not int:
        raise ValueError("seed must be an integer")


def _block_positions(positions, nodes, cpp, cr, cc):
    return tuple((positions[node * cpp][0] // cc, positions[node * cpp][1] // cr)
                 for node in range(nodes))


def _pair(rng, node, cpp):
    """Two distinct logical units, necessarily within the SAME owning node."""
    u = rng.randrange(cpp)
    v = rng.randrange(cpp - 1)
    if v >= u:
        v += 1
    base = node * cpp
    return base + u, base + v


@dataclass(frozen=True)
class CoreSearchResult:
    positions: dict
    node_positions: tuple
    cost_initial: int
    cost_node_only: int
    cost_final: int
    initial_breakdown: dict
    node_only_breakdown: dict
    final_breakdown: dict
    round_stats: tuple
    proposed_swaps: int
    accepted_swaps: int
    temperature_samples: int
    requested_rounds: int
    swaps_per_node: int
    search_skipped: bool

    def summary(self):
        return {"cost_initial": self.cost_initial, "cost_node_only": self.cost_node_only,
                "cost_final": self.cost_final,
                "initial_packet_hops": self.initial_breakdown,
                "node_only_packet_hops": self.node_only_breakdown,
                "final_packet_hops": self.final_breakdown,
                "round_stats": self.round_stats, "proposed_swaps": self.proposed_swaps,
                "accepted_swaps": self.accepted_swaps, "temperature_samples": self.temperature_samples,
                "requested_rounds": self.requested_rounds, "swaps_per_node": self.swaps_per_node,
                "search_skipped": self.search_skipped}


def refine_core_positions(traffic, cfg, initial_positions, *, rounds=10,
                          swaps_per_node=1000, seed=42, logger=None):
    """Refine a validated placement without relocating its node blocks.

    Keep the supplied placement and local-ID-order placement on those SAME
    blocks as baselines. Return no worse than either. Phase-3 initialization is
    itself no worse than global identity, so their composition preserves that
    guarantee without illegally relocating blocks during the core search.

    Every active round visits all nodes, in seeded shuffled order, with exactly
    swaps_per_node proposals each. The last round is greedy from the global best
    checkpoint. Temperature calibration is separate from this fixed proposal
    budget; full cost/block checks run after each round and on the final best.
    """
    dims = _dimensions(traffic, cfg)
    _controls(rounds, swaps_per_node, seed)
    nodes, nr, nc, cr, cc = dims
    cpp = cr * cc
    initial = validate_positions(initial_positions, *dims)
    blocks = _block_positions(initial, nodes, cpp, cr, cc)
    node_only = expand_node_positions(blocks, nr, nc, cr, cc)
    model = PacketHopCostModel(traffic.units, cpp)
    model.set_positions(initial)
    initial_breakdown = model.breakdown()
    model.set_positions(node_only)
    node_only_breakdown = model.breakdown()
    # On a tie keep the caller's existing ordering rather than changing idle units.
    if initial_breakdown["total"] <= node_only_breakdown["total"]:
        model.set_positions(initial)
        current = initial_breakdown["total"]
    else:
        current = node_only_breakdown["total"]
    best, best_positions = current, model.positions
    skipped = rounds == 0 or cpp == 1 or best == 0
    stats = []
    proposed = accepted = samples = 0
    rng = random.Random(seed)
    temperatures = [0.0] * nodes
    if not skipped and rounds > 1:
        for node in range(nodes):
            positive = []
            for _ in range(min(32, cpp * (cpp - 1) // 2)):
                u, v = _pair(rng, node, cpp)
                delta = abs(model.swap_delta(u, v))
                samples += 1
                if delta:
                    positive.append(delta)
            positive.sort()
            temperatures[node] = float(positive[len(positive) // 2]) if positive else 1.0
    anneal_steps = max(1, (rounds - 1) * swaps_per_node)
    cooling = 1e-4 ** (1.0 / anneal_steps)
    started = time.perf_counter()

    def check_state(cost):
        recomputed = model.total()
        if recomputed != cost:
            raise RuntimeError(f"core search cost drift: tracked {cost}, recomputed {recomputed}")
        positions = validate_positions(dict(enumerate(model.positions)), *dims)
        if _block_positions(positions, nodes, cpp, cr, cc) != blocks:
            raise RuntimeError("core search moved a node block")
        return positions

    if not skipped:
        for round_index in range(rounds):
            greedy = round_index == rounds - 1
            if greedy:
                model.set_positions(best_positions)
                current = best
            order = list(range(nodes))
            rng.shuffle(order)
            round_accepted = 0
            for node in order:
                temperature = temperatures[node]
                for _ in range(swaps_per_node):
                    u, v = _pair(rng, node, cpp)
                    # Guard the proposal contract even if the pair generator changes.
                    if u // cpp != node or v // cpp != node or u == v:
                        raise RuntimeError("invalid within-node core swap proposal")
                    delta = model.swap_delta(u, v)
                    proposed += 1
                    keep = delta <= 0 or (not greedy and temperature > 1e-300 and
                                          rng.random() < math.exp(-delta / temperature))
                    if keep:
                        model.swap(u, v)
                        current += delta
                        accepted += 1
                        round_accepted += 1
                        if current < best:
                            best, best_positions = current, model.positions
                    if not greedy:
                        temperature *= cooling
                temperatures[node] = temperature
            check_state(current)
            stats.append({"round": round_index + 1, "greedy": greedy,
                          "proposed_swaps": nodes * swaps_per_node,
                          "accepted_swaps": round_accepted,
                          "current_cost": current, "best_cost": best})
            if logger is not None:
                logger(f"[core] round {round_index + 1}/{rounds} "
                       f"({'greedy' if greedy else 'anneal'}): best={best:,} "
                       f"current={current:,} accepted={round_accepted:,}/"
                       f"{nodes * swaps_per_node:,}; {time.perf_counter() - started:.1f}s")
    model.set_positions(best_positions)
    positions = check_state(best)
    final_breakdown = model.breakdown()
    if best > initial_breakdown["total"] or best > node_only_breakdown["total"]:
        raise RuntimeError("core search exceeded a fixed-block baseline cost")
    return CoreSearchResult(positions, blocks, initial_breakdown["total"],
                            node_only_breakdown["total"], best, initial_breakdown,
                            node_only_breakdown, final_breakdown, tuple(stats), proposed,
                            accepted, samples, rounds, swaps_per_node, skipped)


@dataclass(frozen=True)
class HierarchicalMappingResult:
    initialization: NodeInitialization
    core_search: CoreSearchResult

    @property
    def positions(self):
        return self.core_search.positions

    def summary(self):
        return {"stage": "hierarchical_core_mapping", "core_order_optimized": not self.core_search.search_skipped,
                "cost_identity": self.initialization.cost_identity,
                "cost_node_only": self.initialization.cost_node_only,
                "cost_final": self.core_search.cost_final,
                "node_initialization": self.initialization.summary(),
                "core_search": self.core_search.summary()}


def optimize_hierarchical_mapping(traffic, cfg, *, beam=32, top_k=4, sa_iters=120000,
                                  compact_factor=1.20, rounds=10, swaps_per_node=1000,
                                  seed=42, logger=None):
    """Compose phases 3/4; never worse than global identity or node-only mapping."""
    _controls(rounds, swaps_per_node, seed)  # reject bad controls before node search
    initialization = initialize_node_blocks(traffic, cfg, beam=beam, top_k=top_k,
                                             sa_iters=sa_iters, compact_factor=compact_factor,
                                             seed=seed, logger=logger)
    core = refine_core_positions(traffic, cfg, initialization.positions, rounds=rounds,
                                 swaps_per_node=swaps_per_node, seed=seed, logger=logger)
    if core.cost_final > initialization.cost_node_only or core.cost_final > initialization.cost_identity:
        raise RuntimeError("hierarchical mapping exceeded a baseline cost")
    return HierarchicalMappingResult(initialization, core)


def main():
    ap = argparse.ArgumentParser(description="Inspect hierarchical core mapping without changing saved runs")
    ap.add_argument("--dag", required=True)
    ap.add_argument("--system_config", required=True)
    ap.add_argument("--section", choices=["decode", "prefill"], default="decode")
    ap.add_argument("--beam", type=int, default=32)
    ap.add_argument("--top_k", type=int, default=4)
    ap.add_argument("--sa_iters", type=int, default=120000)
    ap.add_argument("--compact_factor", type=float, default=1.20)
    ap.add_argument("--core_rounds", type=int, default=10)
    ap.add_argument("--core_swaps_per_node", type=int, default=1000)
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()
    started = time.perf_counter()

    def emit(message):
        print(message, file=sys.stderr, flush=True)

    def progress(info):
        emit(f"[traffic] {info['lines']:,} lines; {info['packets']:,} packets; {info['elapsed_s']:.1f}s")

    try:
        _controls(args.core_rounds, args.core_swaps_per_node, args.seed)
        cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
        count = cfg["num_nodes"]
        nr, nc = cfg["node_grid"]
        cr, cc = cfg["core_grid"]
        validate_layout(count, nr, nc, cr, cc)
        traffic = read_dag_traffic(args.dag, count, cr * cc, progress=progress, progress_lines=5_000_000)
        read_done = time.perf_counter()
        initialization = initialize_node_blocks(traffic, cfg, beam=args.beam, top_k=args.top_k,
                                                 sa_iters=args.sa_iters,
                                                 compact_factor=args.compact_factor,
                                                 seed=args.seed, logger=emit)
        node_done = time.perf_counter()
        core = refine_core_positions(traffic, cfg, initialization.positions,
                                     rounds=args.core_rounds, swaps_per_node=args.core_swaps_per_node,
                                     seed=args.seed, logger=emit)
        if core.cost_final > initialization.cost_identity or core.cost_final > initialization.cost_node_only:
            raise RuntimeError("hierarchical mapping exceeded a baseline cost")
    except (OSError, ValueError, KeyError, TypeError, RuntimeError) as exc:
        ap.exit(1, f"ERROR: {exc}\n")
    summary = HierarchicalMappingResult(initialization, core).summary()
    summary.update(traffic=traffic.summary(), read_s=read_done - started,
                   initialization_s=node_done - read_done, core_search_s=time.perf_counter() - node_done)
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
