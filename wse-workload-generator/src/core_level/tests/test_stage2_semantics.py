"""Stage-1 -> stage-2 semantic regressions, using tiny checked-in CSVs.

The generator and the bpp=0 adapter run in isolated subprocesses.
Add, synchronization, supported metadata, and unsupported-operation rejection
are checked as ordinary passing regressions, not expected failures.
"""

import ast
from collections import Counter
import csv
from dataclasses import dataclass
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

import networkx as nx
import pytest


WSE = Path(__file__).resolve().parents[3]
ADAPTER = WSE.parent / "integration" / "core_level" / "trace_schedule.py"
FIXTURES = Path(__file__).parent / "fixtures" / "stage2_semantics"
SYSTEMS = {
    "add": "one_node.json",
    "wafer_barrier": "three_nodes.json",
    "subgroup_barrier": "three_nodes.json",
    "alltoall_barriers": "three_nodes.json",
    "view": "one_node.json",
    "unsupported": "one_node.json",
}


@dataclass(frozen=True)
class TraceInstruction:
    core: int
    gid: int
    opcode: str
    args: tuple[str, ...]
    deps: tuple[int, ...]
    comment: str

    @property
    def uid(self):
        return f"c{self.core}_i{self.gid}"


@dataclass
class GeneratedCase:
    workdir: Path
    outdir: Path
    system: Path
    process: subprocess.CompletedProcess
    instructions: list[TraceInstruction]
    num_nodes: int
    cores_per_node: int

    @property
    def log(self):
        return self.process.stdout + self.process.stderr


def _read_csv(path):
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream, delimiter=";"))


def _parse_traces(outdir, num_nodes, cores_per_node):
    """Independent tiny-trace parser; malformed output is a harness failure."""
    instructions = []
    for node in range(num_nodes):
        for local_core in range(cores_per_node):
            path = outdir / "traces" / "decode" / f"node_{node}" / "decode0" / f"core_{local_core}.csv"
            if not path.is_file():
                pytest.fail(f"generator did not export {path}")
            expected_gid = 0
            for line in path.read_text().splitlines():
                if not line.strip():
                    continue
                body, separator, comment = line.partition(";")
                if not separator:
                    pytest.fail(f"malformed trace instruction: {line}")
                match = re.search(r"\[([\d\s]*)\]\s*$", body)
                deps = tuple(map(int, match[1].split())) if match else ()
                fields = (body[:match.start()] if match else body).split()
                gid = int(fields[0])
                if gid != expected_gid or any(dep < 0 or dep >= gid for dep in deps):
                    pytest.fail(f"invalid instruction IDs/dependencies: {line}")
                if fields[1] not in {"READ", "WRITE", "COPY", "MULTICAST", "GEMM", "ADD", "BARRIER"}:
                    pytest.fail(f"unknown emitted opcode: {line}")
                instructions.append(TraceInstruction(
                    node * cores_per_node + local_core, gid, fields[1],
                    tuple(fields[2:]), deps, comment.strip(),
                ))
                expected_gid += 1
    return instructions


@pytest.fixture(scope="module", params=["stream", "memory"])
def generate_case(tmp_path_factory, request):
    """Each input variant runs once; all files and logs stay under pytest tmp."""
    cache = {}

    def run(name, *, layers="all", dtype="fp16", invalid_view=False,
            cross_layer_add=False, singleton_add=False, barrier_variant="",
            unsupported_operation="UnsupportedCompute", unsupported_at_node=None,
            query_prefixed_unsupported=False):
        key = (name, layers, dtype, invalid_view, cross_layer_add, singleton_add,
               barrier_variant, unsupported_operation, unsupported_at_node,
               query_prefixed_unsupported)
        if key in cache:
            return cache[key]
        workdir = tmp_path_factory.mktemp(f"stage2_{name}_")
        outdir = workdir / "out"
        shutil.copytree(FIXTURES / name, outdir)
        system = workdir / "system.json"
        shutil.copyfile(FIXTURES / SYSTEMS[name], system)
        cfg = json.loads(system.read_text())["decode"]
        if name == "unsupported" and unsupported_operation != "UnsupportedCompute":
            for path in outdir.rglob("*.csv"):
                path.write_text(path.read_text().replace("UnsupportedCompute", unsupported_operation))
        if query_prefixed_unsupported:
            for path in outdir.rglob("*.csv"):
                path.write_text(path.read_text().replace("decode0_unsupported", "queries_unsupported"))
        if unsupported_at_node is not None:
            paths = [outdir / "nodes" / "decode" / f"node_{unsupported_at_node}" / "decode0.csv",
                     outdir / "graph" / f"node_{unsupported_at_node}" / "decode0.csv"]
            for path in paths:
                path.write_text(path.read_text().replace(
                    "decode0_pre;Linear;", "decode0_pre;UnsupportedCompute;",
                ))
        if barrier_variant:
            for path in (outdir / "nodes" / "decode").rglob("*.csv"):
                rows = _read_csv(path)
                gate = next((row for row in rows if row["operation"] == "Barrier"), None)
                if gate is None:
                    continue
                if barrier_variant == "repeated":
                    index = rows.index(gate)
                    rows.insert(index + 1, dict(gate))
                elif barrier_variant == "leading_trailing":
                    rows.insert(0, dict(gate, uid="decode0_begin"))
                    rows.append(dict(gate, uid="decode0_end"))
                elif barrier_variant == "missing_participant" and path.parent.name == "node_1":
                    rows.remove(gate)
                elif barrier_variant == "barrier_only":
                    rows = [dict(row, uid=row["uid"].replace("decode0_", "decode1_"))
                            if row["operation"] != "Barrier" else row for row in rows]
                elif barrier_variant not in {"missing_participant"}:
                    raise AssertionError(f"unknown test variant {barrier_variant}")
                with path.open("w", newline="") as stream:
                    writer = csv.DictWriter(stream, fieldnames=list(gate), delimiter=";")
                    writer.writeheader()
                    writer.writerows(rows)
            if barrier_variant == "barrier_only":
                for path in (outdir / "graph").rglob("*.csv"):
                    path.write_text(path.read_text().replace("decode0_", "decode1_"))
        if singleton_add:
            path = outdir / "nodes" / "decode" / "node_0" / "decode0.csv"
            path.write_text(path.read_text().replace(
                "decode0_add;Add;0;0;0;0;N/A;[2, 4]",
                "decode0_add;Add;0;0;0;0;N/A;[2, 1, 4]",
            ))
        if cross_layer_add:
            for path in outdir.rglob("*.csv"):
                path.write_text(path.read_text().replace("decode0_add", "decode1_add")
                                .replace("decode0_after", "decode2_after"))
        if invalid_view:
            path = outdir / "nodes" / "decode" / "node_0" / "decode0.csv"
            path.write_text(path.read_text().replace(
                "[2, 4] -> [1, 2, 4]", "[2, 4] -> [1, 3, 4]",
            ))
        (workdir / "logs" / "core_level").mkdir(parents=True)
        env = os.environ.copy()
        env["PYTHONPATH"] = os.pathsep.join(filter(None, (str(WSE), env.get("PYTHONPATH"))))
        env["MPLBACKEND"] = "Agg"
        try:
            process = subprocess.run(
                [sys.executable, "-m", "src.generate_traces",
                 "--system_config", str(system), "--outdir", str(outdir),
                 "--iter", "decode0", "--layers", layers, "--dtype", dtype,
                 "--trace_storage", request.param],
                cwd=workdir, env=env, capture_output=True, text=True, timeout=30,
            )
        except subprocess.TimeoutExpired:
            pytest.fail(f"tiny stage-2 case {name} exceeded 30 seconds")
        instructions = (_parse_traces(outdir, cfg["num_nodes"], math.prod(cfg["core_grid"]))
                        if process.returncode == 0 else [])
        case = GeneratedCase(workdir, outdir, system, process, instructions,
                             cfg["num_nodes"], math.prod(cfg["core_grid"]))
        cache[key] = case
        return case

    return run


def _require_success(case):
    if case.process.returncode != 0:
        pytest.fail(f"unexpected stage-2 failure:\n{case.log}")
    if "CANARY:" in case.log:
        pytest.fail(f"unexpected tensor-lifetime warning:\n{case.log}")


def _belongs(comment, uid):
    return comment == uid or comment.startswith(uid + "_")


def _records(case, uid, *, node=None, opcode=None):
    return [instruction for instruction in case.instructions
            if _belongs(instruction.comment, uid)
            and (node is None or instruction.core // case.cores_per_node == node)
            and (opcode is None or instruction.opcode == opcode)]


@pytest.fixture(scope="module")
def adapt_case():
    cache = {}

    def run(case):
        _require_success(case)
        if case.workdir in cache:
            return cache[case.workdir]
        path = case.workdir / "schedule.dag"
        try:
            process = subprocess.run(
                [sys.executable, str(ADAPTER), "--system_config", str(case.system),
                 "--traces_dir", str(case.outdir / "traces" / "decode"),
                 "--iter", "decode0", "--bytes_per_packet", "0",
                 "--gemm_rate", "1", "--elem_rate", "1", "--out", str(path)],
                cwd=case.workdir, capture_output=True, text=True, timeout=30,
            )
        except subprocess.TimeoutExpired:
            pytest.fail("tiny bpp=0 adaptation exceeded 30 seconds")
        if process.returncode != 0:
            pytest.fail(f"unexpected adapter failure:\n{process.stdout}{process.stderr}")
        graph = nx.DiGraph()
        edges = []
        for line in path.read_text().splitlines():
            fields = line.split()
            if not fields or fields[0].startswith("#"):
                continue
            if fields[0] == "OP":
                if fields[1] in graph:
                    pytest.fail(f"duplicate DAG uid {fields[1]}")
                graph.add_node(fields[1], spec=tuple(fields[2:]))
            elif fields[0] == "DEP":
                edges.extend((pred, fields[1]) for pred in fields[2:])
            else:
                pytest.fail(f"unexpected DAG record: {line}")
        if any(src not in graph or dst not in graph for src, dst in edges):
            pytest.fail("DAG contains a dangling dependency")
        graph.add_edges_from(edges)
        if not nx.is_directed_acyclic_graph(graph):
            pytest.fail("adapter produced a cyclic DAG")
        cache[case.workdir] = graph
        return graph

    return run


def _dag_uids(case, graph, uid, *, node=None, opcode=None):
    # Fixtures contain no MULTICAST or packet splitting, so retained trace
    # instructions map one-to-one. Exact self-transfers may be contracted.
    return {record.uid for record in _records(case, uid, node=node, opcode=opcode)
            if record.uid in graph}


def _earliest_times(graph):
    """Dependency-only oracle, NOT a NoC simulator or congestion prediction.

    Retained COMM takes one synthetic tick; COMPUTE uses adapter duration.
    Tests also assert graph reachability, so coincidences in timing cannot
    conceal missing dependencies.
    """
    fire, end = {}, {}
    for uid in nx.topological_sort(graph):
        spec = graph.nodes[uid]["spec"]
        fire[uid] = max((end[pred] for pred in graph.predecessors(uid)), default=0)
        duration = int(spec[1]) if spec[0] == "COMPUTE" else int(spec[0] == "COMM")
        end[uid] = fire[uid] + duration
    return fire, end


def test_dependency_timing_oracle_waits_for_slow_gate_member():
    graph = nx.DiGraph()
    graph.add_node("slow", spec=("COMPUTE", "20"))
    graph.add_node("fast", spec=("COMPUTE", "2"))
    graph.add_node("outsider", spec=("COMPUTE", "3"))
    graph.add_node("gate", spec=("BARRIER",))
    graph.add_node("after", spec=("COMPUTE", "1"))
    graph.add_edges_from([("slow", "gate"), ("fast", "gate"), ("gate", "after")])
    fire, end = _earliest_times(graph)
    assert fire["gate"] == end["gate"] == fire["after"] == 20
    assert end["after"] == 21 and end["outsider"] == 3
    assert nx.ancestors(graph, "after") == {"slow", "fast", "gate"}


@pytest.mark.parametrize("name", SYSTEMS)
def test_stage1_fixture_is_closed_and_barriers_are_nodes_only(name):
    cfg = json.loads((FIXTURES / SYSTEMS[name]).read_text())["decode"]
    producers, inputs, barriers = {}, [], {}
    graph = nx.DiGraph()
    for node in range(cfg["num_nodes"]):
        rows = _read_csv(FIXTURES / name / "nodes" / "decode" / f"node_{node}" / "decode0.csv")
        graph_rows = _read_csv(FIXTURES / name / "graph" / f"node_{node}" / "decode0.csv")
        node_uids = [row["uid"] for row in rows]
        graph_uids = [row["uid"] for row in graph_rows]
        barrier_uids = {row["uid"] for row in rows if row["operation"] == "Barrier"}
        assert len(node_uids) == len(set(node_uids))
        assert len(graph_uids) == len(set(graph_uids))
        assert set(node_uids) - barrier_uids == set(graph_uids)
        for row in rows:
            if row["operation"] == "Barrier":
                group = tuple(ast.literal_eval(row["comm. group"]))
                assert node in group and len(group) == len(set(group))
                assert set(group) <= set(range(cfg["num_nodes"]))
                barriers.setdefault((row["uid"], group), set()).add(node)
        for row in graph_rows:
            key = node, row["uid"]
            graph.add_node(key)
            for tensor in ast.literal_eval(row["Outputs"]):
                assert tensor not in producers, f"duplicate producer for {tensor}"
                producers[tensor] = key
            inputs.extend((key, tensor) for tensor in ast.literal_eval(row["Inputs"]))
    for (_, group), members in barriers.items():
        assert members == set(group), "fixture omits a barrier participant"
    external = {f"{node}:queries" for node in range(cfg["num_nodes"])}
    for key, tensor in inputs:
        assert tensor in producers or tensor in external, f"unmatched tensor {tensor}"
        if tensor in producers:
            graph.add_edge(producers[tensor], key)
    assert nx.is_directed_acyclic_graph(graph)


@pytest.mark.parametrize("name", ["add", "wafer_barrier", "subgroup_barrier", "view"])
def test_existing_linear_work_exports_cleanly(generate_case, adapt_case, name):
    case = generate_case(name)
    _require_success(case)
    graph = adapt_case(case)
    for node in range(case.num_nodes):
        assert _dag_uids(case, graph, "decode0_after", node=node, opcode="GEMM")


@pytest.mark.parametrize("dtype,bytes_per_element", [("fp16", 2), ("fp8", 1)])
def test_add_emits_exact_elementwise_work(generate_case, dtype, bytes_per_element):
    case = generate_case("add", dtype=dtype)
    _require_success(case)
    records = _records(case, "decode0_add")
    additions = [record for record in records if record.opcode == "ADD"]
    assert additions, "stage-1 decode0_add was omitted from the core traces"
    assert sum(math.prod(map(int, record.args)) for record in additions) == 8
    assert sum(int(record.args[1]) for record in records if record.opcode == "READ") == 16 * bytes_per_element
    assert sum(int(record.args[1]) for record in records if record.opcode == "WRITE") == 8 * bytes_per_element
    by_id = {(record.core, record.gid): record for record in records}
    for addition in additions:
        reads = [by_id[(addition.core, dep)] for dep in addition.deps]
        assert len(reads) >= 2 and all(record.opcode == "READ" for record in reads)
    for write in (record for record in records if record.opcode == "WRITE"):
        assert write.deps and all(by_id[(write.core, dep)].opcode == "ADD" for dep in write.deps)


def test_add_preserves_both_producers_and_downstream_dependencies(generate_case, adapt_case):
    case = generate_case("add")
    graph = adapt_case(case)
    additions = _dag_uids(case, graph, "decode0_add", opcode="ADD")
    assert additions, "no Add COMPUTE operations in the adapted DAG"
    producers = (_dag_uids(case, graph, "decode0_left")
                 | _dag_uids(case, graph, "decode0_right"))
    writes = _dag_uids(case, graph, "decode0_add", opcode="WRITE")
    consumers = _dag_uids(case, graph, "decode0_after")
    assert producers and consumers
    for addition in additions:
        assert producers <= nx.ancestors(graph, addition), "Add can run before an input producer completes"
    for consumer in consumers:
        assert additions | writes <= nx.ancestors(graph, consumer), "consumer can run before Add completes"


def test_add_keeps_inputs_alive_across_model_layer_boundaries(generate_case, adapt_case):
    case = generate_case("add", cross_layer_add=True)
    graph = adapt_case(case)
    additions = _dag_uids(case, graph, "decode1_add", opcode="ADD")
    producers = (_dag_uids(case, graph, "decode0_left")
                 | _dag_uids(case, graph, "decode0_right"))
    consumers = _dag_uids(case, graph, "decode2_after")
    assert additions and producers and consumers
    assert "Operation Add not recognized" not in case.log
    for addition in additions:
        assert producers <= nx.ancestors(graph, addition)
    for consumer in consumers:
        assert additions <= nx.ancestors(graph, consumer)


@pytest.mark.parametrize("dtype", ["fp16", "fp8"])
def test_stage1_3d_add_shape_uses_2d_producer_mappings(generate_case, adapt_case, dtype):
    case = generate_case("add", dtype=dtype, singleton_add=True)
    graph = adapt_case(case)
    additions = _records(case, "decode0_add", opcode="ADD")
    assert additions and all(len(record.args) == 3 and record.args[1] == "1" for record in additions)
    assert sum(math.prod(map(int, record.args)) for record in additions) == 8
    add_ids = _dag_uids(case, graph, "decode0_add", opcode="ADD")
    for consumer in _dag_uids(case, graph, "decode0_after"):
        assert add_ids <= nx.ancestors(graph, consumer)


def _simulate_case(case, graph):
    """Optional tiny NoC run; config and results live only in the test cwd."""
    simulator = WSE.parent / "noc-simulator" / "build" / "simulator"
    if not simulator.is_file():
        pytest.skip("NoC simulator is not built; generator/adapter checks still run")
    topology = case.workdir / f"Cores{case.num_nodes * case.cores_per_node}"
    mapper = ADAPTER.with_name("topology_mapper.py")
    mapped = subprocess.run(
        [sys.executable, str(mapper), "--system_config", str(case.system), "--out", str(topology)],
        cwd=case.workdir, capture_output=True, text=True, timeout=30,
    )
    assert mapped.returncode == 0, mapped.stdout + mapped.stderr
    dag = case.workdir / "schedule.dag"
    (case.workdir / "config.txt").write_text(
        f"TraceProtocol {dag}\nGraph {topology}\nDijkstraRouting\n"
        "MinimumAverageArbiter\nnumRepeats 1\nNoOpGenerator\n",
    )
    results = case.workdir / "noc_results"
    results.mkdir()
    env = os.environ.copy()
    env["OMP_NUM_THREADS"] = "1"
    simulated = subprocess.run(
        [str(simulator), "--config", str(case.workdir / "config.txt"), "--data", str(case.workdir), "--results-dir", str(results)], cwd=case.workdir,
        env=env, capture_output=True, text=True, timeout=30,
    )
    assert simulated.returncode == 0, simulated.stdout + simulated.stderr
    timing_files = list(results.glob("trace_timing_*"))
    assert len(timing_files) == 1
    rows = {}
    for line in timing_files[0].read_text().splitlines()[1:]:
        uid, kind, src, dst, fire, end = line.split()
        assert uid not in rows
        rows[uid] = kind, int(src), int(dst), int(fire), int(end)
    assert set(rows) == set(graph)
    for uid, data in graph.nodes(data=True):
        spec = data["spec"]
        kind, src, dst, fire, end = rows[uid]
        assert kind == spec[0] and end >= fire >= 0
        if kind == "COMPUTE":
            assert end - fire == int(spec[1])
        elif kind == "BARRIER":
            assert end == fire
        else:
            assert (src, dst) == tuple(map(int, spec[1:])) and end > fire
        assert all(fire >= rows[pred][4] for pred in graph.predecessors(uid))

    stats_files = list(results.glob("statistics_*"))
    assert len(stats_files) == 1
    stats = dict(line.split() for line in stats_files[0].read_text().splitlines())
    assert int(stats["totalPackets"]) == sum(data["spec"][0] == "COMM" for _, data in graph.nodes(data=True))
    # A graph containing only zero-duration gates drains at initialization;
    # it needs no simulator step. Timed work uses the normal end-cycle + 1.
    timed_work = any(data["spec"][0] != "BARRIER" for _, data in graph.nodes(data=True))
    assert int(stats["totalCycles"]) == max(row[4] for row in rows.values()) + int(timed_work)
    return rows


def test_add_dag_runtime_dependencies_with_built_simulator(generate_case, adapt_case):
    case = generate_case("add", singleton_add=True)
    graph = adapt_case(case)
    rows = _simulate_case(case, graph)
    additions = _dag_uids(case, graph, "decode0_add", opcode="ADD")
    producers = (_dag_uids(case, graph, "decode0_left")
                 | _dag_uids(case, graph, "decode0_right"))
    consumers = _dag_uids(case, graph, "decode0_after")
    assert additions and producers and consumers
    assert min(rows[uid][3] for uid in additions) >= max(rows[uid][4] for uid in producers)
    add_output = additions | _dag_uids(case, graph, "decode0_add", opcode="WRITE")
    assert min(rows[uid][3] for uid in consumers) >= max(rows[uid][4] for uid in add_output)


@pytest.mark.parametrize("name,members", [
    ("wafer_barrier", {0, 1, 2}),
    ("subgroup_barrier", {0, 1}),
])
def test_stage1_barrier_has_one_shared_occurrence_on_every_member_core(generate_case, name, members):
    case = generate_case(name)
    _require_success(case)
    records = _records(case, "decode0_sync", opcode="BARRIER")
    assert records, "stage-1 decode0_sync was omitted from the core traces"
    expected_cores = {node * case.cores_per_node + core
                      for node in members for core in range(case.cores_per_node)}
    assert Counter(record.core for record in records) == Counter({core: 1 for core in expected_cores})
    assert len({record.args[0] for record in records}) == 1, "participants do not share a barrier hash"
    assert "Operation Barrier not recognized" not in case.log


@pytest.mark.parametrize("name,members", [
    ("wafer_barrier", {0, 1, 2}),
    ("subgroup_barrier", {0, 1}),
])
def test_barrier_blocks_members_until_all_preceding_work_completes(generate_case, adapt_case, name, members):
    case = generate_case(name)
    graph = adapt_case(case)
    before = set().union(*(_dag_uids(case, graph, "decode0_pre", node=node) for node in members))
    fire, end = _earliest_times(graph)
    assert before
    # Check the fast nodes first: missing synchronization lets them enter
    # their next operation while node 0 is still doing the large GEMM.
    for node in sorted(members, reverse=True):
        after = _dag_uids(case, graph, "decode0_after", node=node)
        assert after
        for uid in after:
            assert before <= nx.ancestors(graph, uid), f"node {node} can bypass another participant's preceding work"
        assert min(fire[uid] for uid in after) >= max(end[uid] for uid in before)


@pytest.mark.parametrize("name", ["wafer_barrier", "subgroup_barrier"])
def test_barrier_fixture_contains_a_genuinely_slow_participant(generate_case, adapt_case, name):
    case = generate_case(name)
    graph = adapt_case(case)
    slow = _dag_uids(case, graph, "decode0_pre_slow", node=0, opcode="GEMM")
    fast = _dag_uids(case, graph, "decode0_pre", node=1, opcode="GEMM")
    assert slow and fast
    slow_work = sum(int(graph.nodes[uid]["spec"][1]) for uid in slow)
    fast_work = sum(int(graph.nodes[uid]["spec"][1]) for uid in fast)
    assert slow_work > 8 * fast_work, "fixture does not provide a meaningful delay contrast"


def test_subgroup_barrier_does_not_block_nonparticipants(generate_case, adapt_case):
    case = generate_case("subgroup_barrier")
    graph = adapt_case(case)
    slow = _dag_uids(case, graph, "decode0_pre_slow", node=0)
    outsider = _dag_uids(case, graph, "decode0_after", node=2)
    fire, end = _earliest_times(graph)
    assert slow and outsider
    for uid in outsider:
        assert not slow & nx.ancestors(graph, uid)
    assert min(fire[uid] for uid in outsider) < max(end[uid] for uid in slow)


@pytest.mark.parametrize("name,members", [
    ("wafer_barrier", {0, 1, 2}), ("subgroup_barrier", {0, 1}),
])
def test_barrier_runtime_waits_for_members_but_not_outsiders(generate_case, adapt_case, name, members):
    case = generate_case(name)
    graph = adapt_case(case)
    rows = _simulate_case(case, graph)
    before = set().union(*(_dag_uids(case, graph, "decode0_pre", node=node) for node in members))
    for node in members:
        after = _dag_uids(case, graph, "decode0_after", node=node)
        assert after and min(rows[uid][3] for uid in after) >= max(rows[uid][4] for uid in before)
    if members != set(range(case.num_nodes)):
        outsider = _dag_uids(case, graph, "decode0_after", node=2)
        slow = _dag_uids(case, graph, "decode0_pre_slow", node=0)
        assert min(rows[uid][3] for uid in outsider) < max(rows[uid][4] for uid in slow)


def test_repeated_barrier_occurrences_are_shared_and_ordered(generate_case, adapt_case):
    case = generate_case("wafer_barrier", barrier_variant="repeated")
    graph = adapt_case(case)
    records = _records(case, "decode0_sync", opcode="BARRIER")
    assert Counter(record.core for record in records) == Counter({core: 2 for core in range(6)})
    hash, = {record.args[0] for record in records}
    first, second = f"b_{hash}_0", f"b_{hash}_1"
    assert nx.has_path(graph, first, second)
    for uid in _dag_uids(case, graph, "decode0_after"):
        assert second in nx.ancestors(graph, uid)


def test_leading_and_trailing_gates_survive_export_and_run(generate_case, adapt_case):
    case = generate_case("wafer_barrier", barrier_variant="leading_trailing")
    graph = adapt_case(case)
    for uid in ["decode0_begin", "decode0_sync", "decode0_end"]:
        records = _records(case, uid, opcode="BARRIER")
        assert Counter(record.core for record in records) == Counter({core: 1 for core in range(6)})
    leading_hash, = {record.args[0] for record in _records(case, "decode0_begin")}
    trailing_hash, = {record.args[0] for record in _records(case, "decode0_end")}
    leading, trailing = f"b_{leading_hash}_0", f"b_{trailing_hash}_0"
    for uid in _dag_uids(case, graph, "decode0_pre"):
        assert leading in nx.ancestors(graph, uid)
    assert _dag_uids(case, graph, "decode0_after") <= nx.ancestors(graph, trailing)
    rows = _simulate_case(case, graph)
    assert rows[leading][3] == 0
    assert rows[trailing][3] == max(row[4] for row in rows.values())


def test_barrier_only_selection_exports_gates_on_otherwise_idle_cores(generate_case, adapt_case):
    case = generate_case("wafer_barrier", layers="decode0", barrier_variant="barrier_only")
    graph = adapt_case(case)
    assert len(case.instructions) == 6 and all(record.opcode == "BARRIER" for record in case.instructions)
    assert len(graph) == 1 and next(iter(graph.nodes(data=True)))[1]["spec"] == ("BARRIER",)
    rows = _simulate_case(case, graph)
    assert all(row[3:] == (0, 0) for row in rows.values())


def test_barriers_outside_selected_layers_are_not_emitted(generate_case, adapt_case):
    case = generate_case("wafer_barrier", layers="decode1")
    graph = adapt_case(case)
    assert not case.instructions and not graph


def test_missing_barrier_participant_fails_before_export(generate_case):
    case = generate_case("wafer_barrier", barrier_variant="missing_participant")
    assert case.process.returncode != 0
    assert "decode0_sync" in case.log and "missing participant rows" in case.log
    assert "node IDs [1]" in case.log
    assert not list((case.outdir / "traces").rglob("core_*.csv"))


def test_alltoall_dispatch_and_combine_barriers_gate_all_transfers(generate_case, adapt_case):
    case = generate_case("alltoall_barriers")
    graph = adapt_case(case)
    assert "Operation Barrier not recognized" not in case.log
    stages = [("decode0_moe_a2a_disp", "decode0_moe_barrier_disp_a2a", "decode0_middle"),
              ("decode0_moe_combine_a2a", "decode0_moe_barrier_combine_a2a", "decode0_after")]
    fire, end = _earliest_times(graph)
    for operation, barrier, following in stages:
        transfers = _dag_uids(case, graph, operation, opcode="COPY")
        assert transfers and {record.core // 2 for record in _records(case, operation, opcode="COPY")} == {0, 1, 2}
        records = _records(case, barrier, opcode="BARRIER")
        assert Counter(record.core for record in records) == Counter({core: 1 for core in range(6)})
        hash, = {record.args[0] for record in records}
        gate = f"b_{hash}_0"
        assert transfers <= nx.ancestors(graph, gate)
        for uid in _dag_uids(case, graph, following):
            assert gate in nx.ancestors(graph, uid)
            assert fire[uid] >= max(end[pred] for pred in transfers)


def test_alltoall_barriers_wait_for_actual_packet_delivery(generate_case, adapt_case):
    case = generate_case("alltoall_barriers")
    graph = adapt_case(case)
    rows = _simulate_case(case, graph)
    for operation, following in [("decode0_moe_a2a_disp", "decode0_middle"),
                                  ("decode0_moe_combine_a2a", "decode0_after")]:
        transfers = _dag_uids(case, graph, operation, opcode="COPY")
        following_ops = _dag_uids(case, graph, following)
        assert transfers and following_ops
        assert min(rows[uid][3] for uid in following_ops) >= max(rows[uid][4] for uid in transfers)


def test_view_is_metadata_only_but_keeps_producer_consumer_order(generate_case, adapt_case):
    case = generate_case("view")
    graph = adapt_case(case)
    assert "Operation View not recognized" not in case.log
    assert not _records(case, "decode0_view"), "View unexpectedly emits timed ISA work"
    before = _dag_uids(case, graph, "decode0_pre")
    after = _dag_uids(case, graph, "decode0_after")
    assert before and after
    for uid in after:
        assert before <= nx.ancestors(graph, uid)


def test_invalid_view_shape_is_rejected_not_silently_ignored(generate_case):
    case = generate_case("view", invalid_view=True)
    assert case.process.returncode != 0
    assert "decode0_view" in case.log and "incompatible dimensions" in case.log


@pytest.mark.parametrize("operation", [
    "UnsupportedCompute", "MLANaiveAttention", "AllGather",
    "FutureCollective", "FutureBarrier", "VIEW",
])
def test_selected_unsupported_operation_fails_with_context_before_export(generate_case, operation):
    case = generate_case("unsupported", unsupported_operation=operation)
    assert case.process.returncode != 0, "unsupported compute was silently skipped and generation succeeded"
    assert "NotImplementedError: Unsupported stage-1 operation" in case.log
    assert operation in case.log and "decode0_unsupported" in case.log
    assert re.search(r"node(?:_id)?\s*[=:]?\s*0\b", case.log, re.IGNORECASE)
    assert "iteration='decode0'" in case.log
    source = case.outdir / "nodes" / "decode" / "node_0" / "decode0.csv"
    assert str(source) in case.log
    assert "Mapping decode1_after" not in case.log
    assert not list((case.outdir / "traces").rglob("core_*.csv"))


@pytest.mark.parametrize("operation", ["UnsupportedCompute", "MLANaiveAttention", "AllGather"])
def test_unsupported_operation_outside_layer_selection_is_not_processed(generate_case, adapt_case, operation):
    case = generate_case("unsupported", layers="decode1", unsupported_operation=operation)
    graph = adapt_case(case)
    assert operation not in case.log
    assert _dag_uids(case, graph, "decode1_after", opcode="GEMM")


def test_unsupported_operation_on_later_node_fails_before_any_mapping_or_export(generate_case):
    case = generate_case("wafer_barrier", unsupported_at_node=2)
    assert case.process.returncode != 0
    assert "Unsupported stage-1 operation 'UnsupportedCompute'" in case.log
    assert "uid='decode0_pre', node_id=2" in case.log
    assert "Mapping " not in case.log and "Exported traces" not in case.log
    assert not list((case.outdir / "traces").rglob("core_*.csv"))


def test_queries_uid_prefix_does_not_hide_unsupported_work(generate_case):
    case = generate_case("unsupported", query_prefixed_unsupported=True)
    assert case.process.returncode != 0
    assert "Unsupported stage-1 operation 'UnsupportedCompute'" in case.log
    assert "uid='queries_unsupported', node_id=0" in case.log
    assert "Mapping " not in case.log
    assert not list((case.outdir / "traces").rglob("core_*.csv"))
