"""Real-config test for topology_mapper.py: the actual WSE system.json.

Runs the mapper on both sections of the real config into a temp dir, verifies
the graph independently (graph_check + NoC built-in convention), and pins the
checked-in data/Wafer56 byte-exactly (regenerate it with the mapper if an
intended mapper change alters output).
Run from anywhere:  python tests/mapper/test_mapper_real.py
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
NODE = os.path.join(HERE, "..", "..")              # integration/node_level
REPO = os.path.join(NODE, "..", "..")              # workspace root
MAPPER = os.path.join(NODE, "topology_mapper.py")
SYSTEM_JSON = os.path.join(REPO, "wse-workload-generator", "configs", "system.json")
MESH44 = os.path.join(REPO, "noc-simulator", "data", "Mesh4x4")
WAFER56 = os.path.join(REPO, "noc-simulator", "data", "Wafer56")
sys.path.insert(0, HERE)
from graph_check import derive_convention, check_graph  # noqa: E402

TMP = tempfile.mkdtemp(prefix="mapper_real_")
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
    num_nodes, (rows, cols) = cfg[section]["num_nodes"], cfg[section]["node_grid"]
    out = os.path.join(TMP, f"Wafer_{section}")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", SYSTEM_JSON,
                        "--section", section, "--out", out], capture_output=True, text=True)
    ok = r.returncode == 0
    check(ok, f"{section}: mapper runs clean ({num_nodes} nodes, grid {rows}x{cols})"
              + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1] if r.stderr else ''})"))
    if not ok:
        continue
    try:
        check_graph(out, num_nodes, rows, cols, "MeshCore", conv)
        check(True, f"{section}: graph fully verified against NoC convention")
    except AssertionError as e:
        check(False, f"{section}: graph verification: {e}")
    with open(out) as fh:
        generated[section] = fh.read()

# decode/prefill grids are identical in this config -> identical graphs
if "decode" in generated and "prefill" in generated:
    same_grid = cfg["decode"]["node_grid"] == cfg["prefill"]["node_grid"]
    check((generated["decode"] == generated["prefill"]) == same_grid,
          f"decode/prefill graphs identical iff grids identical (same_grid={same_grid})")

# regression anchor: the checked-in data/Wafer56 equals fresh mapper output
with open(WAFER56) as fh:
    checked_in = fh.read()
check(checked_in == generated.get("decode"),
      "data/Wafer56 == fresh mapper output (if intended mapper change: re-run "
      "topology_mapper.py --out ../noc-simulator/data/Wafer56 to regenerate)")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
