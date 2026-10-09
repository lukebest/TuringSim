import importlib.util
import csv
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

import pytest


HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
spec = importlib.util.spec_from_file_location('stage2_profile',HERE/'profile_stage2.py')
profile = importlib.util.module_from_spec(spec)
spec.loader.exec_module(profile)
summary_spec = importlib.util.spec_from_file_location('stage2_summary', HERE/'summarize_stage2_profile.py')
summary = importlib.util.module_from_spec(summary_spec)
summary_spec.loader.exec_module(summary)


def test_progress_tracks_partial_lines_and_checkpoints(tmp_path):
    log = tmp_path/'stage2.log'
    log.write_text('Mapping decode0_first in node_id 0\nMapping Barrier decode0_gate')
    progress = profile.Progress(log)
    progress.read(1)
    assert progress.uid == 'decode0_first'
    with log.open('a') as target:
        target.write(' group=(0,) occurrence=0\n'
                     '[mem] ops=1000 layer=decode0 rss=90MB tensors=12 traces=3000 exported=0\n'
                     'WARNING CANARY: example\nerror: second example\nExported traces for node 0.\n')
    progress.read(2)
    progress.stream.close()
    assert progress.uid == 'decode0_gate'
    assert progress.processed == 1000 and progress.traces == 3000
    assert progress.live_tensors == 12 and progress.exported == 1
    assert progress.warning_count == 2


def test_proc_values_ignores_non_numeric_fields(tmp_path):
    path = tmp_path/'status'
    path.write_text('Name:\tpython\nVmRSS:\t123 kB\nThreads:\t1\nempty:\n')
    assert profile.proc_values(path) == {'VmRSS':123,'Threads':1}


def test_time_and_text_allocation_models(tmp_path):
    path = tmp_path/'stage2.time'
    path.write_text('Elapsed (wall clock) time (h:mm:ss or m:ss): 2:03:04.56\n'
                    'Maximum resident set size (kbytes): 123456\nExit status: 0\n')
    assert summary.read_time(path) == {
        'wall_seconds': 7384.56, 'peak_rss_kib': 123456, 'exit_code': 0}
    items = []
    for count in range(1000):
        assert summary.list_allocation(count) == sys.getsizeof(items)
        items.append(None)
    model = summary.text_payload({'core': {'lines': 2, 'bytes': 6}})
    assert model['ascii_strings_raw_bytes'] == 2*sys.getsizeof('ab')
    pair = []
    pair.append(None)
    pair.append(None)
    assert model['core_list_allocation_bytes'] == sys.getsizeof(pair)


def test_sample_labels_use_residence_not_overlapping_spans(tmp_path):
    path = tmp_path/'samples.csv'
    path.write_text('seconds,layer,rss_kib,hwm_kib,live_tensor_checkpoint,fd_count,threads\n'
                    '1,decode0,10,10,5,6,1\n'
                    '2,decode1,20,20,7,8,1\n'
                    '3,decode0,15,20,9,7,1\n'
                    '4,decode2,12,20,8,6,1\n')
    result = summary.sample_summary(path)
    assert result['layers']['decode0']['sampled_label_seconds'] == 2
    assert result['layers']['decode0']['last_sample_seconds'] == 3
    assert result['layers']['decode1']['sampled_label_seconds'] == 1
    assert result['sampled_peak_context']['layer'] == 'decode1'
    assert result['max_file_descriptors'] == 8


def test_allocator_snapshot_parser(tmp_path):
    path = tmp_path/'stage2.log'
    path.write_text('[allocator] mapping_ready uid=decode0_example\n'
                    '    5     96           7            1000           183\n'
                    '# arenas allocated current         =                    2\n'
                    '2 arenas * 1048576 bytes/arena    =            2,097,152\n'
                    '# bytes in allocated blocks        =               96,000\n'
                    '2 unused pools * 16384 bytes      =               32,768\n'
                    '[allocator-end] mapping_ready\n')
    result, = summary.allocator_snapshots(path)
    assert result['uid'] == 'decode0_example'
    assert result['arena_total_bytes'] == 2097152
    assert result['bytes_in_allocated_blocks'] == 96000
    assert result['unused_pool_bytes'] == 32768
    assert result['size_classes'][0]['blocks_in_use'] == 1000


def test_operation_and_stack_aggregation(tmp_path):
    path = tmp_path/'operations.csv'
    fields = ['uid', 'kind', 'wall_s', 'constructor_s', 'registry_before_s',
              'lifetime_s', 'registry_difference_s', 'birth_records_s', 'other_s',
              'registry_before_keys', 'registry_difference_keys', 'new_names',
              'live_tensors', 'birth_entries', 'dropped_entries']
    with path.open('w', newline='') as target:
        writer = csv.DictWriter(target, fieldnames=fields)
        writer.writeheader()
        for number in range(40):
            row = {field: number for field in fields}
            row.update(uid=str(number), kind='Linear')
            writer.writerow(row)
    result = summary.operation_summary(path)
    assert result['operations'] == 40
    assert result['by_kind']['Linear']['wall_s'] == sum(range(40))
    assert result['maxima']['live_tensors']['uid'] == '39'
    assert len(result['most_expensive_operations']) == 30
    assert result['most_expensive_operations'][-1]['uid'] == '10'
    stack_path = tmp_path/'stacks.json'
    stack_path.write_text(json.dumps([{'count': 3, 'stack': [
        ['/tmp/frozen/src/layer.py', 1, 'map'],
        ['/tmp/frozen/src/layer.py', 2, 'map'],
        ['<driver>', 3, 'run']]}]))
    sampled = summary.stack_summary(stack_path)
    assert sampled['samples'] == 3
    assert sampled['leaf_locations']['src/layer.py:1 map'] == 3
    assert sampled['inclusive_functions']['src/layer.py map'] == 3


def test_warning_audit_checks_console_and_private_logs(tmp_path):
    (tmp_path/'logs/core_level').mkdir(parents=True)
    (tmp_path/'stage2.log').write_text('Mapping decode0_op\nOperation Add not recognized.\n')
    (tmp_path/'logs/core_level/node0.log').write_text('ACTUAL: reads 1 KB\nvalue nan\n')
    result = summary.warning_audit(tmp_path)
    assert result['files_checked'] == 2 and result['matching_lines'] == 2
    assert result['examples'][0]['line'] == 2


@pytest.mark.skipif(sys.platform != 'linux' or not shutil.which('/usr/bin/time'),
                    reason='Linux procfs and GNU time required')
def test_sampler_tolerates_transient_proc_permission_error(tmp_path, monkeypatch):
    fixtures = REPO/'wse-workload-generator/src/core_level/tests/fixtures/stage2_semantics'
    if not fixtures.is_dir():
        pytest.skip('local stage2 fixtures not present')
    inputs, output = tmp_path/'inputs', tmp_path/'profile'
    (inputs/'in').mkdir(parents=True)
    shutil.copyfile(fixtures/'one_node.json', inputs/'in/system.json')
    shutil.copytree(fixtures/'add', inputs/'out')
    original = profile.proc_values
    injected = False
    def sample(path):
        nonlocal injected
        if path.name == 'status' and not injected:
            injected = True
            raise PermissionError('simulated exiting-child procfs race')
        return original(path)
    monkeypatch.setattr(profile, 'proc_values', sample)
    monkeypatch.setattr(sys, 'argv', ['profile_stage2.py', '--output', str(output),
        '--inputs', str(inputs), '--sample-seconds', '0.05'])
    assert profile.main() == 0
    result = json.loads((output/'summary.json').read_text())
    # The real child's exit can independently produce the same procfs race.
    assert injected and result['skipped_proc_samples']['PermissionError'] >= 1
    assert result['output_complete']


@pytest.mark.skipif(sys.platform != 'linux' or not shutil.which('/usr/bin/time'),
                    reason='Linux procfs and GNU time required')
@pytest.mark.parametrize('fixture,system', [
    ('add', 'one_node.json'), ('view', 'one_node.json'),
    ('alltoall_barriers', 'three_nodes.json'), ('subgroup_barrier', 'three_nodes.json'),
])
def test_native_and_diagnostic_tiny_runs_match(tmp_path, fixture, system):
    fixtures = REPO/'wse-workload-generator/src/core_level/tests/fixtures/stage2_semantics'
    if not fixtures.is_dir():
        pytest.skip('local stage2 fixtures not present')
    inputs = tmp_path/'inputs'
    (inputs/'in').mkdir(parents=True)
    shutil.copyfile(fixtures/system,inputs/'in/system.json')
    shutil.copytree(fixtures/fixture,inputs/'out')
    cases = []
    for name,extra in [('native',[]),('diagnostic',['--driver',str(HERE/'diagnostic_stage2.py')])]:
        output = tmp_path/name
        result = subprocess.run([sys.executable,str(HERE/'profile_stage2.py'),
            '--output',str(output),'--inputs',str(inputs),'--layers','all',
            '--sample-seconds','0.05',*extra],capture_output=True,text=True,timeout=60,
            env=dict(os.environ,STAGE2_PROFILE_DEEP_LAYERS='decode0'))
        assert result.returncode == 0, result.stdout + result.stderr + (output/'stage2.log').read_text()
        case_summary = json.loads((output/'summary.json').read_text())
        assert case_summary['exit_code'] == 0 and case_summary['trace_instructions'] > 0
        assert case_summary['max_observed_hwm_kib'] > 0 and case_summary['warning_count'] == 0
        cases.append(json.loads((output/'trace_accounting.json').read_text()))
    assert cases[0] == cases[1]
    compared = summary.compare(tmp_path/'native', tmp_path/'diagnostic')
    assert compared['byte_identical_trace_files'] == len(cases[0])
    if fixture == 'add':
        # Deliberate source transitions require the exact pair, never a broad
        # bypass of input/configuration validation.
        metadata_path = tmp_path/'diagnostic/metadata.json'
        original = metadata_path.read_text()
        metadata = json.loads(original)
        old_hash = metadata['source_sha256']
        metadata['source_sha256'] = 'intentional-new-source'
        metadata_path.write_text(json.dumps(metadata))
        with pytest.raises(ValueError, match='source_sha256'):
            summary.compare(tmp_path/'native', tmp_path/'diagnostic')
        with pytest.raises(ValueError, match='hash pair'):
            summary.compare(tmp_path/'native', tmp_path/'diagnostic',
                            source_hash_pair=(old_hash, 'wrong-source'))
        assert summary.compare(tmp_path/'native', tmp_path/'diagnostic',
                               source_hash_pair=(old_hash, 'intentional-new-source')) == compared
        metadata['python'] = 'different-python'
        metadata_path.write_text(json.dumps(metadata))
        with pytest.raises(ValueError, match='python'):
            summary.compare(tmp_path/'native', tmp_path/'diagnostic',
                            source_hash_pair=(old_hash, 'intentional-new-source'))
        metadata_path.write_text(original)
    if hasattr(sys, '_debugmallocstats'):
        pools = summary.allocator_snapshots(tmp_path/'diagnostic/stage2.log')
        assert pools and pools[-1]['arena_total_bytes'] > 0
    events = [json.loads(line) for line in (tmp_path/'diagnostic/diagnostic_events.jsonl').read_text().splitlines()]
    assert any(event['event'] == 'deep_payload' and not event['label'] == 'mapping_ready' for event in events)
    setup, = [event for event in events if event['event'] == 'deep_payload'
              and event['label'] == 'mapping_ready']
    assert setup['payload_bytes']['graph'] > 0
    assert 'setup_barrier_schedule_excluding_prior_groups' in setup['payload_bytes']
    capacities = [event for event in events if event['event'] == 'history_capacity_change']
    assert capacities and all(event['birth_table_bytes'] > 0
                              and event['dropped_table_bytes'] > 0 for event in capacities)
    assert any(event['event'] == 'after_graph_release' for event in events)
    totals = json.loads((tmp_path/'diagnostic/phase_totals.json').read_text())
    assert totals['phase_wall_cpu_seconds']['constructor'][0] > 0
    assert totals['name_accounting']['count'] > 0
    with (tmp_path/'diagnostic/operations.csv').open() as source:
        rows = list(csv.DictReader(source))
    assert sum(int(row['new_names']) for row in rows) == totals['name_accounting']['count']
    for phase in ('registry_before', 'registry_difference'):
        assert sum(int(row[phase+'_keys']) for row in rows) == totals[
            'registry_keys_copied_to_snapshot_sets'].get(phase, 0)
    if 'with TensorRegistry.track_registrations()' in (REPO/'wse-workload-generator/src/generate_traces.py').read_text():
        assert totals['discovery_algorithm'] == 'incremental'
        assert totals['registry_keys_copied_to_snapshot_sets'] == {}
        assert totals['phase_wall_cpu_seconds']['new_name_filter'][0] > 0
    if fixture in {'alltoall_barriers', 'subgroup_barrier'}:
        assert totals['phase_wall_cpu_seconds']['stage1_barrier'][0] > 0
        assert totals['stage1_gate_count'] > 0
