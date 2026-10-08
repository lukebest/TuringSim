# Negative tests for TraceProtocol: malformed DAGs and dependency cycles
# must kill the run (nonzero exit), never simulate garbage.
#
# MSVC prints no message for an uncaught C++ exception, so failure STAGE is
# asserted via log markers instead of error text:
#   - parse errors: "CREATING PROTOCOL" printed, "CREATED PROTOCOL" not
#     (loadDag runs inside the constructor)
#   - deadlock: ">>> RUNNING" printed, but no statistics file written
#     (writeMetrics never reached)
import glob
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sim_runner import run_sim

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
    workdir = tempfile.mkdtemp(prefix='proto_err_')
    failures = []
    for name, dag, stage in CASES:
        if dag is None:
            dag_path = os.path.join(workdir, 'does_not_exist.dag')
        else:
            dag_path = os.path.join(workdir, name + '.dag')
            with open(dag_path, 'w') as f:
                f.write(dag)
        rc, out, res = run_sim(dag_path, graph='Mesh4x4', timeout=60)
        stats = glob.glob(os.path.join(res, 'statistics_*'))
        errs = []
        if rc == 0:
            errs.append("run unexpectedly succeeded (exit 0)")
        if stage == "construct":
            if "CREATING PROTOCOL" not in out or "CREATED PROTOCOL" in out:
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
    print(f"\n{len(CASES) - len(failures)}/{len(CASES)} error cases passed")
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
