"""Synthetic-grid tests for topology_mapper.py (temp configs, full graph checks).

Covers line/rectangular/square grids, the 1x1 degenerate case, and the
rows*cols != num_nodes rejection. Every generated graph is verified
independently by graph_check against the NoC's own built-in-mesh convention.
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
REPO = os.path.join(NODE, "..", "..")              # workspace root
MAPPER = os.path.join(NODE, "topology_mapper.py")
MESH44 = os.path.join(REPO, "noc-simulator", "data", "Mesh4x4")
sys.path.insert(0, HERE)
from graph_check import derive_convention, check_graph  # noqa: E402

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
    out = os.path.join(TMP, f"Wafer{num_nodes}_{rows}x{cols}")
    r = subprocess.run([sys.executable, MAPPER, "--system_config", cfg, "--out", out],
                       capture_output=True, text=True)
    return r, out


conv = derive_convention(MESH44)
print(f"convention from Mesh4x4: {conv}")
check(conv == {"East": (0, 1), "West": (0, -1), "South": (1, 0), "North": (-1, 0)},
      "NoC built-in convention is South=+x along row, East=+y next row")

for num_nodes, rows, cols in ((1, 1, 1), (8, 1, 8), (8, 8, 1), (6, 2, 3), (6, 3, 2),
                              (56, 7, 8), (65, 5, 13)):
    r, out = run_mapper(num_nodes, rows, cols)
    ok = r.returncode == 0
    check(ok, f"{rows}x{cols} ({num_nodes} nodes): mapper runs clean"
              + ("" if ok else f" (rc={r.returncode}; {r.stderr.strip().splitlines()[-1] if r.stderr else ''})"))
    if not ok:
        continue
    try:
        n, links = check_graph(out, num_nodes, rows, cols, "MeshCore", conv)
        expected = (cols - 1) * rows + cols * (rows - 1)
        check(links == expected, f"{rows}x{cols}: graph fully verified ({n} nodes, {links} links)")
    except AssertionError as e:
        check(False, f"{rows}x{cols}: graph verification: {e}")

# direction usage on line grids: 1x8 = only South/North, 8x1 = only East/West
for tag, rows, cols, want_dirs in (("1x8", 1, 8, {"South", "North"}),
                                   ("8x1", 8, 1, {"East", "West"})):
    out = os.path.join(TMP, f"Wafer{rows * cols}_{rows}x{cols}")
    with open(out) as fh:
        dirs = {line.split()[2] for line in fh if line.startswith("EdgeLine")}
    check(dirs == want_dirs, f"{tag}: only {sorted(want_dirs)} used, got {sorted(dirs)}")

# rows*cols != num_nodes is rejected loudly
r, _ = run_mapper(10, 3, 3)
check(r.returncode != 0 and "node_grid" in r.stderr,
      f"grid mismatch rejected (rc={r.returncode})")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
