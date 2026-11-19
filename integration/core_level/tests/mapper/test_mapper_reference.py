"""Reference-config test for the core-level topology_mapper.py: a fixed test-owned system.json.

Runs the mapper on both sections of the fixed reference fixture into a temp dir, verifies
each graph independently (graph_check + NoC built-in convention + block layout),
pins the headline numbers for the reference config (2016 units, 3,942 links),
and checks decode/prefill produce identical output iff their grids match.
From the repository root: python integration/core_level/tests/mapper/test_mapper_reference.py
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.join(HERE, "..", "..")              # integration/core_level
REPO = os.path.join(CORE, "..", "..")              # workspace root
MAPPER = os.path.join(CORE, "topology_mapper.py")
MESH44 = os.path.join(REPO, "noc-simulator", "data", "Mesh4x4")
sys.path.insert(0, HERE)
from graph_check import derive_convention, check_graph  # noqa: E402
sys.path.insert(0, os.path.join(CORE, "tests"))
from reference_system import write_reference_system

TMP = tempfile.mkdtemp(prefix="mapper_core_reference_")
SYSTEM_JSON = os.path.join(TMP, "system.json")
write_reference_system(SYSTEM_JSON)
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


with open(SYSTEM_JSON) as fh:
    cfg = json.load(fh)
conv = derive_convention(MESH44)

generated = {}
for section in ("decode", "prefill"):
    num_nodes, (nr, nc) = cfg[section]["num_nodes"], cfg[section]["node_grid"]
    cr, cc = cfg[section]["core_grid"]
    out = os.path.join(TMP, f"Cores_{section}")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", SYSTEM_JSON,
                        "--section", section, "--out", out], capture_output=True, text=True)
    ok = r.returncode == 0
    check(ok, f"{section}: mapper runs clean ({num_nodes} nodes {nr}x{nc}, cores {cr}x{cc})"
              + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1] if r.stderr else ''})"))
    if not ok:
        continue
    try:
        n, links = check_graph(out, num_nodes, nr, nc, cr, cc, "MeshCore", conv)
        check(True, f"{section}: graph fully verified against NoC convention + block layout")
        if (num_nodes, nr, nc, cr, cc) == (56, 7, 8, 6, 6):
            check(n == 2016 and links == 3942,
                  f"{section}: reference numbers pinned (2016 units, 3942 links; got {n}, {links})")
    except AssertionError as e:
        check(False, f"{section}: graph verification: {e}")
    with open(out) as fh:
        generated[section] = fh.read()

# decode/prefill grids are identical in this config -> identical graphs
if "decode" in generated and "prefill" in generated:
    same_grid = (cfg["decode"]["node_grid"] == cfg["prefill"]["node_grid"]
                 and cfg["decode"]["core_grid"] == cfg["prefill"]["core_grid"])
    check((generated["decode"] == generated["prefill"]) == same_grid,
          f"decode/prefill graphs identical iff grids identical (same_grid={same_grid})")

# spot-check the user's example layout in the actual decode output: the first
# flat row holds node blocks 0..7, cores 0..5 each, in x order
if "decode" in generated:
    rows = {}
    for line in generated["decode"].splitlines():
        f = line.split()
        if f and f[0] == "NodeLine":
            rows.setdefault(int(f[3]), []).append(int(f[1]))
    row0 = [n * 36 + c for n in range(8) for c in range(6)]
    check(rows.get(0) == row0, "decode graph: flat row y=0 == [n*36+c for n in 0..7 for c in 0..5]")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)