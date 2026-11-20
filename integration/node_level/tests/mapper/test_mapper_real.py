"""Real-config test for topology_mapper.py: the actual WSE system.json.

Runs the mapper on both sections of the real config into a temp dir and checks
the mapping against the simulator's own Mesh <cols> <rows>: it must be numbered
row by row (the mapper's assumption), and the identity placement must put every
WSE node on the mesh node at its cell.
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
sys.path.insert(0, HERE)
from mapping_check import check_mapping, row_major_cells, simulator_mesh  # noqa: E402

TMP = tempfile.mkdtemp(prefix="mapper_real_")
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


with open(SYSTEM_JSON) as fh:
    cfg = json.load(fh)

# the simulator's mesh of the decode grid is numbered row by row
num_nodes, (rows, cols) = cfg["decode"]["num_nodes"], cfg["decode"]["node_grid"]
cell_to_node = simulator_mesh(cols, rows)
check(cell_to_node == row_major_cells(rows, cols),
      f"the simulator's Mesh {cols} {rows} is numbered row by row")

generated = {}
for section in ("decode", "prefill"):
    num_nodes, (rows, cols) = cfg[section]["num_nodes"], cfg[section]["node_grid"]
    out = os.path.join(TMP, f"Wafer_{section}.csv")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", SYSTEM_JSON,
                        "--section", section, "--out", out], capture_output=True, text=True)
    ok = r.returncode == 0
    check(ok, f"{section}: mapper runs clean ({num_nodes} nodes, grid {rows}x{cols})"
              + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1] if r.stderr else ''})"))
    if not ok:
        continue
    try:
        cells = {nid: (nid % cols, nid // cols) for nid in range(num_nodes)}
        check_mapping(out, cells, cell_to_node)
        check(True, f"{section}: identity placement lands on the simulator's mesh nodes")
    except AssertionError as e:
        check(False, f"{section}: mapping verification: {e}")
    with open(out) as fh:
        generated[section] = fh.read()

# decode/prefill grids are identical in this config -> identical mappings
if "decode" in generated and "prefill" in generated:
    same_grid = cfg["decode"]["node_grid"] == cfg["prefill"]["node_grid"]
    check((generated["decode"] == generated["prefill"]) == same_grid,
          f"decode/prefill mappings identical iff grids identical (same_grid={same_grid})")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
