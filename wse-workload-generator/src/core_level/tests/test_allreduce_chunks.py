"""Execute constructed ring tile operations on small, distinguishable arrays.

This checks logical chunk contents, not just instruction/byte counts. Receive
scratch is modeled separately from each node's accumulator; the bank-only ISA
does not encode byte addresses and is not a numerical execution format.
"""

import math

import numpy as np
import pytest

from src.core_level.common.graph import Graph
from src.core_level.common.tensor import Tensor, reset_tensor_registry
from src.core_level.common.wafer import Wafer
from src.core_level.layers.allreduce import AllreduceLayer


@pytest.fixture(autouse=True)
def clean_registry():
    reset_tensor_registry()
    yield
    reset_tensor_registry()


def construct_ring(group, dims, precision="fp16", tile_size=None):
    wafer = Wafer((1, max(group) + 1), (2, 2))
    uid = "decode0_allreduce"
    graph = Graph("decode0", wafer.num_nodes, ops={
        node: {uid: {"type": "Allreduce", "inputs": [f"{node}:input"],
                     "outputs": [f"{node}:output"]}}
        for node in group
    })
    for node in group:
        tensor = Tensor(f"{node}:input", dims, precision)
        tensor.map_to_memory(wafer.banks[node], tile_size or [1] * len(dims))
    return {
        node: AllreduceLayer(uid, node, group, graph, dims, wafer, precision)
        for node in group
    }


def tile_key(tile):
    return tuple(tuple(bounds) for bounds in tile.indices)


def tile_slice(tile):
    return tuple(slice(start, end) for start, end in tile.indices)


def tile_node(tile):
    return int(tile.parent.uid.split(":", 1)[0])


def execute_ring(layers, inputs):
    """Follow actual send/destination/reduce tile ranges, round by round.

    All sends snapshot their data before any receive/reduction. This models
    the synchronization between ring phases without relying on iteration
    order in this test. No production rank formula is used by the interpreter.
    """
    state = {node: values.copy() for node, values in inputs.items()}
    rounds = len(layers) - 1
    for step in range(rounds):
        received = {}
        for node, layer in layers.items():
            operation = layer.stage1_ops[step]
            assert tile_node(operation.send0_tile) == node
            destination = tile_node(operation.next_tile)
            assert destination in layers
            key = destination, tile_key(operation.next_tile)
            assert key not in received, "multiple sends target the same chunk"
            received[key] = state[node][tile_slice(operation.send0_tile)].copy()
        updates = {}
        for node, layer in layers.items():
            operation = layer.reduce_ops[step]
            local, incoming = operation.in_tiles
            assert tile_node(local) == tile_node(incoming) == node
            key = node, tile_key(incoming)
            assert key in received, "reduction expects a different received chunk"
            assert tile_key(local) == tile_key(incoming) == tile_key(operation.out_tile)
            updates[node] = state[node][tile_slice(local)] + received[key]
        for node, layer in layers.items():
            state[node][tile_slice(layer.reduce_ops[step].out_tile)] = updates[node]
    for step in range(rounds):
        updates = []
        for node, layer in layers.items():
            operation = layer.stage2_ops[step]
            assert tile_node(operation.send_tile) == node
            updates.append((tile_node(operation.next_tile), operation.next_tile,
                            state[node][tile_slice(operation.send_tile)].copy()))
        for destination, tile, values in updates:
            state[destination][tile_slice(tile)] = values
    return state


GROUPS = [
    [0], [4], [0, 1], [2, 3], [0, 4], [1, 5],
    [0, 4, 8], [9, 2, 6], [7, 1, 8, 3],
    [0, 4, 8, 12, 16, 20, 24, 28], [15, 2, 19, 4, 7, 10, 21, 0],
]


@pytest.mark.parametrize("group", GROUPS)
@pytest.mark.parametrize("precision", ["fp16", "fp8"])
def test_ring_chunk_contents_equal_reference_sum(group, precision):
    dims = [2, 3, 4 * len(group)]
    layers = construct_ring(group, dims, precision)
    # Different values for every node AND element expose wrong-chunk gathers
    # that would be invisible with constant or identical node inputs.
    elements = np.arange(math.prod(dims), dtype=np.int64).reshape(dims)
    inputs = {node: (node + 1) * 1000 + elements * (rank + 1)
              for rank, node in enumerate(group)}
    reference = np.sum(list(inputs.values()), axis=0)
    for values in execute_ring(layers, inputs).values():
        np.testing.assert_array_equal(values, reference)


@pytest.mark.parametrize("group", GROUPS)
def test_ring_roles_use_position_in_ordered_group(group):
    layers = construct_ring(group, [2, 4 * len(group)])
    for rank, node in enumerate(group):
        layer = layers[node]
        assert layer.next_node == group[(rank + 1) % len(group)]
        for step in range(len(group) - 1):
            send = (rank - step) % len(group)
            receive = (rank - step - 1) % len(group)
            gather = (rank - step + 1) % len(group)
            assert layer.stage1_ops[step].send0_tile is layer.send_tiles[send]
            assert layer.stage1_ops[step].next_tile is layer.next_tiles[send]
            assert layer.reduce_ops[step].in_tiles == [layer.send_tiles[receive],
                                                       layer.recv_tiles[receive]]
            assert layer.reduce_ops[step].out_tile is layer.send_tiles[receive]
            assert layer.stage2_ops[step].send_tile is layer.send_tiles[gather]
            assert layer.stage2_ops[step].next_tile is layer.next_tiles[gather]


def test_content_interpreter_rejects_wrong_gather_chunk():
    layers = construct_ring([0, 4], [2, 8])
    inputs = {node: np.arange(16).reshape(2, 8) + node * 100 for node in layers}
    # Corrupt only the sender; instruction totals and transfer byte counts
    # remain unchanged, but the destination receives the wrong contents.
    layers[0].stage2_ops[0].send_tile = layers[0].send_tiles[0]
    actual = execute_ring(layers, inputs)
    assert any(not np.array_equal(values, sum(inputs.values()))
               for values in actual.values())


@pytest.mark.parametrize('precision', ['fp16', 'fp8'])
@pytest.mark.parametrize('length', [1, 6, 7, 8, 8192])
def test_uneven_ring_covers_remainders_and_zero_chunks(length, precision):
    group = [9, 0, 4, 1, 8, 2, 6]
    dims = [2, 1, length]
    layers = construct_ring(group, dims, precision, [1, 1, min(127, length)])
    elements = np.arange(math.prod(dims)).reshape(dims)
    inputs = {node: elements * (rank + 1) + 100 * (rank + 1)
              for rank, node in enumerate(group)}
    for layer in layers.values():
        assert set(layer.send_tiles) == set(range(len(group)))
        ranges = [layer.send_tiles[i].indices[-1] for i in range(len(group))]
        assert ranges[0][0] == 0 and ranges[-1][1] == length
        assert all(a[1] == b[0] for a, b in zip(ranges, ranges[1:]))
        expected = layer.calc_expected()
        assert layer.stats.get_copy() == expected['copy']
        assert layer.stats.get_reads() == expected['reads']
        assert layer.stats.get_writes() == expected['writes']
    for values in execute_ring(layers, inputs).values():
        np.testing.assert_array_equal(values, sum(inputs.values()))
