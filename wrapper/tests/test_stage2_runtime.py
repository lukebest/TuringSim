import ast
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

import pytest


REPO = Path(__file__).resolve().parents[2]
DRIVER = Path(__file__).with_name('profile_stage2_runtime.py')
spec = importlib.util.spec_from_file_location('stage2_runtime', DRIVER)
runtime = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runtime)


@pytest.mark.parametrize('dims', [[8, 1024, 64], [0, 2], [2**35, 3], [-2, 3]])
def test_integer_product_rewrite_preserves_values(dims):
    tree = ast.parse('eval("*".join(map(str, dims)))', mode='eval')
    change = runtime.IntegerProducts()
    patched = change.visit(tree)
    assert change.replacements == 1
    import math
    assert eval(compile(ast.fix_missing_locations(patched), '<test>', 'eval'),
                {'dims': dims, '_runtime_prod': math.prod}) == eval('*'.join(map(str, dims)))


@pytest.mark.parametrize('expression', ['eval("2+3")', 'eval(expression)',
                                       'eval("+".join(map(str, dims)))'])
def test_arbitrary_eval_is_not_rewritten(expression):
    change = runtime.IntegerProducts()
    change.visit(ast.parse(expression, mode='eval'))
    assert change.replacements == 0


def test_suppressed_debug_probe_does_not_evaluate_arguments():
    change = runtime.SuppressedDebug()
    tree = change.visit(ast.parse('logging.debug(expensive())\nresult = 7'))
    assert change.replacements == 1
    namespace = {}
    exec(compile(ast.fix_missing_locations(tree), '<test>', 'exec'), namespace)
    assert namespace['result'] == 7


@pytest.mark.parametrize('fixture,system', [
    ('add', 'one_node.json'), ('view', 'one_node.json'),
    ('alltoall_barriers', 'three_nodes.json'),
    ('subgroup_barrier', 'three_nodes.json'),
])
def test_experimental_variants_match_tiny_native_outputs(tmp_path, fixture, system):
    fixtures = REPO/'wse-workload-generator/src/core_level/tests/fixtures/stage2_semantics'
    if not fixtures.is_dir():
        pytest.skip('Local Stage-2 fixtures absent')
    inventories = []
    for variant in ['baseline', 'snapshot', 'registry', 'products', 'registry_products',
                    'registry_products_debug', 'phases', 'snapshot_phases']:
        case = tmp_path/variant
        case.mkdir()
        shutil.copytree(fixtures/fixture, case/'out')
        (case/'configs').symlink_to(REPO/'wse-workload-generator/configs')
        (case/'logs/core_level').mkdir(parents=True)
        environment = dict(os.environ, PYTHONPATH=str(REPO/'wse-workload-generator'),
                           STAGE2_PROFILE_DIR=str(case),
                           STAGE2_RUNTIME_VARIANT=('baseline' if variant == 'phases' else
                                                  'snapshot' if variant == 'snapshot_phases' else variant),
                           STAGE2_RUNTIME_PHASES='1' if variant.endswith('phases') else '0',
                           STAGE2_RUNTIME_CPROFILE='0', MPLBACKEND='Agg', OMP_NUM_THREADS='1')
        command = ([sys.executable, '-m', 'src.generate_traces'] if variant == 'baseline'
                   else [sys.executable, str(DRIVER)])
        command += ['--system_config', str(fixtures/system), '--outdir', str(case/'out'),
                    '--layers', 'all', '--iter', 'decode0', '--dtype', 'fp16',
                    '--log', 'info', '--trace_storage', 'stream']
        completed = subprocess.run(command, cwd=case, env=environment,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        assert completed.returncode == 0, completed.stdout
        assert 'CANARY' not in completed.stdout and 'WARNING' not in completed.stdout
        inventories.append({str(p.relative_to(case)): p.read_bytes()
                            for root in [case/'out/traces', case/'logs/core_level']
                            for p in root.rglob('*') if p.is_file()})
        if variant != 'baseline':
            meta = json.loads((case/'runtime_probe.json').read_text())
            assert not meta['production_sources_modified']
            if variant.endswith('phases'):
                assert meta['mapped_operations'] and meta['mapping_phases']
    assert inventories and all(x == inventories[0] for x in inventories[1:])
