"""Fast regression tests for the seven-case correction round and byte oracles."""
import csv
import importlib.util
import json
from pathlib import Path
import sys

import pytest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from audit_stage2_coverage import expected_work
from campaign_audit import node_source_accounting
import validate_outstanding as outstanding
from validation_matrix import cases

SPEC = importlib.util.spec_from_file_location('outstanding_node_adapter',
    HERE.parents[1] / 'integration/node_level/node_schedule.py')
adapter = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(adapter)


def test_only_five_failed_cases_and_affected_node_cases_are_selected(monkeypatch):
    captured = []
    monkeypatch.setattr(outstanding.campaign, 'main', lambda: captured.extend(sys.argv) or 0)
    monkeypatch.setattr(sys, 'argv', ['validate_outstanding.py', '--campaign', 'unit_rerun', '--list'])
    assert outstanding.main() == 0
    selection = captured[captured.index('--only') + 1].split(',')
    assert set(selection) == {'batch_1', 'parallel_empty_ranks', 'parallel_1_8_7',
                              'uneven_batch_sp', 'multicast_sp', 'node_parallel', 'node_bpp'}
    assert not any(case['group'] == 'full' for case in cases() if case['id'] in selection)


@pytest.mark.parametrize('item_bytes', [1, 2])
@pytest.mark.parametrize('group', [[0, 4, 8], [9, 0, 4, 1, 8, 2, 6]])
@pytest.mark.parametrize('width', [1, 6, 8, 8192])
def test_node_adapter_matches_independent_uneven_ring_accounting(item_bytes, group, width):
    total_bytes = 0
    for node in group:
        dims = [2, 1, width]
        row = dict(operation='AllReduce', Dimensions=str(dims), **{'comm. group': str(group)})
        expected, peers = expected_work(row, node, item_bytes)
        op = adapter.Op('ar', 'AllReduce', 'COMM', 0, 2 * width * item_bytes, group, str(dims))
        graph = adapter.GraphRow('ar', 'Allreduce', [f'{node}:in'], [f'{node}:out'])
        flows, _ = adapter.expand_comm(node, op, graph, 4)
        assert len(flows) == 1
        assert flows[0].bytes == sum(peers.values())
        assert flows[0].k == (flows[0].bytes + 3) // 4
        assert expected['collective_barriers'] == 3 * (len(group) - 1)
        total_bytes += flows[0].bytes
    assert total_bytes == 2 * (len(group) - 1) * (2 * width * item_bytes)


def test_uneven_reads_are_not_assumed_to_equal_network_sends():
    row = dict(operation='AllReduce', Dimensions='[8]', **{'comm. group': '[0, 4, 8]'})
    expected, peers = expected_work(row, 0, 2)
    assert expected['vector_elements'] == 5
    assert expected['read_bytes'] == 20
    assert peers == {4: 22}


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


@pytest.fixture
def node_run(tmp_path):
    group = [0, 1, 2]
    rows = []
    dag = tmp_path / 'test.dag'
    for node in group:
        path = tmp_path / f'nodes/decode/node_{node}/decode0.csv'
        path.parent.mkdir(parents=True)
        with path.open('w', newline='') as stream:
            writer = csv.DictWriter(stream, fieldnames=['uid', 'operation', 'Dimensions',
                                                       'comm. group', 'network_data (B)'], delimiter=';')
            writer.writeheader()
            writer.writerow(dict(uid='ar', operation='AllReduce', Dimensions='[8]',
                                 **{'comm. group': str(group), 'network_data (B)': 16}))
        rows.append(dict(uid='ar', src=node, dst=(node + 1) % 3,
                         bytes=[22, 22, 20][node], packets=1))
    ledger = Path(str(dag) + '.transfers.jsonl')
    ledger.write_text(''.join(json.dumps(row) + '\n' for row in rows))
    dag.write_text(''.join(f'OP ar@n{n}_d{(n+1)%3} COMM {n} {(n+1)%3}\n' for n in group))
    return dict(outdir=tmp_path, dag_path=dag, dtype='fp16', num_nodes=3,
                iter_phase='decode', iter_file='decode0', bpp=0)


def test_node_source_audit_checks_actual_ledger_and_dag(node_run):
    result = node_source_accounting(node_run)
    assert result['status'] == 'PASS' and result['expected_remote_bytes'] == 64
    assert result['allreduce_rows'] == result['packets'] == 3


def test_old_average_volume_is_rejected_even_at_bpp_zero(node_run):
    ledger = Path(str(node_run['dag_path']) + '.transfers.jsonl')
    rows = [json.loads(line) for line in ledger.read_text().splitlines()]
    for row in rows:
        row['bytes'] = 16 * 4 // 3  # Previous floor(average) formula loses bytes.
    ledger.write_text(''.join(json.dumps(row) + '\n' for row in rows))
    with pytest.raises(ValueError, match='transfer bytes/packets'):
        node_source_accounting(node_run)


def test_missing_dag_packet_is_rejected(node_run):
    dag = node_run['dag_path']
    dag.write_text('\n'.join(dag.read_text().splitlines()[:-1]) + '\n')
    with pytest.raises(ValueError, match='packet counts'):
        node_source_accounting(node_run)
