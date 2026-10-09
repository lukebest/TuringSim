import importlib.util
import tracemalloc
from pathlib import Path

import pytest


WRAPPER_DIR = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("wrapper_run_streaming_validation",
                                              WRAPPER_DIR / "run.py")
run = importlib.util.module_from_spec(spec)
spec.loader.exec_module(run)


ROUTING = "DijkstraRouting"
ARBITER = "MinimumAverageArbiter"


def _write_fixture(tmp_path: Path) -> dict:
    dag = tmp_path / "fixture.dag"
    dag.write_text(
        "OP a COMM 0 1\n"
        "OP b COMPUTE 3\n"
        "OP c BARRIER\n"
        "DEP b a\n"
        "DEP c b\n"
    )
    stem = f"TraceProtocol_{dag.stem}_G_{ROUTING}_{ARBITER}"
    (tmp_path / f"trace_timing_{stem}").write_text(
        "uid type src dst fireCycle endCycle\n"
        "a COMM 0 1 0 2\n"
        "b COMPUTE -1 -1 2 5\n"
        "c BARRIER -1 -1 5 5\n"
    )
    (tmp_path / f"trace_validation_{stem}").write_text(
        "status PASS\n"
        "opCount 3\n"
        "dependencyEdges 2\n"
        "commOps 1\n"
        "computeOps 1\n"
        "barrierOps 1\n"
        "rootOps 1\n"
        "timingViolations 0\n"
        "dependencyViolations 0\n"
        "rootViolations 0\n"
        "packetCountViolations 0\n"
        "cycleCountViolations 0\n"
        "completionViolations 0\n"
        "makespan 6\n"
    )
    (tmp_path / f"statistics_{stem}").write_text(
        "totalCycles 6\n"
        "totalPackets 1\n"
        "deliveredPackets 1\n"
        "averageNetworkLatency 2\n"
        "maxNetworkLatency 2\n"
        "averageInjectionDelay 0\n"
        "averageDeflections 0\n"
        "averageChannelLoad 0.1\n"
        "maxChannelLoad 0.2\n"
        "jainFairnessAveragePacketLatency 1\n"
    )
    return {
        "dag_path": dag,
        "results_dir": tmp_path,
        "graph_name": "G",
        "num_repeats": 1,
        "run_name": "fixture",
        "routing": [ROUTING],
        "arbiters": [ARBITER],
    }


def test_streaming_combo_validation_accepts_consistent_outputs(tmp_path):
    plan = _write_fixture(tmp_path)
    row = run._validate_combo(plan, ROUTING, ARBITER, 0)
    assert row["n_ops"] == 3
    assert row["n_edges"] == 2
    assert row["n_comm"] == 1
    assert row["makespan"] == 6


def test_streaming_combo_validation_accepts_numeric_dependencies(tmp_path):
    plan = _write_fixture(tmp_path)
    path = plan["dag_path"]
    path.write_text("DAG_IDS 1\n" + path.read_text().replace(
        "DEP b a", "DEPID 1 0").replace("DEP c b", "DEPID 2 1"))
    row = run._validate_combo(plan, ROUTING, ARBITER, 0)
    assert (row["n_ops"], row["n_edges"], row["makespan"]) == (3, 2, 6)


@pytest.mark.parametrize("header", ["", "DAG_IDS 2\n", "DAG_IDS 1 extra\n"])
def test_streaming_validation_rejects_numeric_format_mismatch(tmp_path, header):
    plan = _write_fixture(tmp_path)
    path = plan["dag_path"]
    path.write_text(header + path.read_text().replace(
        "DEP b a", "DEPID 1 0").replace("DEP c b", "DEPID 2 1"))
    with pytest.raises(run.StageError):
        run._validate_combo(plan, ROUTING, ARBITER, 0)


def test_streaming_validation_rejects_timing_corruption(tmp_path):
    plan = _write_fixture(tmp_path)
    timing = next(tmp_path.glob("trace_timing_*"))
    timing.write_text(timing.read_text().replace("b COMPUTE -1 -1 2 5",
                                                 "b COMPUTE -1 -1 2 6"))
    with pytest.raises(run.StageError, match="COMPUTE took 4, DAG says 3"):
        run._validate_combo(plan, ROUTING, ARBITER, 0)


def test_streaming_validation_rejects_protocol_dependency_failure(tmp_path):
    plan = _write_fixture(tmp_path)
    audit = next(tmp_path.glob("trace_validation_*"))
    audit.write_text(audit.read_text().replace("status PASS", "status FAIL")
                     .replace("dependencyViolations 0", "dependencyViolations 1"))
    with pytest.raises(run.StageError, match="dependencyViolations"):
        run._validate_combo(plan, ROUTING, ARBITER, 0)


def test_stream_scan_memory_does_not_scale_with_operation_count(tmp_path):
    dag = tmp_path / "many.dag"
    timing = tmp_path / "many.timing"
    count = 50_000
    with open(dag, "w") as dag_out, open(timing, "w") as timing_out:
        timing_out.write("uid type src dst fireCycle endCycle\n")
        for index in range(count):
            dag_out.write(f"OP x{index} COMPUTE 1\n")
            timing_out.write(f"x{index} COMPUTE -1 -1 0 1\n")

    tracemalloc.start()
    result = run._stream_dag_timing(dag, timing, "memory-test")
    _, peak = tracemalloc.get_traced_memory()
    tracemalloc.stop()

    assert result["ops"] == count
    assert result["makespan"] == 2
    assert peak < 8 * 1024 * 1024
