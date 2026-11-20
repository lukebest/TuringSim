"""Synthetic-grid tests for topology_mapper.py (temp configs, full mapping checks).

Covers line/rectangular/square grids, the 1x1 degenerate case, and the
rows*cols != num_nodes rejection. Every mapping is verified independently by
mapping_check: the identity placement puts WSE node i at (i % cols, i // cols),
which on a row-major mesh is node i.
Run from anywhere:  python tests/mapper/test_mapper_synthetic.py
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
NODE = os.path.join(HERE, "..", "..")              # integration/node_level
MAPPER = os.path.join(NODE, "topology_mapper.py")
sys.path.insert(0, HERE)
from mapping_check import check_mapping, row_major_cells  # noqa: E402

TMP = tempfile.mkdtemp(prefix="mapper_syn_")
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


def run_mapper(num_nodes, rows, cols):
    cfg = os.path.join(TMP, f"sys_{num_nodes}_{rows}x{cols}.json")
    with open(cfg, "w") as fh:
        json.dump({"decode": {"num_nodes": num_nodes, "node_grid": [rows, cols]}}, fh)
    out = os.path.join(TMP, f"Wafer{num_nodes}_{rows}x{cols}.csv")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", cfg, "--out", out],
                       capture_output=True, text=True)
    return r, out


for num_nodes, rows, cols in ((1, 1, 1), (8, 1, 8), (8, 8, 1), (6, 2, 3), (6, 3, 2),
                              (56, 7, 8), (65, 5, 13)):
    r, out = run_mapper(num_nodes, rows, cols)
    ok = r.returncode == 0
    check(ok, f"{rows}x{cols} ({num_nodes} nodes): mapper runs clean"
              + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1] if r.stderr else ''})"))
    if not ok:
        continue
    try:
        cells = {nid: (nid % cols, nid // cols) for nid in range(num_nodes)}
        mapping = check_mapping(out, cells, row_major_cells(rows, cols))
        check(all(mapping[i] == i for i in mapping),
              f"{rows}x{cols}: identity placement is the identity permutation")
    except AssertionError as e:
        check(False, f"{rows}x{cols}: mapping verification: {e}")

# rows*cols != num_nodes is rejected loudly
r, _ = run_mapper(10, 3, 3)
check(r.returncode != 0 and "node_grid" in r.stderr,
      f"grid mismatch rejected (rc={r.returncode})")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
