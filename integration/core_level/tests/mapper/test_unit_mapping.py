"""Unit tests for core-level unit_mapping.py (flat unit id <-> block-layout grid).

Run from anywhere:  python tests/mapper/test_unit_mapping.py
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
from unit_mapping import (core_unit, grid_to_unit, unit_core_local,  # noqa: E402
                          unit_node, unit_to_grid)

fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


# spot values on the reference config (node_grid 7x8 -> node_cols=8, core_grid 6x6)
# expected positions verified against the user's example layout by hand
for unit, want in ((0, (0, 0)), (5, (5, 0)), (6, (0, 1)), (35, (5, 5)),
                   (36, (6, 0)), (41, (11, 0)), (71, (11, 5)),
                   (252, (42, 0)), (288, (0, 6)), (2015, (47, 41))):
    got = unit_to_grid(unit, 8, 6, 6)
    check(got == want, f"unit_to_grid({unit}, 8, 6, 6) == {want}, got {got}")

# id composition / decomposition (cores_per_node = 36)
check(core_unit(1, 0, 36) == 36, "core_unit(1, 0, 36) == 36")
check(core_unit(55, 35, 36) == 2015, "core_unit(55, 35, 36) == 2015")
check(unit_node(71, 36) == 1 and unit_core_local(71, 36) == 35,
      "unit 71 == node 1, core_local 35")
check(unit_node(2015, 36) == 55 and unit_core_local(2015, 36) == 35,
      "unit 2015 == node 55, core_local 35")

# the user's example: first flat row (y=0) = node blocks 0..7, cores 0..5 each
row0 = [n * 36 + c for n in range(8) for c in range(6)]
got_row0 = sorted(grid_to_unit(x, 0, 8, 6, 6) for x in range(48))
check(got_row0 == row0, "flat row y=0 holds units [n*36+c for n in 0..7 for c in 0..5]")
check(all(unit_to_grid(u, 8, 6, 6)[1] == 0 for u in row0), "all row-0 units sit at y=0")

# round-trips over several grid shapes (node_cols, core_cols, core_rows)
for node_cols, core_cols, core_rows in ((8, 6, 6), (2, 2, 2), (2, 3, 1), (1, 3, 2), (13, 1, 1)):
    total = 4 * node_cols * core_cols * core_rows  # 4 node-rows worth of units
    ok = all(grid_to_unit(*unit_to_grid(u, node_cols, core_cols, core_rows),
                          node_cols, core_cols, core_rows) == u for u in range(total))
    check(ok, f"node_cols={node_cols}, core {core_rows}x{core_cols}: unit -> (x,y) -> unit round-trip")
    ok = all(unit_to_grid(grid_to_unit(x, y, node_cols, core_cols, core_rows),
                          node_cols, core_cols, core_rows) == (x, y)
             for y in range(2 * core_rows) for x in range(node_cols * core_cols))
    check(ok, f"node_cols={node_cols}, core {core_rows}x{core_cols}: (x,y) -> unit -> (x,y) round-trip")

# invalid inputs raise
for fn, args, tag in ((unit_to_grid, (-1, 8, 6, 6), "negative unit id"),
                       (grid_to_unit, (-1, 0, 8, 6, 6), "negative x"),
                       (grid_to_unit, (0, -1, 8, 6, 6), "negative y"),
                       (core_unit, (-1, 0, 36), "negative node id"),
                       (core_unit, (0, -1, 36), "negative core local id"),
                       (unit_node, (-1, 36), "negative unit id (unit_node)"),
                       (unit_core_local, (-1, 36), "negative unit id (unit_core_local)")):
    try:
        fn(*args)
        check(False, f"{tag}: ValueError raised")
    except ValueError:
        check(True, f"{tag}: ValueError raised")

print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)