"""Independent verifier for topology_mapper.py output (no mapper imports).

The mapper writes a logical,physical CSV placing WSE nodes on the NoC mesh.
These helpers read it and check that every WSE node sits on the mesh node at
its expected grid cell; the cell -> node table comes from a topology file
(mesh_positions) or, for meshes without one, from row-major numbering.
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


def check_mapping(path, cells, cell_to_node):
    """The CSV at path places logical i on cell_to_node[cells[i]] for every i in
    cells, and nothing else. Returns the mapping."""
    mapping = read_mapping(path)
    assert set(mapping) == set(cells), "logical ids != expected set"
    for logical, cell in cells.items():
        assert mapping[logical] == cell_to_node[cell], \
            f"logical {logical}: node {mapping[logical]}, expected {cell_to_node[cell]} at {cell}"
    return mapping
