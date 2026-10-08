"""Real-workload test for trace_schedule.py: the existing WG trace tree.

Runs the adapter on wse-workload-generator/output/traces/decode (iteration
decode0 - currently a single layer, decode10, bsz=1024, ~2.5M instructions)
and asserts the DAG passes all static checks (the adapter fails loudly
otherwise) with the audit lines printed. The DAG is written to a temp file
and deleted - this test measures and reports, it does not keep artifacts.

SKIPs cleanly if the trace tree is absent.

Run from anywhere:  python tests/adapter/test_adapter_real.py
"""
import os
import re
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.join(HERE, "..", "..")              # integration/core_level
REPO = os.path.join(CORE, "..", "..")              # workspace root
ADAPTER = os.path.join(CORE, "trace_schedule.py")
TRACES = os.path.join(REPO, "wse-workload-generator", "output", "traces", "decode")
SYSTEM = os.path.join(REPO, "wse-workload-generator", "configs", "system.json")

if not os.path.isdir(TRACES):
    print(f"SKIP: no trace tree at {TRACES} (regenerate via the WG stage 2)")
    sys.exit(0)

fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


out = os.path.join(tempfile.mkdtemp(prefix="adapter_real_"), "cores2016_decode0.dag")
t0 = time.perf_counter()
r = subprocess.run([sys.executable, ADAPTER,
                    "--traces_dir", TRACES, "--iter", "decode0",
                    "--system_config", SYSTEM, "--out", out],
                   capture_output=True, text=True)
elapsed = time.perf_counter() - t0

print(r.stdout.strip())
if r.stderr.strip():
    print("STDERR:", r.stderr.strip())
check(r.returncode == 0, f"adapter runs clean on the real tree ({elapsed:,.1f}s)")
if r.returncode != 0:
    print("FAILURES: 1")
    sys.exit(1)

for tag in ("[traces]", "[ops]", "[drop]", "[barriers]", "[packets]", "[dag]"):
    check(tag in r.stdout, f"audit line {tag} printed")

m = re.search(r"\[dag\] ([\d,]+) ops \(COMM=([\d,]+) COMPUTE=([\d,]+) BARRIER=([\d,]+)\), "
              r"([\d,]+) DEP lines, ([\d,]+) edges", r.stdout)
check(m is not None, "[dag] line parses")
if m:
    n_ops, n_comm, n_comp, n_bar = (int(x.replace(",", "")) for x in m.groups()[:4])
    check(n_ops == n_comm + n_comp + n_bar, "op counts sum to total")
    check(n_comm > 0 and n_comp > 0 and n_bar > 0, "all three op kinds present")

size_mb = os.path.getsize(out) / (1024 * 1024)
print(f"    measured: {elapsed:,.1f}s wall, DAG {size_mb:,.1f} MB "
      f"({m.group(1)} ops, {m.group(6)} edges)")
os.remove(out)
os.rmdir(os.path.dirname(out))

print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)