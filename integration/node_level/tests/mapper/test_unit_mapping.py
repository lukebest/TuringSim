"""Unit tests for unit_mapping.py (id <-> grid position, row-major).

Run from anywhere:  python tests/mapper/test_unit_mapping.py
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
from unit_mapping import wse_node_to_grid, grid_to_wse_node  # noqa: E402

fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


# spot values (cols=8, the Wafer56 decode grid)
for nid, want in ((0, (0, 0)), (7, (7, 0)), (8, (0, 1)), (55, (7, 6))):
    got = wse_node_to_grid(nid, 8)
    check(got == want, f"wse_node_to_grid({nid}, 8) == {want}, got {got}")

# round-trip both directions over several grid widths
for cols in (1, 2, 7, 8, 13):
    ok = all(grid_to_wse_node(*wse_node_to_grid(i, cols), cols) == i for i in range(3 * cols))
    check(ok, f"cols={cols}: id -> (x,y) -> id round-trip")
    ok = all(wse_node_to_grid(grid_to_wse_node(x, y, cols), cols) == (x, y)
             for x in range(cols) for y in range(4))
    check(ok, f"cols={cols}: (x,y) -> id -> (x,y) round-trip")

# invalid inputs raise
for fn, args, tag in ((wse_node_to_grid, (-1, 8), "negative node id"),
                      (grid_to_wse_node, (-1, 0, 8), "negative x"),
                      (grid_to_wse_node, (0, -1, 8), "negative y")):
    try:
        fn(*args)
        check(False, f"{tag}: ValueError raised")
    except ValueError:
        check(True, f"{tag}: ValueError raised")

print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
