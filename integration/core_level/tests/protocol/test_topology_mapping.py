"""Small, self-contained regressions for topology v2, placement and link timing.

Uses only the standard library and a built simulator. Fixtures and configs are
private temporary files; no generated workloads or profiling tools are needed.
Expected timings come from explicit path latencies and one-cycle link throughput.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
NOC = HERE.parents[3] / "noc-simulator"
sys.path.insert(0, str(HERE))
from sim_runner import _find_simulator
from timing_rows import parse_timing

SIMULATOR, CANDIDATES = _find_simulator()
KINDS = ("statistics", "heatmap", "trace_timing", "trace_validation")


def line_topology(forward=1, reverse=1, left=1, right=1):
    return (
        "topology version=2 name=Line\ndefault node role=MeshCore\n"
        f"node id=0 x=0 y=0 ejectionLatency={left}\n"
        f"node id=1 x=1 y=0 ejectionLatency={right}\n"
        f"link from=0 to=1 direction=south latency={forward}\n"
        f"link from=1 to=0 direction=north latency={reverse}\n")


LINE = line_topology()
MAPPING_ERRORS = [
    ("empty", "", "expected the header logical,physical"),
    ("bad_header", "physical,logical\n0,0\n", "expected the header logical,physical"),
    ("header_only", "logical,physical\n", "not mapped"),
    ("duplicate_logical", "logical,physical\n0,0\n0,1\n", "logical 0 is mapped twice"),
    ("duplicate_physical", "logical,physical\n0,0\n1,0\n", "physical node 0 is used twice"),
    ("negative_logical", "logical,physical\n-1,0\n", "non-negative integers"),
    ("negative_physical", "logical,physical\n0,-1\n", "non-negative integers"),
    ("partial_integer", "logical,physical\n0,1x\n", "non-negative integers"),
    ("overflow_integer", "logical,physical\n2147483648,0\n", "non-negative integers"),
    ("extra_column", "logical,physical\n0,0,1\n", "non-negative integers"),
    ("outside_graph", "logical,physical\n0,16\n", "outside graph"),
    ("unmapped_endpoint", "logical,physical\n0,0\n", "not mapped"),
]
TOPOLOGY_ERRORS = [
    ("empty", "", "the first record must be"),
    ("old_format", "HeadLine 2 1 0\n", "old topology format"),
    ("bad_version", LINE.replace("version=2", "version=3"), "unsupported topology version"),
    ("missing_name", LINE.replace(" name=Line", ""), "topology needs name="),
    ("unknown_record", LINE + "mystery field=1\n", "unknown record"),
    ("unknown_key", LINE.replace("id=0 x=0", "id=0 extra=1 x=0"), "unknown key"),
    ("duplicate_key", LINE.replace("id=0 x=0", "id=0 id=0 x=0"), "duplicate key"),
    ("missing_coordinate", LINE.replace("id=0 x=0", "id=0"), "node needs x="),
    ("duplicate_node", LINE.replace("id=1 x=1", "id=0 x=1"), "duplicate node id"),
    ("node_gap", LINE.replace("id=1 x=1", "id=2 x=1"), "node ids must be"),
    ("negative_coordinate", LINE.replace("id=0 x=0", "id=0 x=-1"), "coordinates must be non-negative"),
    ("missing_role", LINE.replace("default node role=MeshCore\n", ""), "node has no role"),
    ("unknown_role", LINE.replace("role=MeshCore", "role=Unknown"), "a known role"),
    ("negative_ejection", LINE.replace("ejectionLatency=1", "ejectionLatency=-1", 1), "a non-negative integer"),
    ("zero_link_latency", LINE.replace("latency=1", "latency=0", 1), "a positive integer"),
    ("negative_link_latency", LINE.replace("latency=1", "latency=-1", 1), "a positive integer"),
    ("bad_direction", LINE.replace("direction=south", "direction=diagonal"), "east, north, west or south"),
    ("missing_direction", LINE.replace(" direction=south", ""), "link needs direction="),
    ("missing_endpoint", LINE.replace("to=1 direction", "to=9 direction"), "node that does not exist"),
    ("duplicate_port", LINE + "link from=0 to=1 direction=south\n", "already has a south link"),
    ("duplicate_default", LINE + "default node role=MeshCore\n", "is set twice"),
    ("no_nodes", "topology version=2 name=Empty\n", "topology has no nodes"),
]

# Deliberately not row-major: conversion must preserve ids and coordinates.
LEGACY = """# Small custom topology
HeadLine 4 1 1
NodeLine 0 1 1 MeshCore
NodeLine 1 0 0 MeshMC
NodeLine 2 1 0 MeshCore
NodeLine 3 0 1 MeshCore
EdgeLine 0 North 3
EdgeLine 3 South 0
EdgeLine 0 West 2
EdgeLine 2 East 0
EdgeLine 1 South 2
EdgeLine 2 North 1
EdgeLine 1 East 3
EdgeLine 3 West 1
"""
CONVERTED_NODES = {
    0: (1, 1, "MeshCore", 1), 1: (0, 0, "MeshMC", 1),
    2: (1, 0, "MeshCore", 1), 3: (0, 1, "MeshCore", 1),
}
CONVERTED_LINKS = {
    (0, "north"): (3, 1), (3, "south"): (0, 1),
    (0, "west"): (2, 1), (2, "east"): (0, 1),
    (1, "south"): (2, 1), (2, "north"): (1, 1),
    (1, "east"): (3, 1), (3, "west"): (1, 1),
}


def topology_records(path):
    """Read the simulator's small dump independently of its C++ parser."""
    node_defaults = {"ejectionLatency": "1"}
    link_defaults = {"latency": "1"}
    records = [line.split() for line in path.read_text().splitlines()
               if line.strip() and not line.lstrip().startswith("#")]
    for fields in records:
        if fields[:2] == ["default", "node"]:
            node_defaults.update(dict(field.split("=", 1) for field in fields[2:]))
        elif fields[:2] == ["default", "link"]:
            link_defaults.update(dict(field.split("=", 1) for field in fields[2:]))
    nodes, links = {}, {}
    for fields in records:
        if fields[0] == "node":
            row = {**node_defaults, **dict(f.split("=", 1) for f in fields[1:])}
            nodes[int(row["id"])] = (int(row["x"]), int(row["y"]), row["role"],
                                     int(row["ejectionLatency"]))
        elif fields[0] == "link":
            row = {**link_defaults, **dict(f.split("=", 1) for f in fields[1:])}
            links[int(row["from"]), row["direction"]] = (int(row["to"]), int(row["latency"]))
    return nodes, links


@unittest.skipUnless(SIMULATOR, "Release simulator has not been built")
class TopologyMappingTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="topology_mapping_")
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        self.case_number = 0

    def simulate(self, dag="OP p COMM 0 1\n", *, topology=None,
                 mapping=None, graph="Mesh 4 4"):
        self.case_number += 1
        folder = self.folder / str(self.case_number)
        folder.mkdir()
        results = folder / "results"
        results.mkdir()
        (folder / "case.dag").write_text(dag)
        if topology is not None:
            (folder / "topology").write_text(topology)
            graph = f"Graph {folder / 'topology'}"
        trace = f"TraceProtocol {folder / 'case.dag'}"
        if mapping is not None:
            path = mapping if isinstance(mapping, Path) else folder / "mapping.csv"
            if not isinstance(mapping, Path):
                path.write_text(mapping)
            trace += f" {path}"
        config = folder / "config.txt"
        config.write_text(f"{trace}\n{graph}\nDijkstraRouting\n"
                          "MinimumAverageArbiter\nnumRepeats 1\nNoOpGenerator\n")
        process = subprocess.run(
            [SIMULATOR, "--config", str(config), "--data", str(folder),
             "--results-dir", str(results)], cwd=folder,
            env={**os.environ, "OMP_NUM_THREADS": "1"},
            capture_output=True, text=True, timeout=15)
        return process, results

    def successful(self, dag, expected, **kwargs):
        process, results = self.simulate(dag, **kwargs)
        self.assertEqual(process.returncode, 0, process.stdout + process.stderr)
        outputs = {}
        for kind in KINDS:
            matches = list(results.glob(kind + "_*"))
            self.assertEqual(len(matches), 1, (kind, matches))
            outputs[kind] = matches[0]
        self.assertEqual(parse_timing(outputs["trace_timing"]), expected)
        stats = dict(line.split() for line in outputs["statistics"].read_text().splitlines())
        audit = dict(line.split() for line in outputs["trace_validation"].read_text().splitlines())
        packets = sum(row[0] == "COMM" for row in expected.values())
        makespan = max(row[-1] for row in expected.values()) + 1
        self.assertEqual(audit["status"], "PASS")
        self.assertEqual(int(audit["opCount"]), len(expected))
        self.assertEqual(int(audit["commOps"]), packets)
        self.assertEqual(int(audit["makespan"]), makespan)
        self.assertEqual(int(stats["totalCycles"]), makespan)
        self.assertEqual(int(stats["totalPackets"]), packets)
        self.assertEqual(int(stats["deliveredPackets"]), packets)
        for key, value in audit.items():
            if key.endswith("Violations"):
                self.assertEqual(int(value), 0, key)
        dumps = [path for path in results.iterdir() if path.name != "config.txt"
                 and not any(path.name.startswith(kind + "_") for kind in KINDS)]
        self.assertEqual(len(dumps), 1)
        return stats, outputs, dumps[0]

    def rejected(self, message, **kwargs):
        process, results = self.simulate(**kwargs)
        self.assertNotEqual(process.returncode, 0)
        output = process.stdout + process.stderr
        self.assertIn(message, output)
        self.assertNotIn(">>> RUNNING", output)
        for kind in KINDS:
            self.assertFalse(list(results.glob(kind + "_*")), output)

    def test_mapping_validation(self):
        for name, mapping, message in MAPPING_ERRORS:
            with self.subTest(name=name):
                self.rejected(message, mapping=mapping)
        self.rejected("file not found", mapping=self.folder / "absent.csv")

    def test_topology_validation(self):
        for name, topology, message in TOPOLOGY_ERRORS:
            with self.subTest(name=name):
                self.rejected(message, topology=topology)

    def test_sparse_logical_mapping_preserves_dependencies_and_timing_ids(self):
        dag = ("OP a COMM 10 20\nOP c COMPUTE 2\nOP b COMM 20 10\n"
               "DEP c a\nDEP b c\n")
        expected = {"a": ("COMM", 10, 20, 0, 7), "c": ("COMPUTE", -1, -1, 7, 9),
                    "b": ("COMM", 20, 10, 9, 16)}
        self.successful(dag, expected, mapping="logical,physical\n20,15\n10,0\n")

    def test_explicit_identity_matches_implicit_identity(self):
        dag = "OP p COMM 0 5\n"
        expected = {"p": ("COMM", 0, 5, 0, 3)}
        _, implicit, _ = self.successful(dag, expected)
        _, explicit, _ = self.successful(
            dag, expected, mapping="logical,physical\n0,0\n5,5\n")
        for kind in KINDS:
            self.assertEqual(implicit[kind].read_bytes(), explicit[kind].read_bytes())

    def test_multicycle_links_are_pipelined_and_wrap_the_arrival_ring(self):
        dag = ("".join(f"OP p{i} COMM 0 1\n" for i in range(8)) +
               "OP gate BARRIER\nOP sink COMPUTE 2\nDEP gate " +
               " ".join(f"p{i}" for i in range(8)) + "\nDEP sink gate\n")
        for latency in (1, 3, 5):
            with self.subTest(latency=latency):
                # The one-port source injects at cycles 0..7. Each packet then
                # crosses the link in L cycles and spends one cycle ejecting.
                last = latency + 8
                expected = {f"p{i}": ("COMM", 0, 1, 0, latency + 1 + i)
                            for i in range(8)}
                expected.update(gate=("BARRIER", -1, -1, last, last),
                                sink=("COMPUTE", -1, -1, last, last + 2))
                stats, _, _ = self.successful(
                    dag, expected, topology=line_topology(latency, latency))
                self.assertEqual(float(stats["averageNetworkLatency"]), latency + 1)
                self.assertEqual(float(stats["averageInjectionDelay"]), 3.5)
                self.assertEqual(float(stats["averageDeflections"]), 0)

    def test_opposite_directions_can_have_different_latencies(self):
        self.successful("OP a COMM 0 1\nOP b COMM 1 0\n",
                        {"a": ("COMM", 0, 1, 0, 6), "b": ("COMM", 1, 0, 0, 3)},
                        topology=line_topology(5, 2))

    def test_weighted_routing_prefers_four_fast_links_over_two_slow_links(self):
        topology = """topology version=2 name=Weighted
default node role=MeshCore
node id=0 x=0 y=0
node id=1 x=1 y=0
node id=2 x=2 y=0
node id=3 x=0 y=1
node id=4 x=1 y=1
node id=5 x=2 y=1
link from=0 to=1 direction=south latency=5
link from=1 to=0 direction=north latency=5
link from=1 to=2 direction=south latency=5
link from=2 to=1 direction=north latency=5
link from=0 to=3 direction=east
link from=3 to=0 direction=west
link from=3 to=4 direction=south
link from=4 to=3 direction=north
link from=4 to=5 direction=south
link from=5 to=4 direction=north
link from=5 to=2 direction=west
link from=2 to=5 direction=east
"""
        stats, _, _ = self.successful(
            "OP a COMM 0 2\n", {"a": ("COMM", 0, 2, 0, 5)}, topology=topology)
        self.assertEqual(float(stats["averageDeflections"]), 0)

    def test_destination_ejection_latency_controls_join_and_successor(self):
        dag = ("OP a COMM 0 1\nOP b COMM 1 0\nOP join BARRIER\n"
               "OP sink COMPUTE 2\nDEP join a b\nDEP sink join\n")
        self.successful(dag, {"a": ("COMM", 0, 1, 0, 5), "b": ("COMM", 1, 0, 0, 1),
                              "join": ("BARRIER", -1, -1, 5, 5),
                              "sink": ("COMPUTE", -1, -1, 5, 7)},
                        topology=line_topology(left=0, right=4))

    def test_ejection_latency_uses_physical_destination_after_mapping(self):
        self.successful("OP a COMM 0 1\nOP b COMM 1 0\n",
                        {"a": ("COMM", 0, 1, 0, 1), "b": ("COMM", 1, 0, 0, 5)},
                        topology=line_topology(left=0, right=4),
                        mapping="logical,physical\n0,1\n1,0\n")

    def test_defaults_overrides_and_dump_replay(self):
        # Defaults are global, even when written after the individual records.
        topology = """topology version=2 name=Defaults
node id=0 x=0 y=0
node id=1 x=1 y=0 role=MeshMC ejectionLatency=0
link from=0 to=1 direction=south latency=4
link from=1 to=0 direction=north
default node role=MeshCore
default node ejectionLatency=3
default link latency=2
"""
        dag = "OP a COMM 0 1\nOP b COMM 1 0\n"
        expected = {"a": ("COMM", 0, 1, 0, 4), "b": ("COMM", 1, 0, 0, 5)}
        _, outputs, dump = self.successful(dag, expected, topology=topology)
        self.assertEqual(topology_records(dump), (
            {0: (0, 0, "MeshCore", 3), 1: (1, 0, "MeshMC", 0)},
            {(0, "south"): (1, 4), (1, "north"): (0, 2)}))
        _, replay, _ = self.successful(dag, expected, topology=dump.read_text())
        for kind in KINDS:
            self.assertEqual(outputs[kind].read_bytes(), replay[kind].read_bytes())

    def test_mesh_and_striped_mesh_roles(self):
        for graph in ("Mesh 3 2", "StripedMesh 3 2"):
            with self.subTest(graph=graph):
                _, _, dump = self.successful(
                    "OP c COMPUTE 1\n", {"c": ("COMPUTE", -1, -1, 0, 1)}, graph=graph)
                nodes, _ = topology_records(dump)
                self.assertEqual(set(nodes), set(range(6)))
                roles = {nid: row[2] for nid, row in nodes.items()}
                self.assertEqual(roles, {nid: "MeshCore" if graph.startswith("Mesh ")
                                        or nid in (1, 5) else "MeshMC" for nid in range(6)})

    def test_tiling_copies_latency_overrides_and_uses_default_between_tiles(self):
        tile = self.folder / "tile"
        tile.write_text("""topology version=2 name=Tile
default node role=MeshCore
default node ejectionLatency=2
default link latency=3
node id=0 x=0 y=0 ejectionLatency=0
node id=1 x=1 y=0
link from=0 to=1 direction=south latency=5
link from=1 to=0 direction=north
""")
        # Two line tiles: 0--1--2--3. Forward links cost 5+3+5;
        # reverse links cost 3+3+3. Destination ejection costs are 2 and 0.
        _, _, dump = self.successful(
            "OP a COMM 0 3\nOP b COMM 3 0\n",
            {"a": ("COMM", 0, 3, 0, 15), "b": ("COMM", 3, 0, 0, 9)},
            graph=f"TileGraph {tile} 2 1")
        self.assertEqual(topology_records(dump), (
            {0: (0, 0, "MeshCore", 0), 1: (1, 0, "MeshCore", 2),
             2: (2, 0, "MeshCore", 0), 3: (3, 0, "MeshCore", 2)},
            {(0, "south"): (1, 5), (1, "north"): (0, 3),
             (1, "south"): (2, 3), (2, "north"): (1, 3),
             (2, "south"): (3, 5), (3, "north"): (2, 3)}))

    def convert(self, old, new, *extra):
        return subprocess.run(
            [sys.executable, str(NOC / "scripts/convert_topology.py"),
             str(old), str(new), *extra], capture_output=True, text=True, timeout=15)

    def test_legacy_conversion_preserves_custom_ids_roles_links_and_timing(self):
        old, new = self.folder / "legacy_graph", self.folder / "converted_graph"
        old.write_text(LEGACY)
        converted = self.convert(old, new)
        self.assertEqual(converted.returncode, 0, converted.stdout + converted.stderr)
        self.assertEqual(converted.stderr, "")
        self.assertIn("topology version=2 name=legacy_graph", new.read_text())
        self.assertEqual(topology_records(new), (CONVERTED_NODES, CONVERTED_LINKS))
        dag = "OP a COMM 0 1\nOP c COMPUTE 2\nOP b COMM 1 0\nDEP c a\nDEP b c\n"
        _, _, dump = self.successful(dag, {"a": ("COMM", 0, 1, 0, 3),
                                          "c": ("COMPUTE", -1, -1, 3, 5),
                                          "b": ("COMM", 1, 0, 5, 8)},
                                    topology=new.read_text())
        self.assertEqual(topology_records(dump), (CONVERTED_NODES, CONVERTED_LINKS))

    def test_legacy_conversion_in_place_and_name_override(self):
        old = self.folder / "legacy_graph"
        old.write_text(LEGACY)
        converted = self.convert(old, old, "--name", "Renamed")
        self.assertEqual(converted.returncode, 0, converted.stdout + converted.stderr)
        self.assertIn("topology version=2 name=Renamed", old.read_text())
        self.assertEqual(topology_records(old), (CONVERTED_NODES, CONVERTED_LINKS))

    def test_legacy_conversion_rejects_ambiguous_input(self):
        cases = [
            (LEGACY + "NodeLine 0 1 1 MeshCore\n", "duplicate node id"),
            (LEGACY + "EdgeLine 0 North 2\n", "two North links"),
            (LEGACY.replace("NodeLine 2 1 0 MeshCore\n", ""), "node ids must be 0..n-1"),
        ]
        for text, message in cases:
            with self.subTest(message=message):
                old, new = self.folder / "old", self.folder / "new"
                old.write_text(text)
                converted = self.convert(old, new)
                self.assertNotEqual(converted.returncode, 0)
                self.assertIn(message, converted.stdout + converted.stderr)
                self.assertFalse(new.exists())


if __name__ == "__main__":
    if SIMULATOR is None:
        print("SKIP: simulator not built; expected one of: " + ", ".join(CANDIDATES))
        sys.exit(0)
    unittest.main(verbosity=2)
