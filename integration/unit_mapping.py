"""Id <-> grid-position mapping shared by the mapper and the adapters (internode mode).

NoC node id == WSE node id, placed row-major over the node grid:
x = id % cols, y = id // cols (rows/cols come from system.json's node_grid).
"""


def wse_node_to_grid(node_id: int, cols: int) -> tuple[int, int]:
    """WSE node id -> (x, y) grid position (row-major)."""
    if node_id < 0:
        raise ValueError(f"negative node id: {node_id}")
    return node_id % cols, node_id // cols


def grid_to_wse_node(x: int, y: int, cols: int) -> int:
    """(x, y) grid position -> WSE node id (row-major, inverse of wse_node_to_grid)."""
    if x < 0 or y < 0:
        raise ValueError(f"negative coordinate: ({x}, {y})")
    return y * cols + x
