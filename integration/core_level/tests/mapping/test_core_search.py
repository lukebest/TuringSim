"""Fixed-budget core refinement tests; no large trace or simulator is required."""

from collections import Counter
from copy import deepcopy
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
import core_search  # noqa: E402
from core_search import optimize_hierarchical_mapping, refine_core_positions  # noqa: E402
from node_initialization import expand_node_positions  # noqa: E402
from placement import validate_positions  # noqa: E402
from traffic import DAGTraffic, PacketHopCostModel, PackedTraffic  # noqa: E402
from graph_check import check_graph, derive_convention  # noqa: E402


def make_traffic(cfg, pairs):
    nodes = cfg["num_nodes"]
    cpp = cfg["core_grid"][0] * cfg["core_grid"][1]
    units = PackedTraffic.from_pairs(nodes * cpp, pairs.items())
    node_pairs = Counter()
    intra = inter = self_packets = 0
    for (src, dst), count in pairs.items():
        if src == dst:
            self_packets += count
        if src // cpp == dst // cpp:
            intra += count
        else:
            inter += count
            node_pairs[(src // cpp, dst // cpp)] += count
    return DAGTraffic(units, PackedTraffic.from_pairs(nodes, node_pairs.items()), nodes, cpp,
                      units.total_packets, 0, 0, 0, True, intra, inter, self_packets)


def identity(cfg):
    nr, nc = cfg["node_grid"]
    cr, cc = cfg["core_grid"]
    blocks = [(node % nc, node // nc) for node in range(cfg["num_nodes"])]
    return expand_node_positions(blocks, nr, nc, cr, cc)


def oracle(pairs, positions):
    return sum(count * (abs(positions[src][0] - positions[dst][0]) +
                        abs(positions[src][1] - positions[dst][1]))
               for (src, dst), count in pairs.items())


class CoreSearchTests(unittest.TestCase):
    def test_single_node_heavy_pair_matches_exhaustive_optimum(self):
        cfg = {"num_nodes": 1, "node_grid": [1, 1], "core_grid": [2, 2]}
        pairs = {(0, 3): 10, (3, 0): 7}
        positions = identity(cfg)
        result = refine_core_positions(make_traffic(cfg, pairs), cfg, positions,
                                       rounds=4, swaps_per_node=40)
        minimum = min(oracle(pairs, dict(enumerate(cells))) for cells in permutations(positions.values()))
        self.assertEqual(result.cost_initial, 34)
        self.assertEqual(result.cost_final, minimum)
        self.assertEqual(result.cost_final, 17)
        self.assertEqual(result.proposed_swaps, 160)
        self.assertEqual(result.cost_final, oracle(pairs, result.positions))

    def test_inter_node_traffic_alone_moves_units_to_facing_boundaries(self):
        cfg = {"num_nodes": 2, "node_grid": [1, 2], "core_grid": [1, 2]}
        pairs = {(0, 3): 10, (3, 0): 4}
        result = refine_core_positions(make_traffic(cfg, pairs), cfg, identity(cfg),
                                       rounds=3, swaps_per_node=20)
        self.assertEqual(result.cost_initial, 42)
        self.assertEqual(result.cost_final, 14)
        self.assertEqual(result.positions[0], (1, 0))
        self.assertEqual(result.positions[3], (2, 0))
        self.assertEqual(result.final_breakdown["intra_node"], 0)
        self.assertEqual(result.final_breakdown["inter_node"], 14)
        self.assertEqual(result.node_positions, ((0, 0), (1, 0)))

    def test_every_proposal_is_same_node_and_each_node_receives_its_budget(self):
        cfg = {"num_nodes": 3, "node_grid": [1, 3], "core_grid": [1, 2]}
        pairs = {(0, 5): 7, (1, 3): 3, (2, 4): 5}
        original = PacketHopCostModel.swap_delta
        counts = Counter()

        def check_pair(model, u, v):
            self.assertEqual(u // 2, v // 2)
            self.assertNotEqual(u, v)
            counts[u // 2] += 1
            return original(model, u, v)

        with patch.object(PacketHopCostModel, "swap_delta", check_pair):
            result = refine_core_positions(make_traffic(cfg, pairs), cfg, identity(cfg),
                                           rounds=3, swaps_per_node=7)
        self.assertEqual(result.proposed_swaps, 3 * 3 * 7)
        self.assertEqual(result.temperature_samples, 3)  # one calibration sample per two-unit node
        self.assertEqual(counts, {0: 22, 1: 22, 2: 22})
        self.assertEqual([round_["proposed_swaps"] for round_ in result.round_stats], [21, 21, 21])
        self.assertEqual([round_["greedy"] for round_ in result.round_stats], [False, False, True])

    def test_coupled_random_search_rounds_match_oracle_and_preserve_blocks(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 3]}
        rng = random.Random(4)
        pairs = {(src, dst): rng.randrange(1, 10) for src in range(24) for dst in range(24)
                 if rng.random() < 0.18}
        blocks = ((1, 1), (0, 0), (1, 0), (0, 1))
        positions = expand_node_positions(blocks, 2, 2, 2, 3)
        before = deepcopy(positions)
        original_delta = PacketHopCostModel.swap_delta
        original_swap = PacketHopCostModel.swap

        def checked_delta(model, u, v):
            delta = original_delta(model, u, v)
            current = dict(enumerate(model.positions))
            proposed = dict(current)
            proposed[u], proposed[v] = proposed[v], proposed[u]
            self.assertEqual(delta, oracle(pairs, proposed) - oracle(pairs, current))
            return delta

        def checked_swap(model, u, v):
            original_swap(model, u, v)
            self.assertEqual(model.total(), oracle(pairs, model.positions))

        with patch.object(PacketHopCostModel, "swap_delta", checked_delta), \
                patch.object(PacketHopCostModel, "swap", checked_swap):
            result = refine_core_positions(make_traffic(cfg, pairs), cfg, positions,
                                           rounds=4, swaps_per_node=20, seed=7)
        self.assertEqual(positions, before)
        self.assertEqual(result.node_positions, blocks)
        self.assertEqual(validate_positions(result.positions, 4, 2, 2, 2, 3), result.positions)
        for unit, (x, y) in result.positions.items():
            self.assertEqual((x // 3, y // 2), blocks[unit // 6])
        self.assertEqual(result.cost_final, oracle(pairs, result.positions))
        self.assertLessEqual(result.cost_final, result.cost_initial)
        self.assertLessEqual(result.cost_final, result.cost_node_only)
        bests = [round_["best_cost"] for round_ in result.round_stats]
        self.assertEqual(bests, sorted(bests, reverse=True))

    def test_determinism_and_checkpoint_can_keep_initial_order(self):
        cfg = {"num_nodes": 1, "node_grid": [1, 1], "core_grid": [1, 3]}
        pairs = {(0, 1): 3, (0, 2): 3}
        initial = {0: (1, 0), 1: (0, 0), 2: (2, 0)}  # center hub is already optimal
        traffic = make_traffic(cfg, pairs)
        first = refine_core_positions(traffic, cfg, initial, rounds=5, swaps_per_node=40, seed=21)
        second = refine_core_positions(traffic, cfg, initial, rounds=5, swaps_per_node=40, seed=21)
        self.assertEqual(first, second)
        self.assertEqual(first.positions, initial)
        self.assertEqual(first.cost_final, first.cost_initial)
        self.assertLess(first.cost_initial, first.cost_node_only)
        self.assertTrue(any(round_["accepted_swaps"] for round_ in first.round_stats))

    def test_better_local_identity_baseline_is_kept_on_fixed_blocks(self):
        cfg = {"num_nodes": 2, "node_grid": [1, 2], "core_grid": [1, 3]}
        blocks = ((1, 0), (0, 0))
        positions = expand_node_positions(blocks, 1, 2, 1, 3)
        positions[1], positions[2] = positions[2], positions[1]
        pairs = {(0, 1): 2}
        result = refine_core_positions(make_traffic(cfg, pairs), cfg, positions, rounds=0)
        self.assertEqual(result.node_positions, blocks)
        self.assertEqual(result.cost_initial, 4)
        self.assertEqual(result.cost_node_only, 2)
        self.assertEqual(result.cost_final, 2)

    def test_empty_self_only_single_core_and_zero_rounds_skip(self):
        cases = [({"num_nodes": 1, "node_grid": [1, 1], "core_grid": [2, 2]}, {}, 10),
                 ({"num_nodes": 1, "node_grid": [1, 1], "core_grid": [2, 2]}, {(0, 0): 5}, 10),
                 ({"num_nodes": 2, "node_grid": [1, 2], "core_grid": [1, 1]}, {(0, 1): 5}, 10),
                 ({"num_nodes": 1, "node_grid": [1, 1], "core_grid": [2, 2]}, {(0, 3): 5}, 0)]
        for cfg, pairs, rounds in cases:
            with self.subTest(cfg=cfg, rounds=rounds):
                result = refine_core_positions(make_traffic(cfg, pairs), cfg, identity(cfg), rounds=rounds)
                self.assertTrue(result.search_skipped)
                self.assertEqual(result.proposed_swaps, 0)
                self.assertEqual(result.temperature_samples, 0)
                self.assertEqual(result.positions, identity(cfg))

    def test_large_integer_costs_and_deltas_remain_exact(self):
        cfg = {"num_nodes": 1, "node_grid": [1, 1], "core_grid": [2, 2]}
        count = (1 << 63) + 1
        pairs = {(0, 3): count, (3, 0): count + 1}
        result = refine_core_positions(make_traffic(cfg, pairs), cfg, identity(cfg),
                                       rounds=3, swaps_per_node=20)
        self.assertEqual(result.cost_final, 2 * count + 1)
        self.assertEqual(result.cost_final, oracle(pairs, result.positions))
        self.assertIs(type(result.cost_final), int)

    def test_one_round_is_greedy_without_temperature_probes(self):
        cfg = {"num_nodes": 1, "node_grid": [1, 1], "core_grid": [2, 2]}
        result = refine_core_positions(make_traffic(cfg, {(0, 3): 10}), cfg, identity(cfg),
                                       rounds=1, swaps_per_node=40)
        self.assertEqual(result.temperature_samples, 0)
        self.assertTrue(result.round_stats[0]["greedy"])
        self.assertEqual(result.round_stats[0]["current_cost"], result.cost_final)
        self.assertLessEqual(result.cost_final, result.cost_initial)

    def test_invalid_inputs_fail_before_search(self):
        cfg = {"num_nodes": 2, "node_grid": [1, 2], "core_grid": [1, 2]}
        traffic = make_traffic(cfg, {})
        for kwargs in ({"rounds": -1}, {"rounds": True}, {"rounds": 1.0},
                       {"swaps_per_node": 0}, {"swaps_per_node": False}, {"seed": 1.5}):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                refine_core_positions(traffic, cfg, identity(cfg), **kwargs)
        mixed = identity(cfg)
        mixed[0], mixed[2] = mixed[2], mixed[0]
        with self.assertRaises(ValueError):
            refine_core_positions(traffic, cfg, mixed)
        with self.assertRaises(ValueError):
            refine_core_positions(traffic, {**cfg, "core_grid": [2, 2]}, identity(cfg))

    def test_corrupt_cost_delta_is_detected(self):
        cfg = {"num_nodes": 1, "node_grid": [1, 1], "core_grid": [1, 2]}
        traffic = make_traffic(cfg, {(0, 1): 2})
        with patch.object(PacketHopCostModel, "swap_delta", return_value=-1), \
                self.assertRaisesRegex(RuntimeError, "cost drift"):
            refine_core_positions(traffic, cfg, identity(cfg), rounds=1, swaps_per_node=3)

    def test_invalid_cross_node_proposal_is_rejected(self):
        cfg = {"num_nodes": 2, "node_grid": [1, 2], "core_grid": [1, 2]}
        with patch.object(core_search, "_pair", return_value=(0, 2)), \
                self.assertRaisesRegex(RuntimeError, "within-node"):
            refine_core_positions(make_traffic(cfg, {(0, 3): 4}), cfg, identity(cfg),
                                   rounds=1, swaps_per_node=1)

    def test_hierarchical_result_never_exceeds_identity_or_node_only(self):
        cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [1, 3]}
        pairs = {(0, 11): 5, (3, 8): 7, (0, 2): 10, (6, 8): 20}
        result = optimize_hierarchical_mapping(make_traffic(cfg, pairs), cfg,
                                               beam=4, top_k=2, sa_iters=100,
                                               rounds=3, swaps_per_node=30)
        self.assertLessEqual(result.core_search.cost_final, result.initialization.cost_node_only)
        self.assertLessEqual(result.core_search.cost_final, result.initialization.cost_identity)
        self.assertEqual(result.core_search.node_positions, result.initialization.node_positions)
        self.assertEqual(result.core_search.cost_final, oracle(pairs, result.positions))
        self.assertEqual(validate_positions(result.positions, 4, 2, 2, 1, 3), result.positions)


class CLIAndMapperTests(unittest.TestCase):
    def test_read_only_cli_and_mapped_mesh_from_external_directory(self):
        with tempfile.TemporaryDirectory(prefix="core_search_") as directory:
            work = Path(directory)
            cfg = {"num_nodes": 2, "node_grid": [1, 2], "core_grid": [1, 2]}
            dag = work / "input.dag"
            system = work / "system.json"
            text = "DAG_IDS 1\nOP a COMM 0 3\nOP b COMM 0 3\n"
            dag.write_text(text, encoding="utf-8")
            system.write_text(json.dumps({"decode": cfg}), encoding="utf-8")
            command = [sys.executable, str(CORE / "core_search.py"), "--dag", str(dag),
                       "--system_config", str(system), "--beam", "2", "--top_k", "1",
                       "--sa_iters", "20", "--core_rounds", "3", "--core_swaps_per_node", "20"]
            result = subprocess.run(command, cwd=work, capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            summary = json.loads(result.stdout)
            self.assertEqual(summary["cost_final"], 2)
            self.assertEqual(summary["core_search"]["proposed_swaps"], 120)
            self.assertIn("[core] round 3/3", result.stderr)
            # Validate the complete callable output against the mapper/link oracle.
            searched = optimize_hierarchical_mapping(make_traffic(cfg, {(0, 3): 2}), cfg,
                                                      beam=2, top_k=1, sa_iters=20,
                                                      rounds=3, swaps_per_node=20)
            mapping = work / "mapping.json"
            mapping.write_text(json.dumps({"positions": searched.positions}), encoding="utf-8")
            graph = work / "graph"
            completed = subprocess.run([sys.executable, str(CORE / "topology_mapper.py"),
                                        "--system_config", str(system), "--mapping", str(mapping),
                                        "--out", str(graph)], cwd=work, capture_output=True,
                                       text=True, timeout=30)
            self.assertEqual(completed.returncode, 0, completed.stderr)
            conv = derive_convention(CORE.parents[1] / "noc-simulator" / "data" / "Mesh4x4")
            self.assertEqual(check_graph(graph, 2, 1, 2, 1, 2, "MeshCore", conv,
                                         positions=searched.positions), (4, 3))
            self.assertEqual(dag.read_text(), text)


if __name__ == "__main__":
    unittest.main(verbosity=2)
