"""Shared contract for core/bank placement on a fixed, blocked wafer mesh.

Unit IDs never change: each unit is the co-located core/bank pair identified by
node_id * cores_per_node + local_id. Whole nodes may exchange aligned blocks;
units may be permuted freely within their owning node's block. Validation is
independent of the optimizer and raises ValueError without writing artifacts.
"""

from collections.abc import Mapping


def validate_layout(num_nodes, node_rows, node_cols, core_rows, core_cols):
    """Validate positive integer dimensions; return (units, flat_rows, flat_cols)."""
    for name, value in (("num_nodes", num_nodes), ("node_grid rows", node_rows),
                        ("node_grid cols", node_cols), ("core_grid rows", core_rows),
                        ("core_grid cols", core_cols)):
        if type(value) is not int or value <= 0:
            raise ValueError(f"{name} must be a positive integer, got {value!r}")
    if node_rows * node_cols != num_nodes:
        raise ValueError(f"node_grid [{node_rows},{node_cols}] = "
                         f"{node_rows * node_cols} nodes, but num_nodes = {num_nodes}")
    return num_nodes * core_rows * core_cols, node_rows * core_rows, node_cols * core_cols


def validate_positions(positions, num_nodes, node_rows, node_cols, core_rows, core_cols):
    """Return canonical {integer unit: (x, y)} after checking the block contract.

    JSON string IDs and integer IDs are accepted, but aliases such as '01' and
    fractional/string/bool coordinates are not. A complete grid bijection plus
    cores_per_node distinct cells in a single aligned block guarantees that
    every node fills its entire rectangle, without gaps or mixed ownership.
    """
    total, flat_rows, flat_cols = validate_layout(
        num_nodes, node_rows, node_cols, core_rows, core_cols)
    if not isinstance(positions, Mapping):
        raise ValueError("positions must be an object mapping unit IDs to [x, y]")

    normalized = {}
    for key, xy in positions.items():
        if type(key) is int:
            unit = key
        elif isinstance(key, str):
            try:
                unit = int(key)
            except ValueError:
                raise ValueError(f"invalid unit ID {key!r}; expected a canonical integer ID") from None
            if str(unit) != key:
                raise ValueError(f"invalid unit ID {key!r}; expected a canonical integer ID")
        else:
            raise ValueError(f"invalid unit ID {key!r}; expected a canonical integer ID")
        if unit in normalized:
            raise ValueError(f"duplicate unit ID {unit}")
        if not isinstance(xy, (list, tuple)) or len(xy) != 2:
            raise ValueError(f"unit {unit}: position must be exactly [x, y]")
        if any(type(value) is not int for value in xy):
            raise ValueError(f"unit {unit}: coordinates must be integers, got {xy!r}")
        x, y = xy
        if not (0 <= x < flat_cols and 0 <= y < flat_rows):
            raise ValueError(f"unit {unit} out of bounds at ({x},{y})")
        normalized[unit] = (x, y)

    if set(normalized) != set(range(total)):
        raise ValueError(f"positions must cover exactly unit IDs 0..{total - 1}")
    if len(set(normalized.values())) != total:
        raise ValueError("positions are not a bijection onto the grid cells")

    cores_per_node = core_rows * core_cols
    block_owner = {}
    for node in range(num_nodes):
        blocks = {(normalized[unit][0] // core_cols, normalized[unit][1] // core_rows)
                  for unit in range(node * cores_per_node, (node + 1) * cores_per_node)}
        if len(blocks) != 1:
            raise ValueError(f"node {node} must occupy one complete aligned "
                             f"{core_rows}x{core_cols} block; its units span {len(blocks)} blocks")
        block = next(iter(blocks))
        if block in block_owner:
            raise ValueError(f"block {block} contains units from nodes {block_owner[block]} and {node}")
        block_owner[block] = node

    return {unit: normalized[unit] for unit in range(total)}


def validate_mapping(data, num_nodes, node_rows, node_cols, core_rows, core_cols):
    """Validate mapping.json metadata when present, then the required positions.

    Older identity files may omit metadata. The system configuration remains
    authoritative; any supplied dimensions/counts must match it exactly.
    """
    total, flat_rows, flat_cols = validate_layout(
        num_nodes, node_rows, node_cols, core_rows, core_cols)
    if not isinstance(data, Mapping):
        raise ValueError("mapping must be a JSON object")
    for name, expected in (("num_units", total), ("num_nodes", num_nodes),
                           ("cores_per_node", core_rows * core_cols)):
        if name in data and (type(data[name]) is not int or data[name] != expected):
            raise ValueError(f"mapping {name} {data[name]!r} != config {expected}")
    if "grid" in data:
        grid = data["grid"]
        if not isinstance(grid, Mapping):
            raise ValueError("mapping grid must be an object with rows and cols")
        for name, expected in (("rows", flat_rows), ("cols", flat_cols)):
            if name in grid and (type(grid[name]) is not int or grid[name] != expected):
                raise ValueError(f"mapping grid {name} {grid[name]!r} != config {expected}")
    for name, expected in (("node_grid", [node_rows, node_cols]),
                           ("core_grid", [core_rows, core_cols])):
        if name in data:
            dims = data[name]
            if (not isinstance(dims, (list, tuple)) or len(dims) != 2 or
                    any(type(value) is not int for value in dims) or list(dims) != expected):
                raise ValueError(f"mapping {name} {dims!r} != config {expected}")
    if "positions" not in data:
        raise ValueError("mapping must contain positions")
    return validate_positions(data["positions"], num_nodes, node_rows, node_cols,
                              core_rows, core_cols)


def unique_json_object(pairs):
    """json.loads object hook: never silently discard duplicate JSON keys."""
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key {key!r}")
        result[key] = value
    return result
