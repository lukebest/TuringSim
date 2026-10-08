"""Elementwise work, byte addressing, shape views, and Add validation."""

from collections import Counter, defaultdict
import itertools
import math
import re

import pytest

from src.core_level.common.graph import Graph
from src.core_level.common.tensor import Tensor, TensorRegistry, reset_tensor_registry
from src.core_level.common.wafer import Wafer
from src.core_level.layers.add import AddLayer


@pytest.fixture(autouse=True)
def clean_registry():
    reset_tensor_registry()
    yield
    reset_tensor_registry()


def _graph(inputs=None, outputs=None):
    return Graph("decode0", 2, ops={1: {"decode0_add": {
        "type": "Add",
        "inputs": inputs if inputs is not None else ["1:left", "1:right"],
        "outputs": outputs if outputs is not None else ["1:out"],
    }}})


def _mapped(wafer, uid, dims, tiles, offset, prec="fp16"):
    tensor = Tensor(uid, dims, prec)
    tensor.map_to_memory(wafer.banks[1], tiles, addr_offset=offset)
    return tensor


def _snapshot(tensor):
    def freeze(mapping):
        if "bank" in mapping:
            return tuple(mapping["range"]), mapping["bank"].bank_id
        return tuple((key, freeze(value)) for key, value in mapping.items())
    return tuple(tensor.dims), tuple(tensor.tile_size), tensor.addr_offset, freeze(tensor.memory_map)


def _trace_ops(wafer):
    by_comment = defaultdict(list)
    for local_core in range(wafer.num_cores_per_node):
        core = wafer.get_core(1, local_core)
        for expected_gid, line in enumerate(core.traces):
            body, _, comment = line.partition(";")
            match = re.search(r"\[([\d\s]*)\]\s*$", body)
            deps = tuple(map(int, match[1].split())) if match else ()
            fields = (body[:match.start()] if match else body).split()
            gid = int(fields[0])
            assert gid == expected_gid and all(0 <= dep < gid for dep in deps)
            by_comment[comment].append((core.core_id, gid, fields[1], tuple(map(int, fields[2:])), deps))
    return by_comment


def _pointwise_bytes(tensor, logical_dims, ranges):
    """Sum individual elements, independently of the layer's whole-tile reads."""
    counts = Counter()
    for point in itertools.product(*(range(start, end) for start, end in ranges)):
        coordinates = iter(coordinate for dim, coordinate in zip(logical_dims, point) if dim != 1)
        native = [0 if dim == 1 else next(coordinates) for dim in tensor.dims]
        for bank, size in tensor.get_physical_address([(index, index + 1) for index in native]).items():
            counts[bank.bank_id] += size
    return counts


@pytest.mark.parametrize("prec,bytes_per_element", [("fp16", 2), ("fp8", 1)])
@pytest.mark.parametrize("dims,left_dims,left_tiles,right_dims,right_tiles,logical_tiles", [
    ([7], [7], [3], [7], [2], [3]),
    ([5, 7], [5, 7], [2, 3], [5, 7], [3, 2], [2, 3]),
    ([2, 3, 5], [2, 3, 5], [1, 2, 3], [2, 3, 5], [2, 1, 2], [1, 2, 3]),
    ([2, 1, 3, 5], [2, 3, 5], [1, 2, 3], [2, 1, 3, 5], [2, 1, 1, 2], [1, 1, 2, 3]),
    ([2, 1, 7], [2, 7], [1, 3], [1, 2, 7], [1, 2, 2], [1, 1, 3]),
    ([2, 1, 2304], [2, 2304], [1, 64], [2, 1, 2304], [2, 1, 128], [1, 1, 64]),
    ([1, 1, 1], [1], [2], [1, 1], [1, 1], [1, 1, 1]),
    ([0, 1, 7], [0, 7], [1, 3], [0, 1, 7], [1, 1, 2], [1, 1, 3]),
])
def test_add_tiles_preserve_inputs_and_exact_addresses(
        prec, bytes_per_element, dims, left_dims, left_tiles,
        right_dims, right_tiles, logical_tiles):
    wafer = Wafer([1, 2], [2, 2])
    left = _mapped(wafer, "1:left", left_dims, left_tiles, 1, prec)
    right = _mapped(wafer, "1:right", right_dims, right_tiles, 2, prec)
    before = _snapshot(left), _snapshot(right)
    layer = AddLayer("decode0_add", 1, dims, _graph(), wafer, prec)

    assert (_snapshot(left), _snapshot(right)) == before
    assert layer.tile_size == logical_tiles
    assert layer.output_tensor.dims == dims
    assert layer.stats.get_vector() == math.prod(dims)
    assert layer.stats.get_total_cube() == 0
    assert layer.stats.get_reads() == 2 * math.prod(dims) * bytes_per_element
    assert layer.stats.get_writes() == math.prod(dims) * bytes_per_element
    assert layer.calc_expected() == {
        "flops": math.prod(dims), "reads": layer.stats.get_reads(),
        "writes": layer.stats.get_writes(),
    }

    operations = _trace_ops(wafer)
    tile_starts = itertools.product(*(range(0, dim, size) for dim, size in zip(dims, logical_tiles)))
    count = 0
    for index, coordinates in enumerate(tile_starts):
        count += 1
        ranges = [(start, min(start + size, dim))
                  for start, size, dim in zip(coordinates, logical_tiles, dims)]
        records = operations[f"decode0_add_add_{index}"]
        assert {core for core, *_ in records} == {4 + index % 4}
        reads = Counter()
        writes = Counter()
        additions = []
        by_id = {record[1]: record for record in records}
        for _, gid, opcode, args, deps in records:
            if opcode == "READ":
                reads[args[0]] += args[1]
            elif opcode == "WRITE":
                writes[args[0]] += args[1]
                assert deps and all(by_id[dep][2] == "ADD" for dep in deps)
            elif opcode == "ADD":
                additions.append(gid)
                assert args == tuple(end - start for start, end in ranges)
                assert set(deps) == {record[1] for record in records if record[2] == "READ"}
        assert len(additions) == 1
        assert reads == _pointwise_bytes(left, dims, ranges) + _pointwise_bytes(right, dims, ranges)
        assert writes == _pointwise_bytes(layer.output_tensor, dims, ranges)
    assert len(operations) == count


def test_add_reuses_output_mapping_prepared_by_a_peer():
    wafer = Wafer([1, 2], [2, 2])
    _mapped(wafer, "1:left", [5, 7], [2, 3], 1)
    _mapped(wafer, "1:right", [5, 7], [3, 2], 2)
    output = _mapped(wafer, "1:out", [5, 7], [3, 2], 3)
    before = _snapshot(output)
    layer = AddLayer("decode0_add", 1, [5, 7], _graph(), wafer, "fp16")
    assert layer.output_tensor is output and _snapshot(output) == before
    assert layer.tile_size == [3, 2]
    assert layer.stats.get_vector() == 35
    assert layer.stats.get_reads() == 140 and layer.stats.get_writes() == 70


def test_add_singleton_output_view_preserves_peer_prepared_addresses():
    wafer = Wafer([1, 2], [2, 2])
    _mapped(wafer, "1:left", [5, 7], [2, 3], 1)
    _mapped(wafer, "1:right", [5, 1, 7], [3, 1, 2], 2)
    output = _mapped(wafer, "1:out", [5, 7], [3, 2], 3)
    addresses = {(i, j): output.get_physical_address([(i, i + 1), (j, j + 1)])
                 for i in range(5) for j in range(7)}
    layer = AddLayer("decode0_add", 1, [5, 1, 7], _graph(), wafer, "fp16")
    assert layer.output_tensor is output and layer.tile_size == [3, 1, 2]
    for (i, j), address in addresses.items():
        assert output.get_physical_address([(i, i + 1), (0, 1), (j, j + 1)]) == address
    assert layer.stats.get_vector() == 35
    assert layer.stats.get_reads() == 140 and layer.stats.get_writes() == 70


def test_add_of_the_same_input_still_reads_two_operands():
    wafer = Wafer([1, 2], [2, 2])
    _mapped(wafer, "1:left", [2, 3], [1, 2], 1)
    layer = AddLayer("decode0_add", 1, [2, 3],
                     _graph(inputs=["1:left", "1:left"]), wafer, "fp16")
    assert layer.stats.get_vector() == 6
    assert layer.stats.get_reads() == 24 and layer.stats.get_writes() == 12


@pytest.mark.parametrize("dims", [[], [1, 1, 1, 1, 1], [2, -1], [2, 1.5], [True, 2]])
def test_add_rejects_invalid_dimensions(dims):
    with pytest.raises(ValueError, match="non-negative integer dimensions"):
        AddLayer("decode0_add", 1, dims, _graph(), Wafer([1, 2], [2, 2]), "fp16")


@pytest.mark.parametrize("problem,message", [
    ("missing", "must already exist and be mapped"),
    ("unmapped", "must already exist and be mapped"),
    ("shape", "incompatible dimensions"),
    ("precision", "has precision fp8"),
])
def test_add_rejects_invalid_operands_without_inventing_tensors(problem, message):
    wafer = Wafer([1, 2], [2, 2])
    _mapped(wafer, "1:left", [2, 3], [1, 2], 1)
    if problem == "unmapped":
        Tensor("1:right", [2, 3], "fp16")
    elif problem == "shape":
        _mapped(wafer, "1:right", [3, 2], [2, 1], 2)
    elif problem == "precision":
        _mapped(wafer, "1:right", [2, 3], [1, 2], 2, "fp8")
    with pytest.raises(ValueError, match=message):
        AddLayer("decode0_add", 1, [2, 3], _graph(), wafer, "fp16")
    assert TensorRegistry.get("1:out") is None
    if problem == "missing":
        assert TensorRegistry.get("1:right") is None


@pytest.mark.parametrize("inputs,outputs,message", [
    (["1:left"], ["1:out"], "exactly two inputs"),
    (["1:left", "1:right"], [], "one output"),
    (["1:left", "1:right"], ["1:left"], "must not alias"),
])
def test_add_rejects_invalid_graph_contract(inputs, outputs, message):
    with pytest.raises(ValueError, match=message):
        AddLayer("decode0_add", 1, [2, 3], _graph(inputs, outputs),
                 Wafer([1, 2], [2, 2]), "fp16")
