# Negative tests for TraceProtocol: malformed DAGs and dependency cycles
# must kill the run (nonzero exit), never simulate garbage.
#
# Failure STAGE is asserted from the output:
#   - parse errors: no ">>> RUNNING", and the output names the error
#     ("TraceProtocol: ..." from the loader, "file not found: ..." at startup)
#   - deadlock: ">>> RUNNING" printed, but no statistics file written
#     (writeMetrics never reached)
# Copied from integration/node_level/tests/protocol/test_errors.py
# (core-level copy; runs on data/Mesh4x4 with the mapper's small core placement).
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
from sim_runner import run_sim                                   # noqa: E402

MAPPER = os.path.join(CORE, 'topology_mapper.py')
SMALL_GRAPH = os.path.join(CORE, '..', '..', 'noc-simulator', 'data', 'Mesh4x4')
TMP = tempfile.mkdtemp(prefix='proto_err_')
SYSCFG = os.path.join(TMP, 'sys.json')
with open(SYSCFG, 'w') as f:
    json.dump({"decode": {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 2]}}, f)
SMALL_MAPPING = os.path.join(TMP, 'Cores16.csv')
subprocess.run([sys.executable, MAPPER, '--system_config', SYSCFG,
                '--out', SMALL_MAPPING], check=True, capture_output=True)

CASES = [
    # (name, dag text or None (missing file), stage)
    ("missing_file", None, "construct"),
    ("bad_endpoint", "OP x COMM 0 99\n", "construct"),
    ("negative_cycles", "OP c COMPUTE -5\n", "construct"),
    ("duplicate_uid", "OP a COMM 0 1\nOP a COMM 1 2\n", "construct"),
    ("unknown_dep_uid", "OP a COMM 0 1\nDEP a ghost\n", "construct"),
    ("bad_op_type", "OP a FOO 1 2\n", "construct"),
    ("bad_line", "HELLO world\n", "construct"),
    ("dep_cycle", "OP a COMM 0 1\nOP b COMM 1 2\nDEP a b\nDEP b a\n", "run"),
    ("cycle_after_progress",
     "OP r COMM 0 1\nOP a COMM 1 2\nOP b COMM 2 3\nDEP a r\nDEP a b\nDEP b a\n",
     "run"),
]


def main():
    workdir = tempfile.mkdtemp(prefix='proto_err_dags_')
    failures = []
    for name, dag, stage in CASES:
        if dag is None:
            dag_path = os.path.join(workdir, 'does_not_exist.dag')
        else:
            dag_path = os.path.join(workdir, name + '.dag')
            with open(dag_path, 'w') as f:
                f.write(dag)
        rc, out, res = run_sim(dag_path, graph=SMALL_GRAPH, timeout=60, mapping=SMALL_MAPPING)
        stats = glob.glob(os.path.join(res, 'statistics_*'))
        errs = []
        if rc == 0:
            errs.append("run unexpectedly succeeded (exit 0)")
        if stage == "construct":
            if ">>> RUNNING" in out or ("TraceProtocol:" not in out and "file not found:" not in out):
                errs.append("failure did not happen during protocol construction")
        else:  # run stage
            if ">>> RUNNING" not in out:
                errs.append("failure did not happen during run()")
        if stats:
            errs.append("statistics file written despite failed run")
        if errs:
            failures.append(name)
            print(f"[FAIL] {name}  (results kept at {res})")
            for e in errs:
                print(f"       {e}")
        else:
            shutil.rmtree(res, ignore_errors=True)
            print(f"[PASS] {name}")

    shutil.rmtree(workdir, ignore_errors=True)
    shutil.rmtree(TMP, ignore_errors=True)
    print(f"\n{len(CASES) - len(failures)}/{len(CASES)} error cases passed")
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()