"""Independent verifier for core-level NoC graph files (no mapper imports).

The direction convention (which (dx, dy) each port name means) is DERIVED from
a built-in NoC mesh (e.g. data/Mesh4x4), not hard-coded, so mapper output is
checked against the simulator's own ground truth. The block-layout position
expectation is re-implemented here (NOT imported from unit_mapping) so the
check stays an independent cross-check of the mapper.
"""
DELTAS = {"North": None, "South": None, "East": None, "West": None}  # filled by derive_convention


def _parse(path):
    head, nodes, edges = None, {}, []
    with open(path) as fh:
        for ln, line in enumerate(fh, 1):
            f = line.split()
            if not f or f[0].startswith("#"):
                continue
            if f[0] == "HeadLine":
                assert len(f) == 4, f"L{ln}: bad HeadLine"
                head = tuple(int(x) for x in f[1:])
            elif f[0] == "NodeLine":
                assert len(f) == 5, f"L{ln}: bad NodeLine"
                nid = int(f[1])
                assert nid not in nodes, f"L{ln}: duplicate node {nid}"
                nodes[nid] = (int(f[2]), int(f[3]), f[4])
            elif f[0] == "EdgeLine":
                assert len(f) == 4, f"L{ln}: bad EdgeLine"
                edges.append((int(f[1]), f[2], int(f[3])))
            else:
                raise AssertionError(f"L{ln}: unknown line: {line.strip()[:40]}")
    assert head, "HeadLine missing"
    return head, nodes, edges


def derive_convention(mesh_path):
    """dir -> (dx, dy) from a built-in mesh's NodeLine coords + EdgeLine dirs."""
    _, nodes, edges = _parse(mesh_path)
    conv = {}
    for a, d, b in edges:
        dx = nodes[b][0] - nodes[a][0]
        dy = nodes[b][1] - nodes[a][1]
        assert (dx, dy) != (0, 0) and abs(dx) + abs(dy) == 1, f"{mesh_path}: non-adjacent edge {a}->{b}"
        if d in conv:
            assert conv[d] == (dx, dy), f"{mesh_path}: dir {d} used inconsistently"
        conv[d] = (dx, dy)
    assert set(conv) == set(DELTAS), f"{mesh_path}: dirs {sorted(conv)} != N/S/E/W"
    return conv


def check_graph(path, num_nodes, node_rows, node_cols, core_rows, core_cols, node_type, conv,
                positions=None):
    """Full independent check of a core-level mapper graph file. Returns (n_units, n_links)."""
    total = num_nodes * core_rows * core_cols
    flat_rows, flat_cols = node_rows * core_rows, node_cols * core_cols
    cppn = core_rows * core_cols
    if positions is not None:
        assert set(positions) == set(range(total)), "expected placement has incorrect unit ids"
        assert len(set(map(tuple, positions.values()))) == total, "expected placement has duplicate cells"
        at = {tuple(xy): unit for unit, xy in positions.items()}

    def _pos(unit):
        if positions is not None:
            return tuple(positions[unit])
        node, local = unit // cppn, unit % cppn
        return ((node % node_cols) * core_cols + local % core_cols,
                (node // node_cols) * core_rows + local // core_cols)

    def _unit_at(x, y):
        if positions is not None:
            return at[(x, y)]
        gx, cx = x // core_cols, x % core_cols
        gy, cy = y // core_rows, y % core_rows
        return (gy * node_cols + gx) * cppn + cy * core_cols + cx

    head, nodes, edges = _parse(path)
    n, max_x, max_y = head
    assert n == total, f"HeadLine nodes {n} != {total}"
    assert (max_x, max_y) == (flat_cols - 1, flat_rows - 1), \
        f"HeadLine max ({max_x},{max_y}) != ({flat_cols - 1},{flat_rows - 1})"

    # nodes: exact id set, block-layout coords, type, in-bounds
    assert set(nodes) == set(range(total)), "unit ids != 0..N-1"
    for unit, (x, y, t) in nodes.items():
        assert (x, y) == _pos(unit), \
            f"unit {unit} at ({x},{y}), expected placement {_pos(unit)}"
        assert t == node_type, f"unit {unit}: type {t} != {node_type}"
        assert 0 <= x <= max_x and 0 <= y <= max_y, f"unit {unit} out of bounds"

    # Reconstruct complete aligned rectangles independently of production validation.
    if positions is not None:
        seen_blocks = set()
        for node in range(num_nodes):
            coords = {(nodes[u][0], nodes[u][1]) for u in range(node * cppn, (node + 1) * cppn)}
            min_x, min_y = min(x for x, _ in coords), min(y for _, y in coords)
            assert min_x % core_cols == 0 and min_y % core_rows == 0, "unaligned node block"
            assert coords == {(x, y) for y in range(min_y, min_y + core_rows)
                              for x in range(min_x, min_x + core_cols)}, "incomplete node rectangle"
            assert (min_x, min_y) not in seen_blocks, "mixed ownership"
            seen_blocks.add((min_x, min_y))

    # edges: direction consistent with derived convention, reverse present, adjacency exact
    rev = {d: rd for d, (dx, dy) in conv.items() for rd, (rx, ry) in conv.items() if (rx, ry) == (-dx, -dy)}
    edge_set = set(edges)
    assert len(edge_set) == len(edges), "duplicate EdgeLines"
    adj = set()
    for a, d, b in edge_set:
        ax, ay, _ = nodes[a]
        bx, by, _ = nodes[b]
        assert (bx - ax, by - ay) == conv[d], \
            f"edge {a} {d} {b}: delta ({bx - ax},{by - ay}) != convention {conv[d]}"
        assert (b, rev[d], a) in edge_set, f"edge {a} {d} {b}: reverse {b} {rev[d]} {a} missing"
        adj.add((min(a, b), max(a, b)))

    expected_adj = set()
    for y in range(flat_rows):
        for x in range(flat_cols):
            u = _unit_at(x, y)
            if x + 1 < flat_cols:
                v = _unit_at(x + 1, y)
                expected_adj.add((min(u, v), max(u, v)))
            if y + 1 < flat_rows:
                v = _unit_at(x, y + 1)
                expected_adj.add((min(u, v), max(u, v)))
    assert adj == expected_adj, (f"link set mismatch: missing {sorted(expected_adj - adj)[:3]}, "
                                 f"extra {sorted(adj - expected_adj)[:3]}")
    return n, len(adj)
