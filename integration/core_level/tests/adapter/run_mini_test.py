"""Mini regression for trace_schedule.py: hand-written fixtures, pinned DAGs.

Each case runs the adapter on a small trace set (2 nodes x 2 cores = 4 units)
and compares the emitted DAG byte-exactly against the hand-pinned
expectations in mini_cases.py
(deterministic emission: instruction ops in (core, gid) order, then gates in
first-seen order; DEP lines in emission order with sorted preds).

From the repository root: python integration/core_level/tests/adapter/run_mini_test.py
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.join(HERE, "..", "..")              # integration/core_level
ADAPTER = os.path.join(CORE, "trace_schedule.py")
from mini_cases import write_cases

TMP = tempfile.mkdtemp(prefix="adapter_mini_")
MINI = os.path.join(TMP, "inputs")
write_cases(MINI)
SYSTEM = os.path.join(MINI, "system.json")

# (case dir, bpp) - gemm_rate=10 / elem_rate=2 for all cases (easy hand math)
CASES = [("basic", 0), ("bpp", 30), ("occurrence", 0)]

fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


for case, bpp in CASES:
    tdir = os.path.join(MINI, case)
    out = os.path.join(TMP, f"{case}.dag")
    r = subprocess.run([sys.executable, ADAPTER,
                        "--traces_dir", tdir, "--iter", "decode0",
                        "--system_config", SYSTEM,
                        "--bytes_per_packet", str(bpp),
                        "--gemm_rate", "10", "--elem_rate", "2",
                        "--out", out], capture_output=True, text=True)
    ok = r.returncode == 0
    check(ok, f"{case}: adapter runs clean"
              + ("" if ok else f" (rc={r.returncode}; {(r.stderr or r.stdout).strip().splitlines()[-1]})"))
    if not ok:
        continue
    with open(out, encoding="utf-8") as fh:
        gl = fh.read().splitlines()                # EOL/trailing-newline agnostic
    with open(os.path.join(tdir, "expected.dag"), encoding="utf-8") as fh:
        wl = fh.read().splitlines()
    if gl == wl:
        check(True, f"{case}: DAG line-identical to expected.dag "
                    f"({len(gl)} lines)")
    else:
        diff = next((f"line {i}: got {gl[i]!r}, want {wl[i]!r}"
                     for i in range(max(len(gl), len(wl)))
                     if i >= len(gl) or i >= len(wl) or gl[i] != wl[i]), "?")
        check(False, f"{case}: DAG differs from expected.dag (first {diff})")
        for ln in (set(gl) ^ set(wl)):
            print(f"    only-{'got' if ln in gl else 'want'}: {ln}")

shutil.rmtree(TMP)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)