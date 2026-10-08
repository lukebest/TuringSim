"""Synthetic-grid tests for the core-level topology_mapper.py (temp configs).

Covers degenerate/small block grids, the real 7x8x6x6 shape, direction usage
on line grids, and the loud rejection paths (node_grid product mismatch,
missing core_grid). Every generated graph is verified independently by
graph_check against the NoC's own built-in-mesh convention.
Run from anywhere:  python tests/mapper/test_mapper_synthetic.py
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

TMP = tempfile.mkdtemp(prefix="mapper_core_syn_")
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


def run_mapper(num_nodes, node_rows, node_cols, core_rows, core_cols, drop_core_grid=False):
    cfg = os.path.join(TMP, f"sys_{num_nodes}_{node_rows}x{node_cols}_{core_rows}x{core_cols}.json")
    doc = {"decode": {"num_nodes": num_nodes, "node_grid": [node_rows, node_cols]}}
    if not drop_core_grid:
        doc["decode"]["core_grid"] = [core_rows, core_cols]
    with open(cfg, "w") as fh:
        json.dump(doc, fh)
    out = os.path.join(TMP, f"Cores_{num_nodes}_{node_rows}x{node_cols}_{core_rows}x{core_cols}")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", cfg, "--out", out],
                       capture_output=True, text=True)
    return r, out


conv = derive_convention(MESH44)
print(f"convention from Mesh4x4: {conv}")
check(conv == {"East": (0, 1), "West": (0, -1), "South": (1, 0), "North": (-1, 0)},
      "NoC built-in convention is South=+x along row, East=+y next row")

# (num_nodes, node_rows, node_cols, core_rows, core_cols)
for num_nodes, nr, nc, cr, cc in ((1, 1, 1, 1, 1),      # 1 unit, no links
                                  (2, 1, 2, 1, 2),      # flat 1x4 line
                                  (2, 2, 1, 2, 1),      # flat 4x1 line
                                  (4, 2, 2, 2, 2),      # 16 units, flat 4x4
                                  (6, 2, 3, 1, 2),      # 12 units, flat 2x6
                                  (56, 7, 8, 6, 6)):    # real shape: 2016 units, flat 42x48
    r, out = run_mapper(num_nodes, nr, nc, cr, cc)
    ok = r.returncode == 0
    check(ok, f"nodes {nr}x{nc} x cores {cr}x{cc} ({num_nodes * cr * cc} units): mapper runs clean"
              + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1] if r.stderr else ''})"))
    if not ok:
        continue
    try:
        n, links = check_graph(out, num_nodes, nr, nc, cr, cc, "MeshCore", conv)
        expected = (nc * cc - 1) * nr * cr + nc * cc * (nr * cr - 1)
        check(links == expected, f"nodes {nr}x{nc} x cores {cr}x{cc}: graph fully verified "
                                 f"({n} units, {links} links)")
    except AssertionError as e:
        check(False, f"nodes {nr}x{nc} x cores {cr}x{cc}: graph verification: {e}")

# direction usage on line grids: flat 1x4 = only South/North, flat 4x1 = only East/West
for tag, nr, nc, cr, cc, want_dirs in (("flat 1x4", 1, 2, 1, 2, {"South", "North"}),
                                        ("flat 4x1", 2, 1, 2, 1, {"East", "West"})):
    out = os.path.join(TMP, f"Cores_2_{nr}x{nc}_{cr}x{cc}")
    with open(out) as fh:
        dirs = {line.split()[2] for line in fh if line.startswith("EdgeLine")}
    check(dirs == want_dirs, f"{tag}: only {sorted(want_dirs)} used, got {sorted(dirs)}")

# node_grid product != num_nodes is rejected loudly
r, _ = run_mapper(10, 3, 3, 2, 2)
check(r.returncode != 0 and "node_grid" in r.stderr,
      f"node_grid mismatch rejected (rc={r.returncode})")

# missing core_grid is rejected loudly
r, _ = run_mapper(4, 2, 2, 2, 2, drop_core_grid=True)
check(r.returncode != 0 and "core_grid" in r.stderr,
      f"missing core_grid rejected (rc={r.returncode})")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)