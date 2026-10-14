"""Runs the complete core-level integration regression suite. Exit 0 iff all
runnable suites pass; real-artifact suites report SKIP when their generated
trace/DAG inputs are absent.

Run from anywhere:  python tests/run_all.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

SUITES = [
    ("mapper: unit_mapping", "mapper/test_unit_mapping.py"),
    ("mapper: synthetic grids", "mapper/test_mapper_synthetic.py"),
    ("mapper: real system.json", "mapper/test_mapper_real.py"),
    ("adapter: mini regression", "adapter/run_mini_test.py"),
    ("adapter: corner battery", "adapter/run_corner_tests.py"),
    ("adapter: real traces", "adapter/test_adapter_real.py"),
    ("mapping: identity artifacts and mapper", "mapping/test_mapping.py"),
    ("mapping: hierarchy, profiles and reuse", "mapping/test_mapping_integration.py"),
    ("mapping: fixed-block placement contract", "mapping/test_placement.py"),
    ("mapping: streaming traffic and exact costs", "mapping/test_traffic.py"),
    ("mapping: node-block initialization", "mapping/test_node_initialization.py"),
    ("mapping: fixed-block core search", "mapping/test_core_search.py"),
    ("protocol: synthetic exact-cycle", "protocol/test_synthetic.py"),
    ("protocol: error handling", "protocol/test_errors.py"),
    ("protocol: compact DAG loader", "protocol/test_loader.py"),
    ("protocol: 64-bit cycle fields", "protocol/test_cycle_widths.py"),
    ("protocol: real workload", "protocol/test_protocol_real.py"),
]

results = []
for name, rel in SUITES:
    path = os.path.join(HERE, rel)
    r = subprocess.run([sys.executable, path], capture_output=True, text=True)
    out = r.stdout + r.stderr
    skipped = r.returncode == 0 and out.lstrip().startswith("SKIP")
    status = "SKIP" if skipped else "PASS" if r.returncode == 0 else "FAIL"
    results.append((name, status))
    print(f"[{status}] {name}")
    if status != "PASS":
        print("\n".join("    " + ln for ln in out.splitlines()[:8]))

n_fail = sum(1 for _, s in results if s == "FAIL")
print(f"\n{len(results)} suites: {sum(1 for _, s in results if s == 'PASS')} passed, "
      f"{sum(1 for _, s in results if s == 'SKIP')} skipped, {n_fail} failed")
sys.exit(1 if n_fail else 0)
