"""CLI integration: hierarchy, representative profiles, publication and reuse."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

CORE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(CORE))
from mapping_artifacts import seal
from mapping_profiles import load_profiles
from placement import validate_mapping
from traffic import DAGTraffic, PackedTraffic, PacketHopCostModel, read_dag_traffic


class MappingIntegrationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="mapping_phase5_")
        self.root = Path(self.temp.name)
        self.cfg = {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 2]}
        self.system = self.root / "system.json"
        self.system.write_text(json.dumps({"decode": self.cfg}))
        self.dag = self.root / "traffic.dag"
        pairs = [(n * 4, n * 4 + 3) for n in range(4)] * 8 + [(0, 15), (4, 11)] * 4
        self.dag.write_text("DAG_IDS 1\n" + "".join(
            f"OP {i} COMM {s} {t}\n" for i, (s, t) in enumerate(pairs)))
        self.out = self.root / "mapping.json"
        self.graph = self.root / "Cores16"
        self.base = ["--dag", str(self.dag), "--system_config", str(self.system),
                     "--out", str(self.out), "--beam", "4", "--top_k", "2",
                     "--sa_iters", "60", "--core_rounds", "3",
                     "--core_swaps_per_node", "20"]

    def tearDown(self):
        self.temp.cleanup()

    def call(self, script, args, success=True):
        result = subprocess.run([sys.executable, str(CORE / script), *args],
                                capture_output=True, text=True)
        if success:
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        return result

    def optimize(self, extra=()):
        self.call("mapping_optimizer.py", [*self.base, *extra])
        return json.loads(self.out.read_text())

    def map_args(self, mapping=True):
        args = ["--system_config", str(self.system), "--out", str(self.graph)]
        return args + (["--mapping", str(self.out)] if mapping else [])

    def test_hierarchy_costs_budget_graph_and_determinism(self):
        doc = self.optimize()
        pos = validate_mapping(doc, 4, 2, 2, 2, 2)
        model = PacketHopCostModel(read_dag_traffic(self.dag, 4, 4).units, cores_per_node=4)
        model.set_positions(pos)
        self.assertEqual(model.total(), doc["search"]["cost_final"])
        self.assertLessEqual(model.total(), doc["search"]["cost_node_only"])
        self.assertLess(model.total(), doc["search"]["cost_identity"])
        self.assertEqual(doc["search"]["core_search"]["proposed_swaps"], 240)
        before = self.out.read_bytes(), self.out.with_suffix(".svg").read_bytes()
        self.optimize()
        self.assertEqual(before, (self.out.read_bytes(), self.out.with_suffix(".svg").read_bytes()))
        self.assertEqual(before[1].count(b'class="node-block"'), 4)
        self.call("topology_mapper.py", self.map_args())
        self.call("topology_mapper.py", [*self.map_args(), "--check_reuse"])
        sys.path.insert(0, str(CORE / "tests" / "mapper"))
        from graph_check import check_graph, derive_convention
        conv = derive_convention(CORE.parents[1] / "noc-simulator" / "data" / "Mesh4x4")
        self.assertEqual(check_graph(self.graph, 4, 2, 2, 2, 2, "MeshCore", conv,
                                     positions=pos), (16, 24))

    def test_mapping_reuse_and_stale_inputs(self):
        self.optimize()
        self.call("mapping_optimizer.py", [*self.base, "--check_reuse"])
        self.call("mapping_optimizer.py", [*self.base, "--seed", "43", "--check_reuse"], False)
        old = self.dag.read_text()
        self.dag.write_text(old + "# changed\n")
        self.call("mapping_optimizer.py", [*self.base, "--check_reuse"], False)
        self.dag.write_text(old)
        self.cfg["n_redundant_shared_exp"] = 2
        self.system.write_text(json.dumps({"decode": self.cfg}))
        self.call("mapping_optimizer.py", [*self.base, "--check_reuse"], False)

    def test_mapping_tamper_and_legacy_rejected(self):
        doc = self.optimize()
        svg = self.out.with_suffix(".svg")
        svg.write_text(svg.read_text() + "<!-- edited -->")
        self.call("mapping_optimizer.py", [*self.base, "--check_reuse"], False)
        self.optimize()
        doc["positions"]["0"] = doc["positions"]["1"]
        self.out.write_text(json.dumps(doc))
        self.call("mapping_optimizer.py", [*self.base, "--check_reuse"], False)
        self.out.write_text(json.dumps({"placeholder": True, "positions": {}}))
        self.call("mapping_optimizer.py", [*self.base, "--check_reuse"], False)

    def test_graph_changed_or_wrong_mapping_mode_rejected(self):
        self.optimize()
        self.call("topology_mapper.py", self.map_args())
        self.call("topology_mapper.py", [*self.map_args(False), "--check_reuse"], False)
        self.graph.write_text(self.graph.read_text() + "# changed\n")
        self.call("topology_mapper.py", [*self.map_args(), "--check_reuse"], False)
        self.call("topology_mapper.py", self.map_args(False))
        self.call("topology_mapper.py", [*self.map_args(False), "--check_reuse"])
        Path(str(self.graph) + ".mapping_manifest.json").unlink()
        self.call("topology_mapper.py", [*self.map_args(False), "--check_reuse"], False)

    def test_failure_preserves_published_mapping(self):
        self.optimize()
        previous = self.out.read_bytes(), self.out.with_suffix(".svg").read_bytes()
        self.dag.write_text("OP bad COMM 0 99\n")
        self.call("mapping_optimizer.py", self.base, False)
        self.assertEqual(previous, (self.out.read_bytes(), self.out.with_suffix(".svg").read_bytes()))
        self.assertFalse(list(self.root.glob(".mapping_*")))

    def test_profiles_packet_weighted_and_equal_workload(self):
        second = self.root / "second.dag"
        second.write_text("OP only COMM 0 15\n")
        profiles = [(self.dag, self.system, "decode"), (second, self.system, "decode")]
        _, packet, details, den = load_profiles(profiles, "packet_weighted", logger=lambda _: None)
        self.assertEqual(packet.packet_count, 41)
        self.assertEqual(den, 1)
        _, equal, details, den = load_profiles(profiles, "equal_workload", logger=lambda _: None)
        self.assertEqual(equal.packet_count, 80)
        self.assertEqual(den, 80)
        self.assertEqual([d["integer_weight_multiplier"] for d in details], [1, 40])
        doc = self.optimize(["--profile", str(second), str(self.system), "decode",
                             "--traffic_mode", "equal_workload"])
        self.assertEqual(doc["objective_denominator"], 80)
        self.assertEqual(len(doc["profiles"]), 2)
        self.call("mapping_optimizer.py", [*self.base, "--profile", str(second),
                  str(self.system), "decode", "--traffic_mode", "equal_workload", "--check_reuse"])

    def test_profile_mismatch_and_duplicates(self):
        self.call("mapping_optimizer.py", [*self.base, "--profile", str(self.dag),
                  str(self.system), "decode"], False)
        other = self.root / "other.json"
        other.write_text(json.dumps({"decode": {**self.cfg, "core_grid": [1, 4]}}))
        second = self.root / "second.dag"
        second.write_text("OP only COMM 0 15\n")
        self.call("mapping_optimizer.py", [*self.base, "--profile", str(second),
                  str(other), "decode"], False)

    def test_named_numeric_and_empty_profiles(self):
        self.dag.write_text("OP one COMM 0 3\nOP two COMPUTE 5\nDEP two one\n")
        doc = self.optimize()
        self.assertEqual(doc["profiles"][0]["traffic"]["packets"], 1)
        self.dag.write_text("OP one COMPUTE 5\n")
        doc = self.optimize()
        self.assertEqual(doc["search"]["cost_final"], 0)
        self.assertTrue(doc["search"]["core_search"]["search_skipped"])

    def test_zero_rounds_and_invalid_controls(self):
        doc = self.optimize(["--core_rounds", "0"])
        self.assertEqual(doc["search"]["cost_final"], doc["search"]["cost_node_only"])
        for option, value in (("--core_rounds", "-1"), ("--core_swaps_per_node", "0"),
                              ("--compact_factor", "nan"), ("--se_weight", "2")):
            with self.subTest(option=option):
                self.call("mapping_optimizer.py", [*self.base, option, value], False)

    def test_output_cannot_overwrite_inputs(self):
        previous = self.dag.read_bytes()
        self.call("mapping_optimizer.py", [*self.base, "--out", str(self.dag)], False)
        self.assertEqual(previous, self.dag.read_bytes())
        self.call("mapping_optimizer.py", [*self.base, "--out", str(self.root / "mapping.svg")], False)

    def test_changed_source_fingerprint_rejected(self):
        doc = self.optimize()
        doc.pop("integrity")
        doc["request"]["optimizer_sha256"] = "outdated source digest"
        self.out.write_text(json.dumps(seal(doc)))
        self.call("mapping_optimizer.py", [*self.base, "--check_reuse"], False)

    def test_equal_workload_overflow_is_explicit(self):
        second = self.root / "second.dag"
        second.write_text("OP only COMM 0 3\n")
        def dataset(count):
            return DAGTraffic(PackedTraffic.from_pairs(16, [((0, 3), count)]),
                              PackedTraffic.from_pairs(4, []), 4, 4, count,
                              0, 0, 0, False, count, 0, 0)
        with patch("mapping_profiles.read_dag_traffic",
                   side_effect=[dataset((1 << 40) + 1), dataset((1 << 40) + 3)]):
            with self.assertRaisesRegex(ValueError, "uint64"):
                load_profiles([(self.dag, self.system, "decode"),
                               (second, self.system, "decode")], "equal_workload",
                              logger=lambda _: None)


if __name__ == "__main__":
    unittest.main()
