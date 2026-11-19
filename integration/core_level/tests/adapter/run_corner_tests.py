"""Corner battery for trace_schedule.py: loud failures, value validation,
and dropped-transfer contraction. Bad fixtures are generated into a temp dir.

From the repository root: python integration/core_level/tests/adapter/run_corner_tests.py
"""
import os
import json
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.join(HERE, "..", "..")              # integration/core_level
ADAPTER = os.path.join(CORE, "trace_schedule.py")
from mini_cases import SYSTEM as MINI_SYSTEM

TMP = tempfile.mkdtemp(prefix="adapter_corner_")
SYSTEM = os.path.join(TMP, "system.json")
with open(SYSTEM, "w") as stream:
    json.dump(MINI_SYSTEM, stream)
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


def make_fixture(name, files, complete=True):
    """files: {(node, core): "line1\\nline2..."} -> traces dir path.

    Unless complete=False, materialize all 2 nodes x 2 cores, using empty
    files for unspecified cores. Production inputs are never sparse, so the
    fixtures obey the same complete-export contract."""
    tdir = os.path.join(TMP, name)
    for (node, core), text in files.items():
        d = os.path.join(tdir, f"node_{node}", "decode0")
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, f"core_{core}.csv"), "w", encoding="utf-8") as fh:
            fh.write(text)
    if complete:
        for node in range(2):
            d = os.path.join(tdir, f"node_{node}", "decode0")
            os.makedirs(d, exist_ok=True)
            for core in range(2):
                path = os.path.join(d, f"core_{core}.csv")
                if not os.path.exists(path):
                    open(path, "w").close()
    return tdir


def run(tdir, extra=()):
    out = os.path.join(TMP, "out.dag")
    return subprocess.run([sys.executable, ADAPTER,
                           "--traces_dir", tdir, "--iter", "decode0",
                           "--system_config", SYSTEM,
                           "--gemm_rate", "10", "--elem_rate", "2",
                           "--out", out, *extra],
                          capture_output=True, text=True)


# --- loud failures ----------------------------------------------------------

CASES = [
    ("unknown opcode", {"(0, 0)": "0 NORK 1 2\t\t;x\n"}, "unknown opcode"),
    ("dep on unknown instruction", {"(0, 0)": "0 GEMM 2 2 2 [5]\t\t;x\n"}, "unknown instruction"),
    ("endpoint out of range", {"(0, 0)": "0 READ 9 100\t\t;x\n"}, "out of range"),
    ("non-contiguous gids", {"(0, 0)": "0 GEMM 2 2 2\t\t;a\n2 GEMM 2 2 2\t\t;b\n"}, "contiguous"),
    ("malformed MULTICAST", {"(0, 0)": "0 MULTICAST 0 30\t\t;x\n"}, "MULTICAST needs"),
    ("negative GEMM dimension", {"(0, 0)": "0 GEMM 2 -1 2\t\t;x\n"},
     "GEMM dimensions must be non-negative"),
    ("negative ADD dimension", {"(0, 0)": "0 ADD 2 -1 2\t\t;x\n"},
     "ADD dimensions must be non-negative"),
    ("negative READ size", {"(0, 0)": "0 READ 0 -1\t\t;x\n"},
     "READ transfer size must be non-negative"),
    ("negative WRITE size", {"(0, 0)": "0 WRITE 2 -1\t\t;x\n"},
     "WRITE transfer size must be non-negative"),
    ("negative COPY size", {"(0, 0)": "0 COPY 0 2 -1\t\t;x\n"},
     "COPY transfer size must be non-negative"),
    ("negative MULTICAST size", {"(0, 0)": "0 MULTICAST 0 2 -1\t\t;x\n"},
     "MULTICAST transfer size must be non-negative"),
    ("occurrence mismatch",
     {"(0, 0)": "0 BARRIER hm\t\t;b\n1 BARRIER hm\t\t;b\n",
      "(0, 1)": "0 BARRIER hm\t\t;b\n"}, "occurrence counts"),
    ("missing node", {"(0, 0)": "0 GEMM 2 2 2\t\t;x\n"}, "missing"),
]
for name, files, want in CASES:
    tdir = make_fixture(name.replace(" ", "_"),
                        {tuple(k.strip("()").split(", ")): v for k, v in files.items()},
                        complete=(name != "missing node"))
    r = run(tdir)
    out = r.stderr + r.stdout
    check(r.returncode != 0 and want in out,
          f"{name}: rejected with '{want}' (rc={r.returncode})")

# Cross-core barrier orders can create a cycle even though every individual
# trace only references earlier local instructions.  The streaming path keeps
# a compact gate-only topological check for this case.
tdir = make_fixture(
    "barrier_cycle",
    {(0, 0): "0 BARRIER ha\t\t;a\n1 BARRIER hb\t\t;b\n",
     (0, 1): "0 BARRIER hb\t\t;b\n1 BARRIER ha\t\t;a\n"})
r = run(tdir)
check(r.returncode != 0 and "DAG has a cycle" in r.stderr + r.stdout,
      "cross-core barrier cycle: rejected")

# First-seen gate order is only an output-order convention, not a topological
# order. A later core may add a valid backwards-in-file gate dependency.
tdir = make_fixture(
    "reverse_gate_order",
    {(0, 0): "0 BARRIER ha\t\t;a\n",
     (0, 1): "0 BARRIER hb\t\t;b\n1 BARRIER ha\t\t;a\n"})
r = run(tdir)
check(r.returncode == 0, "acyclic reverse gate order: accepted")
if r.returncode == 0:
    with open(os.path.join(TMP, "out.dag"), encoding="utf-8") as fh:
        dag = fh.read()
    check("DEP b_ha_0 b_hb_0" in dag,
          "acyclic reverse gate order: dependency preserved")

# The input-size guard must fire before either adapter path starts parsing.
tdir = make_fixture("size_cap", {(0, 0): "0 GEMM 2 2 2\t\t;x\n"})
r = run(tdir, ("--max_trace_gib", "0.000000001"))
out = r.stderr + r.stdout
check(r.returncode != 0 and "exceeding --max_trace_gib" in out,
      "trace size cap: oversized input rejected before parsing")

# Invalid standalone CLI model parameters must fail before loading inputs.
for name, flag, value, want in [
        ("negative packet size", "--bytes_per_packet", "-1", "must be zero or positive"),
        ("zero GEMM rate", "--gemm_rate", "0", "--gemm_rate must be positive"),
        ("negative GEMM rate", "--gemm_rate", "-1", "--gemm_rate must be positive"),
        ("zero element rate", "--elem_rate", "0", "--elem_rate must be positive"),
        ("negative element rate", "--elem_rate", "-1", "--elem_rate must be positive"),
]:
    r = run(tdir, (flag, value))
    check(r.returncode != 0 and want in r.stderr + r.stdout,
          f"{name}: rejected with '{want}'")

# The adapter is also a standalone tool, so it must enforce the complete trace
# layout itself instead of relying only on the wrapper's generation checks.
tdir = make_fixture("missing_core", {(0, 0): "0 GEMM 2 2 2\t\t;x\n"})
os.unlink(os.path.join(tdir, "node_1", "decode0", "core_1.csv"))
r = run(tdir)
check(r.returncode != 0 and "node 1: missing core ids [1]" in r.stderr + r.stdout,
      "missing core file: rejected")

tdir = make_fixture("out_of_range_core", {(0, 0): "0 GEMM 2 2 2\t\t;x\n"})
open(os.path.join(tdir, "node_0", "decode0", "core_2.csv"), "w").close()
r = run(tdir)
check(r.returncode != 0 and "unexpected core ids [2]" in r.stderr + r.stdout,
      "out-of-range core id: rejected")

tdir = make_fixture("malformed_core", {(0, 0): "0 GEMM 2 2 2\t\t;x\n"})
open(os.path.join(tdir, "node_0", "decode0", "core_bad.csv"), "w").close()
r = run(tdir)
check(r.returncode != 0 and "malformed core entries ['core_bad.csv']" in r.stderr + r.stdout,
      "malformed core filename: rejected")

tdir = make_fixture("duplicate_core", {(0, 0): "0 GEMM 2 2 2\t\t;x\n"})
open(os.path.join(tdir, "node_0", "decode0", "core_01.csv"), "w").close()
r = run(tdir)
check(r.returncode != 0 and "duplicate core ids [1]" in r.stderr + r.stdout,
      "duplicate numeric core id: rejected")

tdir = make_fixture("unexpected_node", {(0, 0): "0 GEMM 2 2 2\t\t;x\n"})
os.makedirs(os.path.join(tdir, "node_2", "decode0"))
r = run(tdir)
check(r.returncode != 0 and "unexpected node ids [2]" in r.stderr + r.stdout,
      "unexpected node id: rejected")

# --- positive corner: MULTICAST self-dst dropped, cross-node dst kept ------

tdir = make_fixture("mc_self_dst", {(0, 0): "0 MULTICAST 0 0 2 30\t\t;op_m\n"})
r = run(tdir)
ok = r.returncode == 0
check(ok, "multicast self-dst: adapter runs clean"
          + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1]})"))
if ok:
    with open(os.path.join(TMP, "out.dag"), encoding="utf-8") as fh:
        dag = fh.read()
    check("OP c0_i0_d2 COMM 0 2" in dag, "multicast self-dst: cross-node dst kept (c0_i0_d2)")
    check("_d0" not in dag, "multicast self-dst: self dst dropped (no _d0)")
    check(sum(1 for ln in dag.splitlines() if ln.startswith("OP ") and " COMM " in ln) == 1,
          "multicast self-dst: exactly one COMM op")

# Every communication opcode treats a zero-byte instruction as no traffic.
for op, instruction in [
        ("READ", "READ 2 0"),
        ("WRITE", "WRITE 2 0"),
        ("COPY", "COPY 0 2 0"),
        ("MULTICAST", "MULTICAST 0 2 0"),
]:
    tdir = make_fixture(f"zero_{op.lower()}",
                        {(0, 0): f"0 {instruction}\t\t;zero\n"})
    r = run(tdir, ("--bytes_per_packet", "64"))
    ok = r.returncode == 0
    check(ok, f"zero-byte {op}: adapter runs clean")
    if ok:
        with open(os.path.join(TMP, "out.dag"), encoding="utf-8") as fh:
            dag = fh.read()
        check(not any(line.startswith("OP ") and " COMM " in line
                      for line in dag.splitlines()),
              f"zero-byte {op}: no packet emitted")
        check(f"zero-byte transfers dropped: {op}=1" in r.stdout,
              f"zero-byte {op}: reported separately from self-transfers")

# A successor of a dropped zero-byte transfer must inherit its predecessors.
tdir = make_fixture("zero_contract", {(0, 0):
    "0 GEMM 2 2 2\t\t;before\n"
    "1 WRITE 2 0 [0]\t\t;zero\n"
    "2 ADD 2 [1]\t\t;after\n"})
r = run(tdir, ("--bytes_per_packet", "64"))
ok = r.returncode == 0
check(ok, "zero-byte contraction: adapter runs clean")
if ok:
    with open(os.path.join(TMP, "out.dag"), encoding="utf-8") as fh:
        dag = fh.read()
    check("OP c0_i1" not in dag, "zero-byte contraction: dropped op is absent")
    check("DEP c0_i2 c0_i0" in dag,
          "zero-byte contraction: successor inherits dropped op's predecessor")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
