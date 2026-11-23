"""Mapped replays in one simulator sweep must retain separate result sets."""
import importlib.util
import os
from pathlib import Path
import subprocess

import pytest


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("mapping_output_wrapper", ROOT / "wrapper/run.py")
run = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(run)


@pytest.mark.parametrize("threads", [1, 2])
@pytest.mark.parametrize("numeric", [False, True])
def test_mapping_sweep_keeps_all_outputs_and_wrapper_selects_correct_mapping(
        tmp_path, threads, numeric):
    simulator = run._find_simulator_executable()
    if simulator is None:
        pytest.skip("Release simulator has not been built")

    dag = tmp_path / "same.dag"
    dag.write_text(("DAG_IDS 1\n" if numeric else "") + "OP x COMM 0 1\n")
    near = tmp_path / "near" / "mapping.csv"
    far = tmp_path / "far" / "mapping.csv"
    near.parent.mkdir()
    far.parent.mkdir()
    # Equal basenames must not collide. Exercise CRLF and no final newline too.
    near.write_bytes(b"logical,physical\r\n0,0\r\n1,4\r\n")
    far.write_bytes(b"logical,physical\n0,0\n1,15")
    results = tmp_path / "results"
    results.mkdir()
    config = tmp_path / "config.txt"
    config.write_text(
        f"TraceProtocol {dag}\n"
        f"TraceProtocol {dag} {near}\n"
        f"TraceProtocol {dag} {far}\n"
        "Mesh 4 4\nDijkstraRouting\nMinimumAverageArbiter\n"
        "numRepeats 2\nNoOpGenerator\n")
    completed = subprocess.run(
        [str(simulator), "--config", str(config), "--data", str(tmp_path),
         "--results-dir", str(results)],
        cwd=tmp_path, env={**os.environ, "OMP_NUM_THREADS": str(threads)},
        capture_output=True, text=True, timeout=30)
    assert completed.returncode == 0, completed.stdout + completed.stderr
    for kind in ("statistics", "heatmap", "trace_timing", "trace_validation"):
        assert len(list(results.glob(f"{kind}_*"))) == 6

    selected = set()
    for mapping, end_cycle in ((None, 2), (near, 2), (far, 7)):
        plan = {"dag_path": dag, "graph_name": "Mesh4x4", "results_dir": results,
                "num_repeats": 2, "run_name": "mapping sweep"}
        if mapping is not None:
            plan["mapping_csv"] = mapping
        for repeat in range(2):
            timing = run._combo_file(plan, "trace_timing", "DijkstraRouting",
                                     "MinimumAverageArbiter", repeat)
            selected.add(timing.name)
            # Timing endpoints stay logical even though physical routes differ.
            assert timing.read_text().splitlines()[1] == f"x COMM 0 1 0 {end_cycle}"
            row = run._validate_combo(plan, "DijkstraRouting", "MinimumAverageArbiter",
                                      repeat)
            assert row["n_comm"] == 1
            assert row["avgLat"] == end_cycle
            assert row["makespan"] == end_cycle + 1
            if mapping is None:
                suffix = f"_Repeat{repeat}" if repeat else ""
                assert timing.name == (
                    "trace_timing_TraceProtocol_same_Mesh4x4_DijkstraRouting_"
                    f"MinimumAverageArbiter{suffix}")
    assert len(selected) == 6

    # Moving an unchanged mapping must not change its output identity.
    relocated = tmp_path / "relocated.csv"
    relocated.write_bytes(near.read_bytes())
    plan["mapping_csv"] = relocated
    assert run._validate_combo(plan, "DijkstraRouting", "MinimumAverageArbiter", 0)[
        "makespan"] == 3

    # Existing outputs for another placement must never satisfy this request.
    wrong = tmp_path / "wrong.csv"
    wrong.write_text("logical,physical\n0,0\n1,8\n")
    plan["mapping_csv"] = wrong
    with pytest.raises(run.StageError, match="found 0"):
        run._combo_file(plan, "trace_timing", "DijkstraRouting", "MinimumAverageArbiter", 0)
