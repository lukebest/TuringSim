"""Independent verifier for NoC graph files (no mapper imports).

The direction convention (which (dx, dy) each port name means) is DERIVED from
a built-in NoC mesh (e.g. data/Mesh4x4), not hard-coded, so mapper output is
checked against the simulator's own ground truth.
"""
import re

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


def check_graph(path, num_nodes, rows, cols, node_type, conv):
    """Full independent check of a mapper-produced graph file. Returns (n_nodes, n_links)."""
    head, nodes, edges = _parse(path)
    n, max_x, max_y = head
    assert n == num_nodes, f"HeadLine nodes {n} != {num_nodes}"
    assert (max_x, max_y) == (cols - 1, rows - 1), f"HeadLine max ({max_x},{max_y}) != ({cols - 1},{rows - 1})"

    # nodes: exact id set, row-major coords, type, in-bounds
    assert set(nodes) == set(range(num_nodes)), "node ids != 0..N-1"
    for nid, (x, y, t) in nodes.items():
        assert (x, y) == (nid % cols, nid // cols), f"node {nid} at ({x},{y}), expected row-major ({nid % cols},{nid // cols})"
        assert t == node_type, f"node {nid}: type {t} != {node_type}"
        assert 0 <= x <= max_x and 0 <= y <= max_y, f"node {nid} out of bounds"

    # edges: direction consistent with derived convention, reverse present, adjacency exact
    rev = {d: rd for d, (dx, dy) in conv.items() for rd, (rx, ry) in conv.items() if (rx, ry) == (-dx, -dy)}
    edge_set = set(edges)
    assert len(edge_set) == len(edges), "duplicate EdgeLines"
    adj = set()
    for a, d, b in edge_set:
        ax, ay, _ = nodes[a]
        bx, by, _ = nodes[b]
        assert (bx - ax, by - ay) == conv[d], f"edge {a} {d} {b}: delta ({bx - ax},{by - ay}) != convention {conv[d]}"
        assert (b, rev[d], a) in edge_set, f"edge {a} {d} {b}: reverse {b} {rev[d]} {a} missing"
        adj.add((min(a, b), max(a, b)))

    expected_adj = set()
    for nid in range(num_nodes):
        x, y = nid % cols, nid // cols
        if x + 1 < cols:
            expected_adj.add((nid, nid + 1))
        if y + 1 < rows:
            expected_adj.add((nid, nid + cols))
    assert adj == expected_adj, (f"link set mismatch: missing {sorted(expected_adj - adj)[:3]}, "
                                 f"extra {sorted(adj - expected_adj)[:3]}")
    return n, len(adj)
