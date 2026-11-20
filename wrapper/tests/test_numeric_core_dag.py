"""Numeric dependency emission must retain the exact named DAG semantics."""
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys

import pytest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "numeric_trace_schedule", ROOT / "integration/core_level/trace_schedule.py")
adapter = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(adapter)


def restored_body(path):
    records = [line.split() for line in path.read_text().splitlines()
               if line.strip() and not line.startswith("#")]
    names = [fields[1] for fields in records if fields[0] == "OP"]
    restored = []
    for fields in records:
        if fields[0] == "DAG_IDS":
            assert fields == ["DAG_IDS", "1"]
            continue
        if fields[0] == "DEPID":
            fields = ["DEP", *(names[int(value)] for value in fields[1:])]
        restored.append(fields)
    return restored


def build_pair(tmp_path, only_empty=False):
    streams = {
        0: ("0 READ 0 8\n"  # self transfer: no operation
            "1 GEMM 2 2 2 [0]\n"
            "2 MULTICAST 0 0 1 2 8 [1]\n"  # self destination dropped, two packets
            "3 COPY 1 2 0 [2]\n"  # zero-byte contraction inherits both packets
            "4 ADD 2 [3]\n"
            "5 BARRIER shared\n"
            "6 BARRIER shared\n"
            "7 WRITE 1 8 [6]\n"),
        1: "0 GEMM 1 1 1\n1 BARRIER shared\n2 BARRIER shared\n3 ADD 1 [2]\n",
        2: "0 BARRIER solo\n1 COPY 2 3 8 [0]\n",
        3: "",
    }
    files = {}
    for core, text in streams.items():
        path = tmp_path / f"core_{core}.csv"
        path.write_text("" if only_empty else text)
        files[core] = path
    named, numeric = tmp_path / "named.dag", tmp_path / "numeric.dag"
    for path, mode in ((named, False), (numeric, True)):
        adapter.write_dag_streaming(path, files, "decode0", 4, 2, 1024, 64, 0,
                                    numeric_ids=mode)
    assert restored_body(named) == restored_body(numeric)
    assert "DAG_IDS 1\n" in numeric.read_text()
    return named, numeric


@pytest.mark.parametrize("only_empty", [False, True])
def test_numeric_emission_matches_named_with_drops_fanout_and_shared_gates(tmp_path, only_empty):
    build_pair(tmp_path, only_empty)


def test_adapter_to_simulator_numeric_replay_is_byte_identical(tmp_path):
    simulator = ROOT / "noc-simulator/build/simulator"
    if not simulator.is_file():
        pytest.skip("Release simulator has not been built")
    pair = build_pair(tmp_path)
    system = tmp_path / "system.json"
    system.write_text(json.dumps({"decode": {
        "num_nodes": 2, "node_grid": [1, 2], "core_grid": [1, 2]}}))
    mapping = tmp_path / "mapping.csv"  # 4 units on the built-in flat 1x4 Mesh
    subprocess.run([sys.executable, str(ROOT / "integration/core_level/topology_mapper.py"),
                    "--system_config", str(system), "--out", str(mapping)], check=True,
                   capture_output=True)
    results = []
    for index, dag in enumerate(pair):
        work = tmp_path / f"replay_{index}"
        work.mkdir()
        # Identical basename preserves output filenames for exact comparison.
        replay_dag = work / "case.dag"
        replay_dag.write_bytes(dag.read_bytes())
        (work / "results").mkdir()
        (work / "config.txt").write_text(
            f"TraceProtocol {replay_dag} {mapping}\nMesh 4 1\nDijkstraRouting\n"
            "MinimumAverageArbiter\nnumRepeats 1\nNoOpGenerator\n")
        completed = subprocess.run([str(simulator), "--config", str(work / "config.txt"), "--data", str(work), "--results-dir", str(work / "results")],
                                   cwd=work, env=dict(os.environ, OMP_NUM_THREADS="1"),
                                   capture_output=True, text=True, timeout=30)
        assert completed.returncode == 0, completed.stdout + completed.stderr
        if index == 1:
            assert "name lookup entries: 0" in completed.stderr
        results.append({path.name: path.read_bytes()
                        for path in (work / "results").iterdir()
                        if path.is_file() and path.name != "config.txt"})
    assert results[0] == results[1]


def test_numeric_emission_rejects_noncontiguous_instruction_ids(tmp_path):
    path = tmp_path / "core_0.csv"
    path.write_text("0 ADD 1\n2 ADD 1 [0]\n")
    with pytest.raises(SystemExit, match="contiguous"):
        adapter.write_dag_streaming(tmp_path / "bad.dag", {0: path},
                                    "decode0", 1, 1, 1024, 64, 0, numeric_ids=True)


def test_numeric_cli_rejects_positive_packet_size():
    completed = subprocess.run([
        sys.executable, str(ROOT / "integration/core_level/trace_schedule.py"),
        "--numeric_ids", "--bytes_per_packet", "64"],
        capture_output=True, text=True, timeout=30)
    assert completed.returncode == 2
    assert "requires --bytes_per_packet=0" in completed.stderr


def test_packetized_dependencies_wait_for_every_chunk_and_keep_parallelism():
    module = adapter
    cores = {0: [(0, 'READ', ['1', '9'], []), (1, 'GEMM', ['1', '2', '3'], [0]),
                 (2, 'WRITE', ['1', '5'], [1]), (3, 'BARRIER', ['gate'], []),
                 (4, 'COPY', ['1', '2', '5'], [])]}
    _, ops, deps, _ = module.build_dag(cores, 36, 36, 4, 4, 8)
    reads = {f'c0_i0#{i}' for i in range(3)}
    writes = {f'c0_i2#{i}' for i in range(2)}
    assert deps['c0_i1'] == reads
    assert all(not deps[uid] for uid in reads)  # No artificial delivery chain.
    assert all(deps[uid] == {'c0_i1'} for uid in writes)
    assert reads | writes | {'c0_i1'} == deps['b_gate_0']
    assert deps['c0_i4#0'] == deps['c0_i4#1'] == {'b_gate_0'}
    assert len([op for op in ops.values() if op[0] == 'COMM']) == 7
