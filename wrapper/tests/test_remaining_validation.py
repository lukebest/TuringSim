"""Fast plan/launcher checks: never launch workload generation or simulation."""
import json
from pathlib import Path
import sys

import pytest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_validation_campaign as runner
import validate_remaining as launcher
from remaining_validation_matrix import cases, SCOPE, UNEVEN
from validation_matrix import config_text


def test_exact_scope_order_and_prerequisites():
    matrix = cases()
    assert len(matrix) == 20
    assert [sum(c['phase'] == p for c in matrix) for p in (1, 2, 3, 4)] == [3, 9, 5, 3]
    seen = set()
    for case in matrix:
        assert case['id'] not in seen
        assert set(case['requires']) <= seen
        seen.add(case['id'])
    assert [c['id'] for c in matrix[-3:]] == ['F1_full_baseline', 'F2_full_uneven', 'F3_full_empty']
    assert all(c['parameters']['layers'] == 'all' and c['parameters']['mapping']
               and c['parameters']['bpp'] == 0 for c in matrix[-3:])


def test_every_config_is_fresh_valid_and_isolated(tmp_path):
    module = runner.wrapper_module()
    paths = set()
    for case in cases():
        config = tmp_path / 'config.toml'
        config.write_text(config_text('remaining_unit_' + case['id'], case['parameters']))
        plan = module.load_and_validate(config)
        assert not any(plan[k] for k in ('skip_generation', 'skip_mapper', 'skip_mapping'))
        assert plan['level_dir'] == plan['outdir'].parents[1]
        assert plan['level_dir'].name == case['parameters']['level']
        assert plan['level_dir'] not in paths
        paths.add(plan['level_dir'])
        assert plan['mapping_enabled'] == case['parameters']['mapping']
        assert plan['bpp'] == case['parameters']['bpp']
        if case['phase'] == 3:
            assert plan['iter_file'] == 'decode10'
            assert plan['prefill_len'] + 10 == (139 if case['id'].startswith('D2_') else 42)


def test_interaction_and_iteration_settings():
    matrix = {c['id']: c['parameters'] for c in cases()}
    for key in ('C1_uneven_fp8', 'C2_uneven_bpp', 'C3_uneven_mapping', 'C7_uneven_scope',
                'D2_iter10_uneven', 'F2_full_uneven'):
        assert all(matrix[key][k] == v for k, v in UNEVEN.items())
    for key in ('C4_empty_fp8', 'C5_empty_bpp', 'C6_empty_mapping', 'C8_empty_scope',
                'D3_iter10_empty_fp8', 'F3_full_empty'):
        assert matrix[key]['bsz'] == 1 and matrix[key]['dp'] == 7
    for key in ('C0_scope_mapping', 'C7_uneven_scope', 'C8_empty_scope', 'D1_iter10_scope'):
        assert matrix[key]['layers'] == SCOPE
    for key in ('D1_iter10_scope', 'D2_iter10_uneven', 'D3_iter10_empty_fp8', 'D4_iter10_node_bpp'):
        assert (matrix[key]['iteration'], matrix[key]['decode_len'], matrix[key]['simplified']) == ('decode_last', 11, 1)
    interior = matrix['D5_iter10_interior']
    assert (interior['iteration'], interior['decode_len'], interior['simplified']) == ('decode10', 12, 0)


def test_selection_has_no_old_cases_and_includes_full_prerequisites():
    small = runner.select_cases('small', case_factory=cases)
    assert len(small) == 17 and all(c['group'] != 'full' for c in small)
    full = runner.select_cases('all', 'F2_full_uneven', case_factory=cases)
    assert [c['id'] for c in full] == ['C1_uneven_fp8', 'C2_uneven_bpp', 'C3_uneven_mapping',
                                      'C7_uneven_scope', 'F2_full_uneven']
    with pytest.raises(ValueError, match='unknown case'):
        runner.select_cases('all', 'baseline', case_factory=cases)
    assert len(runner.select_cases('all')) == 41  # Original campaign remains unchanged.


def test_launcher_preview_is_read_only_and_scoped(tmp_path, monkeypatch, capsys):
    root = tmp_path / 'profiling'
    monkeypatch.setattr(runner, 'PROFILING', root)
    monkeypatch.setattr(sys, 'argv', ['validate_remaining.py', '--campaign', 'preview', '--list'])
    assert launcher.main() == 0
    output = capsys.readouterr().out
    assert '20 cases.' in output and 'F3_full_empty' in output
    assert 'full_multicast' not in output and not root.exists()


@pytest.mark.parametrize('kind', [None, 'robustness_v1'])
def test_resume_rejects_original_campaign_even_for_preview(tmp_path, monkeypatch, kind):
    root = tmp_path / 'old'
    root.mkdir()
    state = dict(cases=[])
    if kind:
        state['kind'] = kind
    (root / 'campaign.json').write_text(json.dumps(state))
    monkeypatch.setattr(runner, 'PROFILING', tmp_path)
    monkeypatch.setattr(sys, 'argv', ['validate_remaining.py', '--resume', 'old', '--list'])
    with pytest.raises(SystemExit) as exc:
        launcher.main()
    assert exc.value.code == 2


def test_original_launcher_cannot_resume_remaining_plan(tmp_path, monkeypatch):
    root = tmp_path / 'remaining'
    root.mkdir()
    (root / 'campaign.json').write_text(json.dumps(dict(kind='remaining_v1', cases=cases())))
    monkeypatch.setattr(runner, 'PROFILING', tmp_path)
    monkeypatch.setattr(sys, 'argv', ['run_validation_campaign.py', '--resume', 'remaining', '--list'])
    with pytest.raises(SystemExit):
        runner.main()


def test_resume_preview_uses_saved_subset(tmp_path, monkeypatch, capsys):
    root = tmp_path / 'remaining'
    root.mkdir()
    saved = cases()[:3]
    (root / 'campaign.json').write_text(json.dumps(dict(kind='remaining_v1', cases=saved)))
    monkeypatch.setattr(runner, 'PROFILING', tmp_path)
    monkeypatch.setattr(sys, 'argv', ['validate_remaining.py', '--resume', 'remaining', '--list'])
    assert launcher.main() == 0
    assert '3 cases.' in capsys.readouterr().out


def test_new_campaign_persists_plan_without_starting_workers(tmp_path, monkeypatch):
    module = runner.wrapper_module()
    module.ensure_simulator_built = lambda _: None
    config = tmp_path / 'noc_config.txt'
    config.write_text('original config')
    monkeypatch.setattr(runner, 'CONFIG', config)
    monkeypatch.setattr(runner, 'PROFILING', tmp_path / 'profiling')
    monkeypatch.setattr(runner, 'wrapper_module', lambda: module)
    monkeypatch.setattr(runner, 'fingerprints', lambda: {'test': 1})
    def execute(root, state, lock_fd, retry_failed):
        assert state['kind'] == 'remaining_v1'
        assert len(state['cases']) == 20
        assert state['limits']['packetized_packets'] == 5_000_000
        assert (root / 'original_noc_config.txt').read_text() == 'original config'
        assert all(c['status'] == 'PENDING' and c['attempts'] == [] for c in state['cases'])
        return 0
    monkeypatch.setattr(runner, 'execute_campaign', execute)
    monkeypatch.setattr(sys, 'argv', ['validate_remaining.py', '--campaign', 'unit_remaining'])
    assert launcher.main() == 0


@pytest.mark.parametrize('failed,blocked', [
    ('C0_scope_mapping', 'F1_full_baseline'),
    ('C2_uneven_bpp', 'F2_full_uneven'),
    ('C5_empty_bpp', 'F3_full_empty'),
])
def test_actual_plan_blocks_only_dependent_full_case(tmp_path, monkeypatch, failed, blocked):
    from test_validation_campaign import fake_campaign
    root, state = fake_campaign(tmp_path, monkeypatch)
    state['cases'] = [c | dict(status='PENDING', attempts=[]) for c in cases()]
    def wait(_, evidence, __):
        status = 'FAIL' if f'__{failed}__' in str(evidence) else 'PASS'
        runner.save(evidence / 'result.json', dict(status=status))
        return None, None
    monkeypatch.setattr(runner, 'wait_worker', wait)
    assert runner.execute_campaign(root, state, 1, False) == 1
    rows = {c['id']: c for c in state['cases']}
    assert rows[failed]['status'] == 'FAIL'
    assert rows[blocked]['status'] == 'BLOCKED' and not rows[blocked]['attempts']
    assert all(c['status'] == 'PASS' for c in state['cases'] if c['id'] not in {failed, blocked})
    # The unchanged code can be resumed into a fresh retry without rerunning PASS cases.
    monkeypatch.setattr(runner, 'wait_worker', lambda _, evidence, __:
                        (runner.save(evidence / 'result.json', dict(status='PASS')), None))
    assert runner.execute_campaign(root, state, 1, True) == 0
    assert len(rows[failed]['attempts']) == 2 and len(rows[blocked]['attempts']) == 1
    assert all(len(c['attempts']) == 1 for c in state['cases'] if c['id'] != failed)
