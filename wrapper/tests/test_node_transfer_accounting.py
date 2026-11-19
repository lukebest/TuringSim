"""Exact transfer-volume regressions for the node adapter used by the wrapper."""
import importlib.util
from pathlib import Path

import pytest


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    'node_transfer_accounting', ROOT / 'integration/node_level/node_schedule.py')
adapter = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(adapter)


@pytest.mark.parametrize('item_bytes', [1, 2])
@pytest.mark.parametrize('group', [[0, 4, 8], [9, 0, 4, 1, 8, 2, 6]])
@pytest.mark.parametrize('width', [1, 6, 8, 8192])
def test_uneven_allreduce_bytes_follow_group_rank_and_preserve_total(item_bytes, group, width):
    ranks = len(group)
    # Assign complete last-axis elements to balanced chunks; then enumerate the
    # reduce/scatter and gather sends independently of the adapter's formula.
    chunks = [2 * item_bytes * len(range(rank, width, ranks)) for rank in range(ranks)]
    total_bytes = 0
    for rank, node in enumerate(group):
        expected = sum(chunks[(rank - step) % ranks] for step in range(ranks - 1))
        expected += sum(chunks[(rank - step + 1) % ranks] for step in range(ranks - 1))
        op = adapter.Op('ar', 'AllReduce', 'COMM', 0, 2 * width * item_bytes,
                        group, str([2, 1, width]))
        graph = adapter.GraphRow('ar', 'Allreduce', [f'{node}:in'], [f'{node}:out'])
        flows, _ = adapter.expand_comm(node, op, graph, 4)
        assert len(flows) == 1
        assert flows[0].dst == group[(rank + 1) % ranks]
        assert flows[0].bytes == expected
        assert flows[0].k == (expected + 3) // 4
        total_bytes += flows[0].bytes
    assert total_bytes == 2 * (ranks - 1) * (2 * width * item_bytes)


@pytest.mark.parametrize('stripe_bytes', [7168, 14336])
@pytest.mark.parametrize('bpp', [0, 4096])
@pytest.mark.parametrize('splits', [[1, 2, 1], [1, 0, 1], [0, 2, 0]])
def test_alltoall_remote_bytes_already_exclude_self(stripe_bytes, bpp, splits):
    group = [0, 1, 4]
    remote_tokens = splits[0] + splits[2]
    op = adapter.Op('a2a', 'AllToAll', 'COMM', 0, remote_tokens * stripe_bytes,
                    group, f'[4, 1, 7168] -> {splits} -> {splits}')
    inputs = [f'{n}:tensor' if size else f'{n}:empty_tensor'
              for n, size in zip(group, splits)]
    graph = adapter.GraphRow('a2a', 'AllToAllv', inputs, [f'{n}:out' for n in group])
    flows, _ = adapter.expand_comm(1, op, graph, bpp)
    assert {flow.dst: flow.bytes for flow in flows} == {
        n: size * stripe_bytes for n, size in zip(group, splits) if n != 1 and size}
    assert sum(flow.bytes for flow in flows) == op.network_data
    for flow in flows:
        assert flow.k == (1 if not bpp else (flow.bytes + bpp - 1) // bpp)
