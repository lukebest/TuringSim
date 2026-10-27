"""Empty DP ranks retain tensor names/layout metadata without arithmetic."""
import pytest

from src.core_level.common.graph import Graph
from src.core_level.common.tensor import Tensor, reset_tensor_registry
from src.core_level.common.wafer import Wafer
from src.core_level.layers.linear import LinearLayer
from src.core_level.layers.view import View
from src.core_level.layers.transpose import Transpose
from src.core_level.layers.split import Split
from src.core_level.layers.concat import Concat
from src.core_level.layers.allreduce import AllreduceLayer
from src.core_level.layers.grouped_linear import GroupedLinearLayer
from src.core_level.layers.mla import MLALayer
from src.core_level.layers.multicast import MulticastLayer


@pytest.fixture(autouse=True)
def registry():
    reset_tensor_registry()
    yield
    reset_tensor_registry()


@pytest.mark.parametrize('precision', ['fp16', 'fp8'])
@pytest.mark.parametrize('dims,flat', [([0, 1, 8], [0, 8]), ([1, 0, 8], [0, 8]),
                                    ([1, 0, 1, 8], [0, 8])])
@pytest.mark.parametrize('mapped', [False, True])
def test_empty_registered_tensor_reshape_roundtrip(precision, dims, flat, mapped):
    tensor = Tensor('0:empty_reshape', dims, precision)
    if mapped:
        tensor.set_map({}, [1] * len(dims), addr_offset=2)
    assert Tensor(tensor.uid, flat, precision) is tensor
    assert tensor.dims == flat and tensor.n_dims == len(flat)
    assert tensor.memory_map == ({} if mapped else None)
    assert tensor.tile_size == ([1] * len(flat) if mapped else None)
    assert Tensor(tensor.uid, dims, precision) is tensor
    assert tensor.dims == dims and tensor.n_dims == len(dims)
    assert tensor.memory_map == ({} if mapped else None)
    assert tensor.tile_size == ([1] * len(dims) if mapped else None)
    assert tensor.addr_offset == (2 if mapped else None)


@pytest.mark.parametrize('precision', ['fp16', 'fp8'])
def test_zero_byte_multicast_to_next_layer_linear(precision):
    wafer = Wafer((1, 2), (2, 2))
    graph = Graph('decode0', 2, ops={0: {
        'mc': dict(type='Multicast', inputs=['0:empty_combine'], outputs=['1:empty_combine']),
        'linear': dict(type='Linear', inputs=['0:empty_combine'], outputs=['0:next']),
    }, 1: {
        'linear': dict(type='Linear', inputs=['1:empty_combine'], outputs=['1:next']),
    }})
    MulticastLayer('mc', 0, [1], graph, [0, 1, 8], wafer, precision)
    for node in (0, 1):
        layer = LinearLayer('linear', node, graph, (0, 8, 6), None, wafer, precision)
        assert layer.output_tensor.dims == [0, 6]
        assert layer.output_tensor.memory_map == {}
        assert layer.input_tensor.tile_size is not None
        assert layer.calc_expected()['reads'] == layer.calc_expected()['writes'] == 0
    assert not any(core.traces for cores in wafer.cores.values() for core in cores.values())


def test_unmapped_nonempty_reshape_preserves_unmapped_state():
    tensor = Tensor('0:shape_only', [2, 1, 8], 'fp16')
    Tensor(tensor.uid, [2, 8], 'fp16')
    assert tensor.memory_map is None and tensor.tile_size is None
    Tensor(tensor.uid, [2, 1, 8], 'fp16')
    assert tensor.dims == [2, 1, 8]
    assert tensor.memory_map is None and tensor.tile_size is None


def test_empty_tensor_does_not_allow_arbitrary_reshape():
    tensor = Tensor('0:empty_invalid_shape', [0, 1, 8], 'fp16')
    with pytest.raises(AssertionError, match='Cannot expand tensor'):
        Tensor(tensor.uid, [0, 2, 4], 'fp16')
    assert tensor.dims == [0, 1, 8]
    assert tensor.memory_map is None and tensor.tile_size is None


@pytest.mark.parametrize('precision', ['fp16', 'fp8'])
def test_empty_linear_metadata_chain_and_collective_sync(precision):
    wafer = Wafer((1, 2), (2, 2))
    operations = {
        'linear': dict(type='Linear', inputs=['0:input'], outputs=['0:x']),
        'view': dict(type='View', inputs=['0:x'], outputs=['0:v']),
        'split': dict(type='Split', inputs=['0:v'], outputs=['0:a', '0:b']),
        'concat': dict(type='Concat', inputs=['0:a', '0:b'], outputs=['0:c']),
        'transpose': dict(type='Transpose', inputs=['0:c'], outputs=['0:t']),
        'ar': dict(type='Allreduce', inputs=['0:t'], outputs=['0:out']),
    }
    graph = Graph('decode0', 2, ops={0: operations, 1: {
        'ar': dict(type='Allreduce', inputs=['1:t'], outputs=['1:out'])}})
    linear = LinearLayer('linear', 0, graph, (0, 8, 6), None, wafer, precision)
    assert linear.output_tensor.dims == [0, 6]
    assert linear.output_tensor.memory_map == {}
    assert linear.calc_expected()['reads'] == 0
    View('view', 0, [0, 6], [0, 1, 6], graph, precision)
    Split('split', 0, -1, [2, 4], [0, 1, 6], graph, precision)
    Concat('concat', 0, -1, [[0, 1, 2], [0, 1, 4]], graph, precision)
    Transpose('transpose', 0, [0, 1], [0, 1, 6], [1, 0, 6], graph, precision)
    peer = Tensor('1:t', [1, 0, 6], precision)
    peer.map_to_memory(wafer.banks[1], [1, 1, 1])
    for node in (0, 1):
        layer = AllreduceLayer('ar', node, [0, 1], graph, [1, 0, 6], wafer, precision)
        assert layer.output_tensor.memory_map == {}
        assert layer.calc_expected()['copy'] == 0
    for node in (0, 1):
        traces = [line for core in wafer.cores[node].values() for line in core.traces]
        assert len(traces) == 3
        assert all(' BARRIER ' in line for line in traces)


@pytest.mark.parametrize('precision', ['fp16', 'fp8'])
def test_empty_grouped_linear_and_attention_emit_no_work(precision):
    wafer = Wafer((1, 1), (2, 2))
    graph = Graph('decode0', 1, ops={0: {
        'grouped': dict(type='GroupedLinear', inputs=['0:gi'], outputs=['0:go']),
        'attn': dict(type='MLAAbsorbAttention', inputs=['0:q'], outputs=['0:ao'])}})
    grouped = GroupedLinearLayer('grouped', 0, graph, (2, 0, 4, 8), None, wafer, precision)
    assert grouped.output_tensor.dims == [2, 0, 8]
    assert grouped.output_tensor.memory_map == {}
    assert grouped.calc_expected()['reads'] == 0
    attention = MLALayer('attn', 0, graph, (0, 1, 2, 4), (0, 8, 4), (0, 8, 2),
                         (1, 1, 2, 4), (1, 8, 4), wafer, precision)
    assert attention.reduce_out_tensor.memory_map == {}
    assert not any(core.traces for core in wafer.cores[0].values())
