"""Streaming traffic and exact packet-hop cost tests, without a simulator run.

Run from anywhere: python integration/core_level/tests/mapping/test_traffic.py
"""

from collections import Counter
import io
import json
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import tracemalloc
import unittest

CORE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(CORE))
from traffic import (PacketHopCostModel, PackedTraffic, read_dag_traffic,
                     read_traffic, UINT64_MAX)  # noqa: E402


PAIRS = {(0, 1): 3, (1, 0): 2, (0, 2): 4, (3, 1): 1, (2, 2): 2}


def dag_lines(pairs=PAIRS):
    for (src, dst), count in pairs.items():
        for packet in range(count):
            yield f"OP packet_{src}_{dst}_{packet} COMM {src} {dst}\n"


def independent_cost(pairs, positions):
    return sum(count * (abs(positions[src][0] - positions[dst][0]) +
                        abs(positions[src][1] - positions[dst][1]))
               for (src, dst), count in pairs.items())


class ReaderTests(unittest.TestCase):
    def test_hand_derived_unit_node_and_self_counts(self):
        traffic = read_traffic(dag_lines(), 2, 2)
        self.assertEqual(dict(traffic.units.items()), PAIRS)
        self.assertEqual(dict(traffic.nodes.items()), {(0, 1): 4, (1, 0): 1})
        self.assertEqual(traffic.packet_count, 12)
        self.assertEqual(traffic.op_count, 12)
        self.assertEqual(traffic.intra_node_packets, 7)  # includes self packets
        self.assertEqual(traffic.inter_node_packets, 5)
        self.assertEqual(traffic.self_packets, 2)
        self.assertEqual(traffic.units.weight(0, 1), 3)
        self.assertEqual(traffic.units.weight(1, 3), 0)
        self.assertEqual(traffic.units.buffer_bytes, 5 * 16)
        self.assertEqual(traffic.nodes.buffer_bytes, 2 * 16)
        self.assertGreaterEqual(traffic.units.storage_bytes, traffic.units.buffer_bytes)

    def test_named_and_numeric_formats_have_identical_traffic(self):
        records = list(dag_lines()) + ["OP comp COMPUTE 5\n", "OP sync BARRIER\n"]
        named = read_traffic(iter([*records, "DEP comp packet_0_1_0\n", "DEP sync comp\n"]), 2, 2)
        numeric = read_traffic(iter(["DAG_IDS 1\n", *records, "DEPID 12 0\n", "DEPID 13 12\n"]), 2, 2)
        self.assertEqual(dict(named.units.items()), dict(numeric.units.items()))
        self.assertEqual(dict(named.nodes.items()), dict(numeric.nodes.items()))
        self.assertFalse(named.numeric_ids)
        self.assertTrue(numeric.numeric_ids)
        for traffic in (named, numeric):
            self.assertEqual(traffic.op_count, 14)
            self.assertEqual(traffic.compute_ops, 1)
            self.assertEqual(traffic.barrier_ops, 1)
            self.assertEqual(traffic.dependency_lines, 2)

    def test_noncontiguous_nodes_and_inactive_units_keep_original_ids(self):
        traffic = read_traffic(iter(["OP a COMM 1 8\n", "OP b COMM 9 0\n"]), 5, 2)
        self.assertEqual(traffic.units.size, 10)
        self.assertEqual(traffic.nodes.size, 5)
        self.assertEqual(dict(traffic.nodes.items()), {(0, 4): 1, (4, 0): 1})
        self.assertEqual(traffic.nodes.weight(1, 4), 0)
        self.assertEqual(traffic.intra_node_packets, 0)
        self.assertEqual(traffic.inter_node_packets, 2)

    def test_whitespace_comments_crlf_and_packet_suffixes(self):
        text = ("\r\n  # comment\r\n\tOP transfer#0 COMM 0 1\r\n"
                " OP transfer#1\tCOMM\t0\t1\r\nOP transfer#2 COMM 0 1\r\n"
                " OP c COMPUTE 0\r\n OP b BARRIER\r\n DEP b c\r\n")
        traffic = read_traffic(io.StringIO(text), 1, 2)
        self.assertEqual(dict(traffic.units.items()), {(0, 1): 3})
        self.assertEqual(traffic.packet_count, 3)
        self.assertEqual(traffic.compute_ops, 1)
        self.assertEqual(traffic.barrier_ops, 1)

    def test_compute_only_and_empty_inputs_are_valid(self):
        for text, ops in (("", 0), ("# only comment\n\n", 0), ("DAG_IDS 1\n", 0),
                          ("OP c COMPUTE 7\nOP b BARRIER\nDEP b c\n", 2)):
            with self.subTest(text=text):
                traffic = read_traffic(io.StringIO(text), 1, 1)
                self.assertEqual(traffic.packet_count, 0)
                self.assertEqual(traffic.op_count, ops)
                self.assertEqual(len(traffic.units), 0)
                self.assertEqual(len(traffic.nodes), 0)
                model = PacketHopCostModel(traffic.units)
                model.set_positions([(0, 0)])
                self.assertEqual(model.total(), 0)
                self.assertEqual(model.swap_delta(0, 0), 0)

    def test_no_uid_deduplication_or_dependency_graph_is_retained(self):
        # Numeric labels may repeat. Dependency resolution is deliberately NOT this reader's job.
        text = ("DAG_IDS 1\nOP same COMM 0 1\nOP same COMM 0 1\n"
                "DEPID 1 999999\nDEPID 1 0 0 0\n")
        traffic = read_traffic(io.StringIO(text), 1, 2)
        self.assertEqual(traffic.packet_count, 2)
        self.assertEqual(traffic.units.weight(0, 1), 2)
        self.assertEqual(traffic.dependency_lines, 2)

    def test_iterator_consumed_once_without_bulk_reads(self):
        class OnePass:
            def __init__(self):
                self.calls = 0

            def __iter__(self):
                self.calls += 1
                if self.calls > 1:
                    raise AssertionError("reader restarted its input")
                return dag_lines()

            def read(self, *args):
                raise AssertionError("bulk read is forbidden")

            readlines = read

        source = OnePass()
        self.assertEqual(read_traffic(source, 2, 2).packet_count, 12)
        self.assertEqual(source.calls, 1)

    def test_repeated_operations_do_not_grow_retained_storage(self):
        peaks = []
        for count in (3_000, 30_000):
            tracemalloc.start()
            try:
                traffic = read_traffic((f"OP unique_name_{i} COMM 0 1\n" for i in range(count)), 1, 2)
                _, peak = tracemalloc.get_traced_memory()
            finally:
                tracemalloc.stop()
            peaks.append(peak)
            self.assertEqual(traffic.packet_count, count)
            self.assertEqual(traffic.units.buffer_bytes, 16)
            self.assertEqual(traffic.nodes.buffer_bytes, 0)
        self.assertLess(peaks[1], peaks[0] + 128 * 1024)

    def test_progress_counts_only_processed_lines(self):
        updates = []
        traffic = read_traffic(dag_lines(), 2, 2, progress=updates.append, progress_lines=3)
        self.assertEqual([record["lines"] for record in updates], [3, 6, 9])
        self.assertEqual([record["packets"] for record in updates], [3, 6, 9])
        self.assertEqual(traffic.packet_count, 12)

    def test_reject_malformed_or_out_of_range_endpoints_with_line_number(self):
        for record in ("OP a COMM 0", "OP a COMM", "OP a COMM 0 1 extra",
                       "OP a COMM -1 0", "OP a COMM 0 4", "OP a COMM 4 0",
                       "OP a COMM 0.0 1", "OP a COMM x 1", "OP a COMM 0 1_0",
                       "OP a COMM true 1"):
            with self.subTest(record=record), self.assertRaisesRegex(ValueError, "fixture.dag:2:"):
                read_traffic(iter(["# header\n", record + "\n"]), 2, 2, source="fixture.dag")

    def test_reject_bad_headers_and_mixed_dependency_formats(self):
        for text in ("DAG_IDS 2\n", "DAG_IDS 1 extra\n", "DAG_IDS\n",
                     "DAG_IDS 1\nDAG_IDS 1\n", "OP b BARRIER\nDAG_IDS 1\n",
                     "DEP a b\nDAG_IDS 1\n", "DAG_IDS 1\nDEP a b\n", "DEPID 1 0\n",
                     "DEP\n", "DAG_IDS 1\nDEPID\n"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                read_traffic(io.StringIO(text), 1, 2)

    def test_reject_unknown_records_and_bad_operation_forms(self):
        for text in ("OP a ADD 2", "OP", "OP a", "IGNORED 0 1", "OP a BARRIER extra",
                     "OP a COMPUTE", "OP a COMPUTE -1", "OP a COMPUTE 1.2",
                     "OP a COMPUTE 0 extra", f"OP a COMPUTE {1 << 63}"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                read_traffic(io.StringIO(text), 1, 2)

    def test_reject_invalid_dimensions(self):
        for nodes, cores in ((0, 2), (2, 0), (-1, 2), (True, 2), (2, 2.0), (1, (1 << 32) + 1)):
            with self.subTest(nodes=nodes, cores=cores), self.assertRaises(ValueError):
                read_traffic(iter([]), nodes, cores)
        with self.assertRaises(ValueError):
            read_traffic(iter([]), 1, 1, progress_lines=0)


class CostTests(unittest.TestCase):
    def make_model(self, pairs=PAIRS, size=4, cores=2):
        model = PacketHopCostModel(PackedTraffic.from_pairs(size, pairs.items()), cores)
        model.set_positions([(unit, 0) for unit in range(size)])
        return model

    def test_hand_derived_total_breakdown_and_swap_deltas(self):
        model = self.make_model()
        self.assertEqual(model.total(), 15)
        self.assertEqual(model.breakdown(), {"total": 15, "intra_node": 5, "inter_node": 10})
        self.assertEqual(model.swap_delta(0, 1), -3)
        self.assertEqual(model.swap_delta(2, 3), 3)
        self.assertEqual(model.buffer_bytes, 5 * 8 + 8 * 12)
        model.swap(0, 1)
        self.assertEqual(model.total(), 12)
        self.assertEqual(model.swap_delta(0, 1), 3)
        model.swap(0, 1)
        self.assertEqual(model.total(), 15)

    def test_incoming_outgoing_mutual_and_self_traffic(self):
        for pairs in ({(2, 0): 4}, {(0, 2): 4}, {(0, 1): 7, (1, 0): 9}, {(0, 0): 11}):
            model = self.make_model(pairs)
            before = model.total()
            delta = model.swap_delta(0, 1)
            model.swap(0, 1)
            self.assertEqual(before + delta, independent_cost(pairs, model.positions))
            self.assertEqual(model.total(), before + delta)
        self.assertEqual(self.make_model({(0, 0): 11}).buffer_bytes, 5 * 8)

    def test_random_directed_swaps_match_full_recomputation(self):
        rng = random.Random(42)
        for size, cores in ((1, 1), (2, 1), (4, 2), (12, 3)):
            pairs = {(src, dst): rng.randrange(1, 30) for src in range(size) for dst in range(size)
                     if rng.random() < 0.6}
            model = self.make_model(pairs, size, cores)
            cells = [(unit % 4, unit // 4) for unit in range(size)]
            rng.shuffle(cells)
            model.set_positions(cells)
            running_cost = independent_cost(pairs, cells)
            for _ in range(200):
                u, v = rng.randrange(size), rng.randrange(size)
                before = model.positions
                delta = model.swap_delta(u, v)
                self.assertEqual(model.positions, before, "evaluating a proposal must not mutate placement")
                proposal = list(before)
                proposal[u], proposal[v] = proposal[v], proposal[u]
                self.assertEqual(running_cost + delta, independent_cost(pairs, proposal))
                if rng.random() < 0.7:  # include uphill/accepted and rejected proposals
                    model.swap(u, v)
                    running_cost += delta
                self.assertEqual(model.total(), running_cost)
                self.assertEqual(model.breakdown()["total"], running_cost)

    def test_rectangular_2d_positions_and_defensive_copy(self):
        model = self.make_model()
        positions = {0: [0, 0], 1: [2, 1], 2: [3, 0], 3: [5, 1]}
        model.set_positions(positions)
        expected = independent_cost(PAIRS, positions)
        positions[0][0] = 100
        self.assertEqual(model.total(), expected)
        self.assertEqual(model.positions[0], (0, 0))

    def test_counts_and_costs_above_float_and_signed_64bit_limits_are_exact(self):
        count = (1 << 53) + 1
        model = self.make_model({(0, 2): count, (2, 0): count + 2})
        self.assertEqual(model.total(), (2 * count + 2) * 2)
        self.assertEqual(model.swap_delta(0, 1), -(2 * count + 2))
        maximum = self.make_model({(0, 2): UINT64_MAX})
        self.assertEqual(maximum.total(), UINT64_MAX * 2)
        self.assertIs(type(maximum.total()), int)

    def test_weighted_pair_aggregation_and_capacity_checks(self):
        traffic = PackedTraffic.from_pairs(2, [((0, 1), 5), ((0, 1), 7)])
        self.assertEqual(dict(traffic.items()), {(0, 1): 12})
        for pairs in ([((0, 1), 0)], [((0, 1), -1)], [((0, 1), 1.0)], [((0, 1), True)],
                      [((0, 2), 1)], [((-1, 0), 1)], [((0, 1), UINT64_MAX + 1)],
                      [((0, 1), UINT64_MAX), ((0, 1), 1)]):
            with self.subTest(pairs=pairs), self.assertRaises(ValueError):
                PackedTraffic.from_pairs(2, pairs)
        for endpoint in (-1, 2, True):
            with self.subTest(endpoint=endpoint), self.assertRaises(ValueError):
                traffic.weight(endpoint, 1)

    def test_packed_keys_keep_full_unsigned_32bit_endpoints(self):
        maximum_id = (1 << 32) - 1
        expected = {(0, maximum_id): 2, (maximum_id, 0): 3, (maximum_id, maximum_id): 4}
        traffic = PackedTraffic.from_pairs(1 << 32, expected.items())
        self.assertEqual(dict(traffic.items()), expected)
        self.assertEqual(traffic.weight(maximum_id, 0), 3)
        self.assertEqual(traffic.weight(maximum_id, maximum_id), 4)
        self.assertEqual(traffic.total_packets, 9)
        self.assertEqual(traffic.buffer_bytes, 48)
        for size, packed in ((0, {}), ((1 << 32) + 1, {}), (2, {-1: 1}),
                             (2, {True: 1}), (2, {2: 1}), (2, {1: 0}),
                             (2, {1: UINT64_MAX + 1})):
            with self.subTest(size=size, packed=packed), self.assertRaises(ValueError):
                PackedTraffic(size, packed)

    def test_missing_invalid_positions_and_swap_ids_fail(self):
        traffic = PackedTraffic.from_pairs(2, [((0, 1), 1)])
        model = PacketHopCostModel(traffic)
        for action in (model.total, model.breakdown, lambda: model.swap_delta(0, 1), lambda: model.swap(0, 1)):
            with self.assertRaisesRegex(ValueError, "set_positions"):
                action()
        for positions in (None, [], [(0, 0)], [(0, 0), (0, 0)], [(0.0, 0), (1, 0)],
                          [(-1, 0), (1, 0)], [(False, 0), (1, 0)], {"0": (0, 0), "1": (1, 0)}):
            with self.subTest(positions=positions), self.assertRaises(ValueError):
                model.set_positions(positions)
        model.set_positions([(0, 0), (1, 0)])
        for u, v in ((-1, 0), (0, 2), (True, 1), (0, 1.0)):
            with self.subTest(u=u, v=v), self.assertRaises(ValueError):
                model.swap_delta(u, v)
        with self.assertRaises(ValueError):
            PacketHopCostModel(traffic, cores_per_node=3)


class CLIAndAdapterTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="core_traffic_")
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)
        self.system = self.work / "system.json"
        self.system.write_text(json.dumps({"decode": {"num_nodes": 2, "node_grid": [1, 2],
                                                      "core_grid": [1, 2]}}), encoding="utf-8")

    def test_cli_identity_and_custom_mapping(self):
        dag = self.work / "traffic.dag"
        dag.write_text("".join(dag_lines()), encoding="utf-8")
        command = [sys.executable, str(CORE / "traffic.py"), "--dag", str(dag),
                   "--system_config", str(self.system), "--progress_lines", "3"]
        result = subprocess.run(command, capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr)
        summary = json.loads(result.stdout)
        self.assertEqual(summary["packet_hops"]["total"], 15)
        self.assertEqual(summary["packets"], 12)
        self.assertIn("[traffic]", result.stderr)
        mapping = self.work / "mapping.json"
        mapping.write_text(json.dumps({"positions": {0: [1, 0], 1: [0, 0], 2: [2, 0], 3: [3, 0]}}),
                           encoding="utf-8")
        result = subprocess.run([*command, "--mapping", str(mapping)],
                                capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["packet_hops"]["total"], 12)
        self.assertEqual(dag.read_text(), "".join(dag_lines()), "inspection must not rewrite the DAG")

    def test_cli_invalid_input_exits_cleanly(self):
        dag = self.work / "bad.dag"
        dag.write_text("OP bad COMM 0 4\n", encoding="utf-8")
        result = subprocess.run([sys.executable, str(CORE / "traffic.py"), "--dag", str(dag),
                                 "--system_config", str(self.system)],
                                capture_output=True, text=True, timeout=20)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("bad.dag:1:", result.stderr)
        self.assertNotIn("Traceback", result.stderr)

    def test_adapter_named_numeric_and_packetized_outputs(self):
        streams = {0: ("0 READ 1 8\n1 WRITE 2 8\n2 MULTICAST 0 0 2 3 8\n"
                       "3 READ 0 8\n4 COPY 3 3 8\n5 COPY 1 2 0\n6 GEMM 1 1 1\n"),
                   1: "", 2: "", 3: ""}
        traces = self.work / "traces"
        for unit, instructions in streams.items():
            directory = traces / f"node_{unit // 2}" / "decode0"
            directory.mkdir(parents=True, exist_ok=True)
            (directory / f"core_{unit % 2}.csv").write_text(instructions, encoding="utf-8")
        for mode, bpp in (("named", 0), ("numeric", 0), ("packetized", 4)):
            output = self.work / f"{mode}.dag"
            command = [sys.executable, str(CORE / "trace_schedule.py"),
                       "--traces_dir", str(traces), "--iter", "decode0",
                       "--system_config", str(self.system), "--bytes_per_packet", str(bpp),
                       "--out", str(output)]
            if mode == "numeric":
                command.append("--numeric_ids")
            result = subprocess.run(command, capture_output=True, text=True, timeout=20)
            with self.subTest(mode=mode):
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                traffic = read_dag_traffic(output, 2, 2)
                factor = 2 if bpp else 1
                expected = {(1, 0): factor, (0, 2): 2 * factor, (0, 3): factor}
                self.assertEqual(dict(traffic.units.items()), expected)
                self.assertEqual(traffic.packet_count, 4 * factor)
                self.assertEqual(traffic.self_packets, 0)
                self.assertEqual(traffic.nodes.weight(0, 1), 3 * factor)
                self.assertEqual(traffic.compute_ops, 1)
                # Independently read the emitted COMM records, not reader counters.
                counts = Counter()
                for line in output.read_text().splitlines():
                    parts = line.split()
                    if len(parts) >= 5 and parts[0] == "OP" and parts[2] == "COMM":
                        counts[(int(parts[3]), int(parts[4]))] += 1
                self.assertEqual(dict(traffic.units.items()), dict(counts))


if __name__ == "__main__":
    unittest.main(verbosity=2)
