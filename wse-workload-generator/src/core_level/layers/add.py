"""Tiled elementwise addition of two already-mapped tensors."""

import itertools
import math

from src.core_level.common.stats import Stats
from src.core_level.common.tensor import Tensor, TensorRegistry
from src.core_level.layers.reduce import TileReduceOp
from src.node_level.common.utils import dtype_to_byte


class _LogicalInputTile:
    """Singleton-only shape view; physical addressing stays in the input layout.

    Linear maps [M, N], while stage-1 Add commonly records [M, 1, N].
    Keep the original Tensor and its mapping untouched, translating logical
    ranges back to its native axes before asking for physical addresses.
    TileReduceOp only needs id, logical dims, and get_physical_address().
    """

    def __init__(self, tensor, logical_dims, ranges):
        native_ranges = iter(rng for dim, rng in zip(logical_dims, ranges) if dim != 1)
        indices = [(0, 1) if dim == 1 else next(native_ranges) for dim in tensor.dims]
        self._tile = tensor.slice(indices)
        self.id = self._tile.id
        self.dims = [end - start for start, end in ranges]

    def get_physical_address(self):
        return self._tile.get_physical_address()


class AddLayer:
    """Add equal logical shapes (1-D through 4-D), without broadcasting.

    Inputs may differ only by singleton axes and may have different tiling
    and bank placement. Neither input is re-tiled. Output tiles follow the
    first input's logical tile shape, or an existing output mapping prepared
    by a peer collective. Operations are emitted one tile at a time so the
    layer does not retain a second collection of tile/operation objects.
    """

    def __init__(self, uid, node_id, dims, graph, wafer, prec):
        self.uid = uid
        self.node_id = node_id
        self.wafer = wafer
        self.prec = prec
        self.dims = list(dims)
        context = f"Add {uid} on node {node_id}"

        if (not 1 <= len(self.dims) <= 4
                or any(type(dim) is not int or dim < 0 for dim in self.dims)):
            raise ValueError(f"{context}: expected 1-D to 4-D non-negative integer dimensions, got {self.dims}")
        graph_op = graph.get_op(node_id, uid)
        if len(graph_op["inputs"]) != 2 or len(graph_op["outputs"]) != 1:
            raise ValueError(f"{context}: expected exactly two inputs and one output")
        if graph_op["outputs"][0] in graph_op["inputs"]:
            raise ValueError(f"{context}: output must not alias an input tensor")

        shape = [dim for dim in self.dims if dim != 1]
        self.input_tensors = []
        for input_uid in graph_op["inputs"]:
            tensor = TensorRegistry.get(input_uid)
            if tensor is None or tensor.memory_map is None or tensor.tile_size is None:
                raise ValueError(f"{context}: input tensor {input_uid} must already exist and be mapped")
            if [dim for dim in tensor.dims if dim != 1] != shape:
                raise ValueError(f"{context}: input tensor {input_uid} has incompatible dimensions {tensor.dims}; expected {self.dims}")
            if tensor.prec != prec:
                raise ValueError(f"{context}: input tensor {input_uid} has precision {tensor.prec}; expected {prec}")
            if any(type(size) is not int or size <= 0 for size in tensor.tile_size):
                raise ValueError(f"{context}: input tensor {input_uid} has invalid tile size {tensor.tile_size}")
            self.input_tensors.append(tensor)

        self.output_tensor = Tensor(graph_op["outputs"][0], self.dims, prec)
        first = self.input_tensors[0]
        native_sizes = iter(size for dim, size in zip(first.dims, first.tile_size) if dim != 1)
        tile_size = [1 if dim == 1 else max(1, min(dim, next(native_sizes))) for dim in self.dims]
        self.output_tensor.map_to_memory(wafer.banks[node_id], tile_size, addr_offset=0)
        self.tile_size = list(self.output_tensor.tile_size)
        self.stats = Stats([wafer.get_core(node_id, core).core_id
                            for core in range(wafer.num_cores_per_node)])
        self._emit_tiles()

    def _emit_tiles(self):
        starts = [range(0, dim, size) for dim, size in zip(self.dims, self.tile_size)]
        for index, coordinates in enumerate(itertools.product(*starts)):
            ranges = [(start, min(start + size, dim))
                      for start, size, dim in zip(coordinates, self.tile_size, self.dims)]
            inputs = [_LogicalInputTile(tensor, self.dims, ranges) for tensor in self.input_tensors]
            output = self.output_tensor.slice(ranges)
            op = TileReduceOp(f"{self.uid}_add_{index}", inputs, output)
            op.map_to_core(self.wafer.get_core(self.node_id, index % self.wafer.num_cores_per_node))
            self.stats.merge(op.stats)

    def calc_expected(self):
        elements = math.prod(self.dims)
        nbytes = elements * dtype_to_byte(self.prec)
        return {"flops": elements, "reads": 2 * nbytes, "writes": nbytes}

    def log_stats(self):
        self.stats.log_stats(self.uid, self.__class__.__name__, self.node_id,
                             expected=self.calc_expected(), dims=self.dims,
                             tile_size=self.tile_size)
