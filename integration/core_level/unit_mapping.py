"""Core-level id <-> grid-position mapping (flat core/bank layout).

NoC node id == WSE global core/bank id: unit = node_id * cores_per_node + core_local
(cores_per_node = core_rows * core_cols from system.json's core_grid).

Layout (CORE_INTEGRATION_PLAN.md section 4.1): WSE nodes are laid out row-major
over node_grid (node n at block (bx = n % node_cols, by = n // node_cols)); each
node's cores are laid out row-major over core_grid inside its block (core_local c
at (c % core_cols, c // core_cols)). The flat grid is node_cols*core_cols columns
wide and node_rows*core_rows rows tall.
"""


def core_unit(node_id: int, core_local: int, cores_per_node: int) -> int:
    """(WSE node id, core local id) -> flat unit id (== WSE global core/bank id)."""
    if node_id < 0 or core_local < 0:
        raise ValueError(f"negative id: node {node_id}, core {core_local}")
    return node_id * cores_per_node + core_local


def unit_node(unit: int, cores_per_node: int) -> int:
    """Flat unit id -> WSE node id."""
    if unit < 0:
        raise ValueError(f"negative unit id: {unit}")
    return unit // cores_per_node


def unit_core_local(unit: int, cores_per_node: int) -> int:
    """Flat unit id -> core local id within its WSE node."""
    if unit < 0:
        raise ValueError(f"negative unit id: {unit}")
    return unit % cores_per_node


def unit_to_grid(unit: int, node_cols: int, core_cols: int, core_rows: int) -> tuple[int, int]:
    """Flat unit id -> (x, y) on the flat grid (block layout)."""
    if unit < 0:
        raise ValueError(f"negative unit id: {unit}")
    cores_per_node = core_cols * core_rows
    node, local = unit // cores_per_node, unit % cores_per_node
    bx, by = node % node_cols, node // node_cols
    cx, cy = local % core_cols, local // core_cols
    return bx * core_cols + cx, by * core_rows + cy


def grid_to_unit(x: int, y: int, node_cols: int, core_cols: int, core_rows: int) -> int:
    """(x, y) on the flat grid -> flat unit id (inverse of unit_to_grid)."""
    if x < 0 or y < 0:
        raise ValueError(f"negative coordinate: ({x},{y})")
    gx, cx = x // core_cols, x % core_cols
    gy, cy = y // core_rows, y % core_rows
    node = gy * node_cols + gx
    local = cy * core_cols + cx
    return node * (core_cols * core_rows) + local