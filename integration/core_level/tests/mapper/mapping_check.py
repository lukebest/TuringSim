"""Independent verifier for core-level topology_mapper.py output (no mapper imports).

The mapper writes a logical,physical CSV placing units on the NoC mesh. These
helpers read it and check that every unit sits on the mesh node at its expected
cell. The block-layout position expectation is re-implemented here (NOT
imported from unit_mapping) so the check stays an independent cross-check of
the mapper.
"""


def read_mapping(path):
    """logical,physical CSV -> {logical: physical}, format checked."""
    with open(path, encoding="utf-8") as fh:
        lines = fh.read().splitlines()
    assert lines and lines[0] == "logical,physical", "missing logical,physical header"
    mapping = {}
    for ln, line in enumerate(lines[1:], 2):
        logical, physical = (int(v) for v in line.split(","))
        assert logical not in mapping, f"L{ln}: logical {logical} mapped twice"
        mapping[logical] = physical
    assert len(set(mapping.values())) == len(mapping), "a physical node is used twice"
    return mapping


def mesh_positions(path):
    """{node id: (x, y)} from a topology file's node records."""
    positions = {}
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            f = line.split()
            if f and f[0] == "node":
                kv = dict(field.split("=", 1) for field in f[1:])
                positions[int(kv["id"])] = (int(kv["x"]), int(kv["y"]))
    return positions


def row_major_cells(rows, cols):
    """{(x, y): node id} for a mesh numbered row by row."""
    return {(x, y): y * cols + x for y in range(rows) for x in range(cols)}

def simulator_mesh(cols, rows):
    """{(x, y): node id} of the simulator's own `Mesh cols rows`, read back from
    the graph copy it writes (needs a built noc-simulator/build/simulator)."""
    import os
    import subprocess
    import tempfile
    repo = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "..", ".."))
    sim = os.path.join(repo, "noc-simulator", "build", "simulator")
    with tempfile.TemporaryDirectory(prefix="mesh_") as tmp:
        config = os.path.join(tmp, "config.txt")
        with open(config, "w", encoding="utf-8") as fh:
            fh.write(f"RequestProtocol\nMesh {cols} {rows}\nDijkstraRouting\n"
                     "MinimumAverageArbiter\nNoOpGenerator\n")
        subprocess.run([sim, "--config", config, "--data", tmp, "--results-dir", tmp],
                       check=True, capture_output=True)
        positions = mesh_positions(os.path.join(tmp, f"Mesh{cols}x{rows}"))
    return {cell: nid for nid, cell in positions.items()}



def check_mapping(path, num_nodes, node_rows, node_cols, core_rows, core_cols,
                  positions=None, cell_to_node=None):
    """Full independent check of a core-level mapping CSV. Returns the unit count.

    Every unit must sit on cell_to_node[cell] (default: the flat grid numbered
    row by row), where cell is the block layout or, when given, positions[unit];
    explicit positions must keep every node's cores in one complete aligned block.
    """
    total = num_nodes * core_rows * core_cols
    flat_rows, flat_cols = node_rows * core_rows, node_cols * core_cols
    cppn = core_rows * core_cols
    if cell_to_node is None:
        cell_to_node = row_major_cells(flat_rows, flat_cols)

    def _pos(unit):
        if positions is not None:
            return tuple(positions[unit])
        node, local = unit // cppn, unit % cppn
        return ((node % node_cols) * core_cols + local % core_cols,
                (node // node_cols) * core_rows + local // core_cols)

    if positions is not None:
        assert set(positions) == set(range(total)), "expected placement has incorrect unit ids"
        assert len(set(map(tuple, positions.values()))) == total, "expected placement has duplicate cells"
        seen_blocks = set()
        for node in range(num_nodes):
            coords = {_pos(u) for u in range(node * cppn, (node + 1) * cppn)}
            min_x, min_y = min(x for x, _ in coords), min(y for _, y in coords)
            assert min_x % core_cols == 0 and min_y % core_rows == 0, "unaligned node block"
            assert coords == {(x, y) for y in range(min_y, min_y + core_rows)
                              for x in range(min_x, min_x + core_cols)}, "incomplete node rectangle"
            assert (min_x, min_y) not in seen_blocks, "mixed ownership"
            seen_blocks.add((min_x, min_y))

    mapping = read_mapping(path)
    assert set(mapping) == set(range(total)), "unit ids != 0..N-1"
    for unit in range(total):
        x, y = _pos(unit)
        assert 0 <= x < flat_cols and 0 <= y < flat_rows, f"unit {unit} out of bounds"
        assert mapping[unit] == cell_to_node[(x, y)], \
            f"unit {unit} on node {mapping[unit]}, expected {cell_to_node[(x, y)]} at {(x, y)}"
    return total
