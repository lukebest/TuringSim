"""Phase-3 node-block search checks (no simulator/WG or large artifacts needed)."""

from itertools import permutations
import json
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

CORE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(CORE))
sys.path.insert(0, str(CORE / "tests" / "mapper"))
from node_initialization import (expand_node_positions, initialize_node_blocks,
                                 node_search)  # noqa: E402
from placement import validate_positions  # noqa: E402
from traffic import read_traffic  # noqa: E402
from graph_check import check_graph, derive_convention  # noqa: E402


def traffic_for(cfg, pairs):
    cpp = cfg["core_grid"][0] * cfg["core_grid"][1]
    return read_traffic((f"OP p_{s}_{d}_{i} COMM {s} {d}\n"
                         for (s, d), count in pairs.items() for i in range(count)),
                        cfg["num_nodes"], cpp)


def oracle_cost(pairs, positions):
    return sum(weight * (abs(positions[src][0] - positions[dst][0]) +
                         abs(positions[src][1] - positions[dst][1]))
               for (src, dst), weight in pairs.items())


class GeometryAndSharedSearchTests(unittest.TestCase):
    def test_default_node_cost_is_unchanged_and_rectangular_spacing_is_exact(self):
        pairs = {(0, 1): 7, (1, 0): 3, (0, 3): 2}
        cells = [(0, 0), (1, 0), (0, 1), (1, 1)]
        default = node_search.CostModel(pairs, 4)
        physical = node_search.CostModel(pairs, 4, distance_weights=(3, 2), integer_weights=True)
        default.set_positions(cells)
        physical.set_positions(cells)
        self.assertEqual(default.total(), 14.0)
        self.assertEqual(physical.total(), 40)
        self.assertIs(type(default.total()), float)
        self.assertIs(type(physical.total()), int)
        self.assertEqual(physical.distance((0, 0), (1, 0)), 3)
        self.assertEqual(physical.distance((0, 0), (0, 1)), 2)
        rng = random.Random(42)
        for _ in range(40):
            u, v = rng.sample(range(4), 2)
            before = physical.total()
            delta = physical.swap_delta(u, v)
            physical.swap(u, v)
            positions = {unit: (3 * x, 2 * y) for unit, (x, y) in enumerate(physical.pos)}
            self.assertEqual(before + delta, oracle_cost(pairs, positions))
            self.assertEqual(physical.total(), before + delta)

    def test_integer_weights_do_not_lose_large_counts(self):
        count = (1 << 53) + 1
        model = node_search.CostModel({(0, 2): count, (2, 0): count + 2}, 3,
                                      distance_weights=(3, 2), integer_weights=True)
        model.set_positions([(0, 0), (1, 0), (2, 0)])
        self.assertEqual(model.total(), (2 * count + 2) * 6)
        self.assertEqual(model.swap_delta(0, 1), -(2 * count + 2) * 3)
        self.assertIs(type(model.swap_delta(0, 1)), int)
        for count in (1.5, True, -1):
            with self.subTest(count=count), self.assertRaises(ValueError):
                node_search.CostModel({(0, 1): count}, 2, integer_weights=True)

    def test_singleton_shapes_and_clusters_are_supported(self):
        self.assertEqual(node_search._avg_pairwise({(0, 0)}), 0)
        self.assertEqual(node_search._rect_avg(1, 1), 0)
        self.assertEqual(node_search.build_shape_library(1, 2, 2), [frozenset({(0, 0)})])
        model = node_search.CostModel({(0, 3): 3}, 4, integer_weights=True)
        result = node_search.search_placements(model, [[0], [1], [2], [3]], 2, 2,
                                               beam=4, top_k=4, sa_iters=1, strict_budget=True,
                                               logger=None, translated_centroids=True)
        self.assertEqual(result.sa_iterations, 1)
        self.assertEqual(sorted(result.best_positions), [(0, 0), (0, 1), (1, 0), (1, 1)])
        self.assertGreaterEqual(len(result.candidates), 2)

    def test_core_packing_scores_translated_centroids_in_physical_units(self):
        model = node_search.CostModel({(0, 1): 10}, 4,
                                      distance_weights=(3, 2), integer_weights=True)
        shapes = [frozenset({(0, 0)})]
        clusters = [[0], [1], [2], [3]]
        legacy = node_search.pack_clusters(clusters, shapes, 2, 2, model, beam=1)
        physical = node_search.pack_clusters(clusters, shapes, 2, 2, model, beam=1,
                                             translated_centroids=True)
        self.assertEqual(legacy[0][1], frozenset({(1, 0)}))
        self.assertEqual(physical[0][1], frozenset({(0, 1)}))

    def test_integer_search_threshold_preserves_unit_improvements(self):
        default = node_search.CostModel({(0, 1): 1}, 2)
        integer = node_search.CostModel({(0, 1): (1 << 53) + 1}, 2, integer_weights=True)
        self.assertEqual(default.epsilon, 1e-9)
        self.assertIs(type(integer.epsilon), int)
        self.assertEqual(integer.epsilon, 0)
        best = (1 << 53) + 1
        self.assertTrue(best - 1 < best - integer.epsilon)

    def test_search_validation(self):
        model = node_search.CostModel({(0, 3): 3}, 4)
        for kwargs in ({"beam": 0}, {"top_k": True}, {"sa_iters": -1}, {"seed": 1.5},
                       {"compact_factor": float("inf")}, {"se_nodes": [4]}):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                node_search.search_placements(model, [[0, 1], [2, 3]], 2, 2, logger=None, **kwargs)
        for clusters in ([], [[]], [[0, 1], [1, 3]], [[0], [1, 2, 3]]):
            with self.subTest(clusters=clusters), self.assertRaises(ValueError):
                node_search.search_placements(model, clusters, 2, 2, logger=None)


class InitializationTests(unittest.TestCase):
    def test_square_blocks_heavy_pair_improves_and_intra_cost_stays_fixed(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 2],
               "dp_attn": 2, "tp_attn": 2, "sp": 1}
        pairs = {(0, 12): 20, (12, 0): 5, (0, 3): 100, (4, 5): 10}
        traffic = traffic_for(cfg, pairs)
        result = initialize_node_blocks(traffic, cfg, beam=4, top_k=2, sa_iters=200)
        self.assertLess(result.cost_node_only, result.cost_identity)
        self.assertEqual(result.cost_node_only, oracle_cost(pairs, result.positions))
        self.assertEqual(result.identity_breakdown["intra_node"], result.node_only_breakdown["intra_node"])
        self.assertEqual(result.sa_iterations, 200)
        self.assertFalse(result.search_skipped)
        self.assertEqual(validate_positions(result.positions, 4, 2, 2, 2, 2), result.positions)
        for unit, (x, y) in result.positions.items():
            self.assertEqual((x % 2, y % 2), (unit % 4 % 2, unit % 4 // 2))
        # Four blocks are tiny enough to establish the exact reference minimum.
        cells = [(0, 0), (1, 0), (0, 1), (1, 1)]
        minimum = min(oracle_cost(pairs, expand_node_positions(nodes, 2, 2, 2, 2))
                      for nodes in permutations(cells))
        self.assertEqual(result.cost_node_only, minimum)

    def test_rectangular_blocks_favour_physically_shorter_axis(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 3]}
        pairs = {(0, 18): 10}
        result = initialize_node_blocks(traffic_for(cfg, pairs), cfg, beam=4, top_k=2, sa_iters=200)
        self.assertEqual(result.cost_identity, 50)
        self.assertEqual(result.cost_node_only, 20)
        a, b = result.node_positions[0], result.node_positions[3]
        self.assertEqual(a[0], b[0])
        self.assertEqual(abs(a[1] - b[1]), 1)

    def test_exact_endpoint_cost_overrules_surrogate_ranking(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 3]}
        pairs = {(2, 18): 7}  # right-edge bank in node 0 -> left-edge bank in node 3
        vertical = ((0, 0), (1, 0), (1, 1), (0, 1))
        horizontal = ((0, 0), (0, 1), (1, 1), (1, 0))
        surrogate = node_search.CostModel({(0, 3): 7}, 4,
                                          distance_weights=(3, 2), integer_weights=True)
        surrogate.set_positions(vertical)
        self.assertEqual(surrogate.total(), 14)
        surrogate.set_positions(horizontal)
        self.assertEqual(surrogate.total(), 21)
        fake = node_search.PlacementSearchResult(14, vertical, (vertical, horizontal), 10)
        with patch.object(node_search, "search_placements", return_value=fake) as search:
            result = initialize_node_blocks(traffic_for(cfg, pairs), cfg)
        self.assertEqual(result.candidate_costs, (21, 28, 7))
        self.assertEqual(result.node_positions, horizontal)
        self.assertEqual(result.selected_candidate, 2)
        self.assertEqual(search.call_args.kwargs["candidate_score"](horizontal), 7)
        self.assertTrue(search.call_args.kwargs["translated_centroids"])
        self.assertTrue(search.call_args.kwargs["strict_budget"])

    def test_identity_is_retained_if_every_candidate_is_worse(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 3]}
        pairs = {(2, 18): 7}
        worse = ((0, 0), (1, 0), (1, 1), (0, 1))
        fake = node_search.PlacementSearchResult(14, worse, (worse,), 1)
        with patch.object(node_search, "search_placements", return_value=fake):
            result = initialize_node_blocks(traffic_for(cfg, pairs), cfg)
        self.assertEqual(result.cost_node_only, result.cost_identity)
        self.assertEqual(result.selected_candidate, 0)

    def test_empty_local_only_single_node_and_degenerate_grids(self):
        for cfg, pairs in (({"num_nodes": 1, "node_grid": [1, 1], "core_grid": [1, 1]}, {}),
                           ({"num_nodes": 1, "node_grid": [1, 1], "core_grid": [2, 3]}, {(0, 5): 3}),
                           ({"num_nodes": 3, "node_grid": [1, 3], "core_grid": [1, 2]}, {(0, 1): 2})):
            with self.subTest(cfg=cfg), patch.object(node_search, "search_placements") as search:
                result = initialize_node_blocks(traffic_for(cfg, pairs), cfg)
                search.assert_not_called()
                self.assertTrue(result.search_skipped)
                self.assertEqual(result.cost_node_only, result.cost_identity)
                self.assertEqual(result.sa_iterations, 0)
        cfg = {"num_nodes": 3, "node_grid": [1, 3], "core_grid": [1, 1]}
        result = initialize_node_blocks(traffic_for(cfg, {(0, 2): 4}), cfg, beam=2, top_k=1, sa_iters=30)
        self.assertLessEqual(result.cost_node_only, result.cost_identity)

    def test_determinism_and_no_input_mutation(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [1, 2]}
        traffic = traffic_for(cfg, {(0, 6): 5, (3, 4): 7})
        original = json.dumps(cfg, sort_keys=True)
        first = initialize_node_blocks(traffic, cfg, beam=4, top_k=2, sa_iters=101, seed=7)
        second = initialize_node_blocks(traffic, cfg, beam=4, top_k=2, sa_iters=101, seed=7)
        self.assertEqual(first, second)
        self.assertEqual(first.sa_iterations, 101)
        self.assertEqual(json.dumps(cfg, sort_keys=True), original)
        self.assertEqual(dict(traffic.units.items()), {(0, 6): 5, (3, 4): 7})

    def test_invalid_inputs_fail_even_without_inter_node_traffic(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [1, 2]}
        traffic = traffic_for(cfg, {})
        for kwargs in ({"beam": 0}, {"top_k": True}, {"sa_iters": -1}, {"sa_iters": 0.5},
                       {"compact_factor": float("nan")}, {"seed": False}):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                initialize_node_blocks(traffic, cfg, **kwargs)
        for change in ({"core_grid": [2, 2]}, {"node_grid": [1, 3]}, {"sp": 1},
                       {"dp_attn": 2, "tp_attn": 1, "sp": 1},
                       {"dp_attn": True, "tp_attn": 4, "sp": 1},
                       {"n_redundant_shared_exp": 3}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                initialize_node_blocks(traffic, {**cfg, **change})

    def test_invalid_node_positions_are_rejected(self):
        for nodes in (((0, 0), (0, 0), (0, 1), (1, 1)),
                      ((0.0, 0), (1, 0), (0, 1), (1, 1)),
                      ((-1, 0), (1, 0), (0, 1), (1, 1)), ((0, 0), (1, 0))):
            with self.subTest(nodes=nodes), self.assertRaises(ValueError):
                expand_node_positions(nodes, 2, 2, 2, 3)


class CLIAndMapperTests(unittest.TestCase):
    def test_initializer_and_mapper_work_from_another_directory(self):
        with tempfile.TemporaryDirectory(prefix="core_node_init_") as folder:
            work = Path(folder)
            cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 2]}
            system = work / "system.json"
            dag = work / "input.dag"
            system.write_text(json.dumps({"decode": cfg}), encoding="utf-8")
            dag.write_text("DAG_IDS 1\nOP x COMM 0 12\nOP y COMM 0 3\n", encoding="utf-8")
            command = [sys.executable, str(CORE / "node_initialization.py"),
                       "--dag", str(dag), "--system_config", str(system),
                       "--beam", "4", "--top_k", "2", "--sa_iters", "100"]
            completed = subprocess.run(command, cwd=work, capture_output=True, text=True, timeout=30)
            self.assertEqual(completed.returncode, 0, completed.stderr)
            summary = json.loads(completed.stdout)
            self.assertLess(summary["cost_node_only"], summary["cost_identity"])
            self.assertFalse(summary["core_order_optimized"])
            nodes = [tuple(summary["node_positions"][str(node)]) for node in range(4)]
            positions = expand_node_positions(nodes, 2, 2, 2, 2)
            mapping = work / "mapping.json"
            mapping.write_text(json.dumps({"positions": positions}), encoding="utf-8")
            graph = work / "graph"
            completed = subprocess.run([sys.executable, str(CORE / "topology_mapper.py"),
                                        "--system_config", str(system), "--mapping", str(mapping),
                                        "--out", str(graph)], cwd=work, capture_output=True,
                                       text=True, timeout=30)
            self.assertEqual(completed.returncode, 0, completed.stderr)
            conv = derive_convention(CORE.parents[1] / "noc-simulator" / "data" / "Mesh4x4")
            self.assertEqual(check_graph(graph, 4, 2, 2, 2, 2, "MeshCore", conv, positions=positions), (16, 24))
            self.assertEqual(dag.read_text(), "DAG_IDS 1\nOP x COMM 0 12\nOP y COMM 0 3\n")


if __name__ == "__main__":
    unittest.main(verbosity=2)
