"""Real-config test for the core-level topology_mapper.py: the actual WSE system.json.

Runs the mapper on both sections of the real config into a temp dir and checks
each mapping independently (mapping_check: block layout) against the checked-in
standard mesh data/Cores2016, which must be the config's flat grid numbered row
by row (the mapper's assumption). Pins the reference numbers (2016 units) and
checks decode/prefill produce identical output iff their grids match.
Run from anywhere:  python tests/mapper/test_mapper_real.py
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
SYSTEM_JSON = os.path.join(REPO, "wse-workload-generator", "configs", "system.json")
CORES2016 = os.path.join(REPO, "noc-simulator", "data", "Cores2016")
sys.path.insert(0, HERE)
from mapping_check import check_mapping, mesh_positions, read_mapping, row_major_cells  # noqa: E402

TMP = tempfile.mkdtemp(prefix="mapper_core_real_")
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


with open(SYSTEM_JSON) as fh:
    cfg = json.load(fh)

# the standard mesh is the decode flat grid, numbered row by row
nr, nc = cfg["decode"]["node_grid"]
cr, cc = cfg["decode"]["core_grid"]
cell_to_node = {cell: nid for nid, cell in mesh_positions(CORES2016).items()}
check(cell_to_node == row_major_cells(nr * cr, nc * cc),
      f"data/Cores2016 is the {nr * cr}x{nc * cc} flat grid numbered row by row")

generated = {}
for section in ("decode", "prefill"):
    num_nodes, (nr, nc) = cfg[section]["num_nodes"], cfg[section]["node_grid"]
    cr, cc = cfg[section]["core_grid"]
    out = os.path.join(TMP, f"Cores_{section}.csv")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", SYSTEM_JSON,
                        "--section", section, "--out", out], capture_output=True, text=True)
    ok = r.returncode == 0
    check(ok, f"{section}: mapper runs clean ({num_nodes} nodes {nr}x{nc}, cores {cr}x{cc})"
              + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1] if r.stderr else ''})"))
    if not ok:
        continue
    try:
        n = check_mapping(out, num_nodes, nr, nc, cr, cc, cell_to_node=cell_to_node)
        check(True, f"{section}: block layout lands on data/Cores2016's nodes")
        if (num_nodes, nr, nc, cr, cc) == (56, 7, 8, 6, 6):
            check(n == 2016, f"{section}: reference numbers pinned (2016 units; got {n})")
    except AssertionError as e:
        check(False, f"{section}: mapping verification: {e}")
    with open(out) as fh:
        generated[section] = fh.read()

# decode/prefill grids are identical in this config -> identical mappings
if "decode" in generated and "prefill" in generated:
    same_grid = (cfg["decode"]["node_grid"] == cfg["prefill"]["node_grid"]
                 and cfg["decode"]["core_grid"] == cfg["prefill"]["core_grid"])
    check((generated["decode"] == generated["prefill"]) == same_grid,
          f"decode/prefill mappings identical iff grids identical (same_grid={same_grid})")

# spot-check the user's example layout in the actual decode output: the first
# flat row (mesh nodes 0..47) holds node blocks 0..7, cores 0..5 each, in x order
if "decode" in generated:
    unit_on = {node: unit for unit, node in read_mapping(os.path.join(TMP, "Cores_decode.csv")).items()}
    row0 = [n * 36 + c for n in range(8) for c in range(6)]
    check([unit_on[node] for node in range(48)] == row0,
          "decode mapping: flat row y=0 == [n*36+c for n in 0..7 for c in 0..5]")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
