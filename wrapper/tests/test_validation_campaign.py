"""Fast tests only: never start a real campaign, generator or simulator."""
import csv
import importlib.util
import json
from pathlib import Path
import sys
from types import SimpleNamespace

import pytest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_validation_campaign as runner
from campaign_audit import dimension_audit, named_edge_audit, reconcile_source, trace_accounting
from validation_matrix import BASE, cases, config_text


def test_all_presets_validate_and_are_fresh(tmp_path):
    names = set()
    module = runner.wrapper_module()
    for case in cases():
        assert case['id'] not in names
        assert set(case['requires']) <= names
        names.add(case['id'])
        config = tmp_path / 'config.toml'
        config.write_text(config_text('campaign_unit_' + case['id'], case['parameters']))
        plan = module.load_and_validate(config)
        assert plan['outdir'] == plan['level_dir'] / 'wse_wg/out'
        assert not plan['skip_generation'] and not plan['skip_mapping'] and not plan['skip_mapper']
        assert plan['num_nodes'] == 56
        assert plan['bpp'] == case['parameters']['bpp']
        assert plan['mapping_enabled'] == case['parameters']['mapping']
    assert len(names) == 41
    assert {x['parameters']['dtype'] for x in cases()} == {'fp16', 'fp8'}


def test_subset_expands_prerequisites_and_small_excludes_full():
    selected = runner.select_cases('all', 'full_fp8')
    assert [row['id'] for row in selected] == ['fp8', 'mapping_fp8', 'full_fp8']
    assert not any(row['group'] == 'full' for row in runner.select_cases('small'))
    assert len(runner.select_cases('smoke')) == 4
    with pytest.raises(ValueError, match='unknown case'):
        runner.select_cases('all', 'typo')


def test_lm_head_prefix_and_context_boundaries():
    scope = next(row for row in cases() if row['id'] == 'dense_adjacent_moe_head')
    assert 'lm' in scope['parameters']['layers'].split(',')
    assert {1023, 1024, 1025} <= {row['parameters']['context'] for row in cases()}


@pytest.fixture
def named_inputs(tmp_path):
    dag, timing, graph = [tmp_path / name for name in ('test.dag', 'timing', 'graph')]
    dag.write_text('OP work COMPUTE 3\nOP gate BARRIER\nOP send#0 COMM 0 1\n'
                   'DEP work send#0\nDEP gate work\n')
    timing.write_text('uid type src dst fireCycle endCycle\n'
                      'work COMPUTE -1 -1 2 5\ngate BARRIER -1 -1 5 5\nsend#0 COMM 0 1 0 2\n')
    graph.write_text('NodeLine 0 0 0 MeshCore\nNodeLine 1 1 0 MeshCore\n')
    return dag, timing, graph, {'totalCycles': '6', 'totalPackets': '1', 'deliveredPackets': '1'}, tmp_path


def test_named_oracle_forward_edges_and_temporary_index_cleanup(named_inputs):
    result = named_edge_audit(*named_inputs)
    assert result['status'] == 'PASS' and result['edges'] == 2 and result['roots'] == 1
    assert result['packet_hops'] == 1
    assert not list(named_inputs[-1].glob('.named_audit_*'))


@pytest.mark.parametrize('before,after', [
    ('work COMPUTE -1 -1 2 5', 'work COMPUTE -1 -1 1 4'),
    ('work COMPUTE -1 -1 2 5', 'work COMPUTE -1 -1 2 6'),
    ('send#0 COMM 0 1 0 2', 'send#0 COMM 0 1 0 1'),
    ('gate BARRIER -1 -1 5 5', 'gate BARRIER -1 -1 5 6'),
])
def test_named_oracle_detects_corruption(named_inputs, before, after):
    named_inputs[1].write_text(named_inputs[1].read_text().replace(before, after))
    with pytest.raises(ValueError):
        named_edge_audit(*named_inputs)


def test_named_oracle_missing_reference(named_inputs):
    named_inputs[0].write_text(named_inputs[0].read_text().replace('DEP work send#0', 'DEP work absent'))
    with pytest.raises(ValueError, match='dependency violated'):
        named_edge_audit(*named_inputs)


def test_source_packet_ceil_self_zero_and_multicast(tmp_path):
    folder = tmp_path / 'traces/decode/node_0/decode0'
    folder.mkdir(parents=True)
    for core in range(36):
        (folder / f'core_{core}.csv').write_text('')
    (folder / 'core_0.csv').write_text(
        '0 READ 0 100 ;self\n1 READ 1 0 ;zero\n2 READ 1 9 ;rounded\n'
        '3 WRITE 2 4 ;write\n4 COPY 2 3 5 ;copy\n5 MULTICAST 1 1 2 3 5 ;fanout\n'
        '6 GEMM 1 2 3 ;gemm\n7 ADD 3 5 ;add\n8 BARRIER hash ;barrier\n')
    (folder / 'core_1.csv').write_text('0 BARRIER hash ;barrier\n')
    plan = dict(outdir=tmp_path, bpp=4, num_nodes=1, iter_file='decode0', core_gemm_rate=4, core_elem_rate=8)
    result = trace_accounting(plan)
    assert result['traffic'] == {(1, 0): 3, (0, 2): 1, (2, 3): 2, (1, 2): 2, (1, 3): 2}
    assert result['packets'] == 10 and result['compute'] == {2: 2} and result['barriers'] == 1
    dag = tmp_path / 'test.dag'
    rows = [f'OP p{i}_{j} COMM {src} {dst}' for i, ((src, dst), count) in enumerate(result['traffic'].items())
            for j in range(count)]
    dag.write_text('\n'.join(rows) + '\nOP c COMPUTE 2\nOP d COMPUTE 2\nOP b BARRIER\n')
    plan['dag_path'] = dag
    assert reconcile_source(plan, result)['status'] == 'PASS'
    dag.write_text(dag.read_text().replace('COMM 1 0', 'COMM 0 1', 1))
    with pytest.raises(ValueError, match='endpoint packet counts'):
        reconcile_source(plan, result)


def test_restore_only_exact_owned_config(tmp_path, monkeypatch):
    config = tmp_path / 'config.txt'
    config.write_text('original')
    monkeypatch.setattr(runner, 'CONFIG', config)
    (tmp_path / 'original_noc_config.txt').write_text('original')
    run = tmp_path / 'run'
    candidate = run / 'core_level/noc_sim/in/config.txt'
    candidate.parent.mkdir(parents=True)
    candidate.write_text('known temporary')
    state = {'cases': [{'parameters': {'level': 'core_level'}, 'attempts': [{'run_dir': str(run)}]}]}
    config.write_text('known temporary')
    runner.known_config_restore(tmp_path, state)
    assert config.read_text() == 'original'
    config.write_text('unrelated user edit')
    with pytest.raises(RuntimeError, match='refusing to overwrite'):
        runner.known_config_restore(tmp_path, state)
    assert config.read_text() == 'unrelated user edit'


def test_global_lock_excludes_another_campaign(tmp_path):
    with runner.campaign_lock(tmp_path / 'lock'):
        with pytest.raises(RuntimeError, match='global lock'):
            with runner.campaign_lock(tmp_path / 'lock'):
                pass


def fake_campaign(tmp_path, monkeypatch, statuses=('PENDING', 'PENDING')):
    root = tmp_path / 'campaign'
    root.mkdir()
    wrapper = tmp_path / 'wrapper'
    wrapper.mkdir()
    monkeypatch.setattr(runner, 'WRAPPER', wrapper)
    monkeypatch.setattr(runner, 'fingerprints', lambda: {'test': 1})
    monkeypatch.setattr(runner, 'known_config_restore', lambda *_: None)
    monkeypatch.setattr(runner, 'group_running', lambda _: False)
    monkeypatch.setattr(runner, 'machine_memory', lambda: {'MemAvailable': 60 * 1024 ** 2})
    monkeypatch.setattr(runner.shutil, 'disk_usage', lambda _: SimpleNamespace(free=500 * runner.GIB))
    monkeypatch.setattr(runner, 'wrapper_module', lambda: SimpleNamespace(load_and_validate=lambda _: None))
    state = dict(status='NEW', fingerprints={'test': 1}, prerequisites='PASS', limits={}, cases=[
        dict(id=f'case_{i}', group='small', requires=[], parameters=BASE.copy(), status=status, attempts=[])
        for i, status in enumerate(statuses)])
    class Process:
        pid = 99999
        returncode = 0
    monkeypatch.setattr(runner.subprocess, 'Popen', lambda *_, **__: Process())
    return root, state


def test_serial_failure_continues_and_resume_preserves_attempts(tmp_path, monkeypatch):
    root, state = fake_campaign(tmp_path, monkeypatch)
    calls = []
    def wait(_, evidence, __):
        calls.append(evidence)
        runner.save(evidence / 'result.json', {'status': 'FAIL' if len(calls) == 1 else 'PASS'})
        return None, None
    monkeypatch.setattr(runner, 'wait_worker', wait)
    assert runner.execute_campaign(root, state, 1, False) == 1
    assert [row['status'] for row in state['cases']] == ['FAIL', 'PASS']
    assert len(calls) == 2
    assert runner.execute_campaign(root, state, 1, True) == 0
    assert len(calls) == 3
    assert len(state['cases'][0]['attempts']) == 2
    assert calls[0] != calls[2] and calls[0].exists()
    assert len(state['cases'][1]['attempts']) == 1


def test_full_dependency_is_blocked_not_passed(tmp_path, monkeypatch):
    root, state = fake_campaign(tmp_path, monkeypatch, ('FAIL', 'PENDING'))
    state['cases'][1]['requires'] = ['case_0']
    assert runner.execute_campaign(root, state, 1, False) == 1
    assert state['cases'][1]['status'] == 'BLOCKED'
    assert not state['cases'][1]['attempts']


def test_resource_pause_creates_no_run(tmp_path, monkeypatch):
    root, state = fake_campaign(tmp_path, monkeypatch)
    monkeypatch.setattr(runner, 'machine_memory', lambda: {'MemAvailable': 1024 ** 2})
    assert runner.execute_campaign(root, state, 1, False) == 75
    assert state['status'] == 'PAUSED_RESOURCES'
    assert not state['cases'][0]['attempts']


def test_version_mismatch_refuses_to_resume(tmp_path, monkeypatch):
    root, state = fake_campaign(tmp_path, monkeypatch)
    monkeypatch.setattr(runner, 'fingerprints', lambda: {'test': 2})
    with pytest.raises(RuntimeError, match='changed since campaign creation'):
        runner.execute_campaign(root, state, 1, False)


def test_checkpoint_and_reports(tmp_path):
    path = tmp_path / 'state.json'
    runner.save(path, {'status': 'RUNNING'})
    runner.save(path, {'status': 'PASS'})
    assert json.loads(path.read_text())['status'] == 'PASS'
    assert not path.with_name('state.json.tmp').exists()


def test_resume_recovers_published_success_without_relaunch(tmp_path, monkeypatch):
    root, state = fake_campaign(tmp_path, monkeypatch, ('RUNNING', 'PASS'))
    evidence = tmp_path / 'completed_worker'
    evidence.mkdir()
    runner.save(evidence / 'result.json', {'status': 'PASS', 'finished': runner.now()})
    state['cases'][0]['attempts'] = [dict(evidence=str(evidence), pid=99999, number=1,
                                         run_dir=str(tmp_path / 'prior'), status='RUNNING')]
    monkeypatch.setattr(runner.subprocess, 'Popen', lambda *_, **__: pytest.fail('completed case relaunched'))
    assert runner.execute_campaign(root, state, 1, False) == 0
    assert state['cases'][0]['status'] == 'PASS'
    assert len(state['cases'][0]['attempts']) == 1


def test_live_orphan_blocks_resume(tmp_path, monkeypatch):
    root, state = fake_campaign(tmp_path, monkeypatch, ('RUNNING', 'PASS'))
    state['cases'][0]['attempts'] = [dict(pid=99999, evidence=str(tmp_path))]
    monkeypatch.setattr(runner, 'group_running', lambda _: True)
    with pytest.raises(RuntimeError, match='still active'):
        runner.execute_campaign(root, state, 1, False)


def test_process_group_stop_includes_grandchild():
    import subprocess
    import time
    process = subprocess.Popen([sys.executable, '-c',
        'import subprocess,sys,time;subprocess.Popen([sys.executable,"-c","import time;time.sleep(30)"]);time.sleep(30)'],
        start_new_session=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        time.sleep(.1)
        assert runner.group_running(process.pid)
        runner.stop_process(process)
        assert not runner.group_running(process.pid)
    finally:
        if runner.group_running(process.pid):
            runner.stop_process(process)


def test_packetized_dependencies_wait_for_every_chunk_and_keep_parallelism():
    path = HERE.parents[1] / 'integration/core_level/trace_schedule.py'
    spec = importlib.util.spec_from_file_location('campaign_packet_fixture', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    cores = {0: [(0, 'READ', ['1', '9'], []), (1, 'GEMM', ['1', '2', '3'], [0]),
                 (2, 'WRITE', ['1', '5'], [1]), (3, 'BARRIER', ['gate'], []),
                 (4, 'COPY', ['1', '2', '5'], [])]}
    _, ops, deps, _ = module.build_dag(cores, 36, 36, 4, 4, 8)
    reads = {f'c0_i0#{i}' for i in range(3)}
    writes = {f'c0_i2#{i}' for i in range(2)}
    assert deps['c0_i1'] == reads
    assert all(not deps[uid] for uid in reads)  # No artificial delivery chain.
    assert all(deps[uid] == {'c0_i1'} for uid in writes)
    assert reads | writes | {'c0_i1'} == deps['b_gate_0']
    assert deps['c0_i4#0'] == deps['c0_i4#1'] == {'b_gate_0'}
    assert len([op for op in ops.values() if op[0] == 'COMM']) == 7


@pytest.fixture
def dimension_inputs(tmp_path):
    model = tmp_path / 'model.json'
    model.write_text(json.dumps(dict(num_hidden_layers=1, num_attention_heads=4,
                                    kv_lora_rank=8, qk_rope_head_dim=2)))
    plan = dict(model_path=model, phases={'decode': dict(dp_attn=1, tp_attn=2, sp=2)},
                bsz=3, prefill_len=33, iter_file='decode2', dtype='fp16', num_nodes=4, outdir=tmp_path)
    for node in range(4):
        path = tmp_path / f'nodes/decode/node_{node}/decode2.csv'
        path.parent.mkdir(parents=True)
        with path.open('w', newline='') as stream:
            writer = csv.writer(stream, delimiter=';')
            writer.writerow(['uid', 'operation', 'Dimensions', 'memory_footprint (B)', 'comm. group'])
            writer.writerow(['decode0_attn_absorb_absorbattn', 'MLAAbsorbAttention',
                'Q: [3, 1, 2, 8], KV: [3, 18, 8], PE: [3, 18, 2] -> [3, 1, 2, 8]', 1080, 'N/A'])
            writer.writerow(['decode0_attn_absorb_ar_tp', 'AllReduce', '', 0,
                             list(range(node // 2 * 2, node // 2 * 2 + 2))])
            writer.writerow(['decode0_attn_absorb_ar_sp', 'AllReduce', '', 0,
                             [node % 2, node % 2 + 2]])
    return plan


def test_configured_dimensions_and_noncontiguous_groups(dimension_inputs):
    result = dimension_audit(dimension_inputs)
    assert result['context'] == 35 and result['padding'] == 1
    assert result['attention_rows'] == 4 and result['collective_groups'] == 8


@pytest.mark.parametrize('changes', [dict(bsz=4), dict(prefill_len=32), dict(dtype='fp8')])
def test_dimension_oracle_rejects_wrong_parameter_propagation(dimension_inputs, changes):
    with pytest.raises(ValueError):
        dimension_audit({**dimension_inputs, **changes})


def test_dimension_oracle_detects_wrong_group(dimension_inputs):
    path = dimension_inputs['outdir'] / 'nodes/decode/node_0/decode2.csv'
    path.write_text(path.read_text().replace('[0, 2]', '[0, 1]'))
    with pytest.raises(ValueError, match='group mismatch'):
        dimension_audit(dimension_inputs)


def test_coverage_accepts_packet_suffixes(tmp_path):
    # Reuse a tiny independent Stage-1/trace fixture, not generated real outputs.
    spec = importlib.util.spec_from_file_location('coverage_fixture', HERE / 'test_stage2_coverage_audit.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    _, _, _, _, _, timing = module.fixture(tmp_path)
    timing.write_text(timing.read_text().replace('c0_i2 ', 'c0_i2#0 ').replace('c0_i7 ', 'c0_i7_d1#1 '))
    assert module.audit(tmp_path)['status'] == 'PASS'
