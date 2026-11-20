"""Synthetic-grid tests for the core-level topology_mapper.py (temp configs).

Covers degenerate/small block grids, the real 7x8x6x6 shape, direction usage
and the loud rejection paths (node_grid product mismatch, missing core_grid).
Every mapping is verified independently by mapping_check against the block
layout on a row-major mesh.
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
MAPPER = os.path.join(CORE, "topology_mapper.py")
sys.path.insert(0, HERE)
from mapping_check import check_mapping, read_mapping  # noqa: E402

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
    out = os.path.join(TMP, f"Cores_{num_nodes}_{node_rows}x{node_cols}_{core_rows}x{core_cols}.csv")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", cfg, "--out", out],
                       capture_output=True, text=True)
    return r, out


# (num_nodes, node_rows, node_cols, core_rows, core_cols)
for num_nodes, nr, nc, cr, cc in ((1, 1, 1, 1, 1),      # 1 unit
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
        n = check_mapping(out, num_nodes, nr, nc, cr, cc)
        check(True, f"nodes {nr}x{nc} x cores {cr}x{cc}: mapping fully verified ({n} units)")
    except AssertionError as e:
        check(False, f"nodes {nr}x{nc} x cores {cr}x{cc}: mapping verification: {e}")

# pinned: 2x2 nodes of 2x2 cores on a 4x4 mesh, each node's cores in one block
out = os.path.join(TMP, "Cores_4_2x2_2x2.csv")
pinned = [0, 1, 4, 5, 2, 3, 6, 7, 8, 9, 12, 13, 10, 11, 14, 15]
check([read_mapping(out)[u] for u in range(16)] == pinned,
      "nodes 2x2 x cores 2x2: units 0..15 on mesh nodes " + ",".join(map(str, pinned)))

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