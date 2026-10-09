"""Isolated runtime investigation driver, not a production optimization.

Used by profile_stage2.py --driver. STAGE2_RUNTIME_VARIANT selects baseline,
snapshot (old discovery), registry, products, registry_products, or INFO-only
registry_products_debug. The registry variant uses production tracking when
available; historical frozen sources still support the earlier prototype.
Optional STAGE2_RUNTIME_CPROFILE=1 collects deterministic call statistics;
STAGE2_RUNTIME_PHASES=1 collects lightweight mapping-phase timers. Experimental
replacements are compiled in memory against the frozen source; tensor
lifetimes/checks are not disabled.
"""
import argparse
import ast
import cProfile
import inspect
import json
import math
import os
from pathlib import Path
import pstats
import sys
import textwrap
import time
from collections import defaultdict


def generator_source(generator):
    function = generator._generate_traces
    if hasattr(function, '_runtime_source'):
        return function._runtime_source
    return inspect.getsource(function)


def install_generator_source(generator, source, filename):
    exec(compile(source, filename, 'exec'), generator.__dict__)
    # Subsequent diagnostic hooks need source for this in-memory function too.
    generator._generate_traces._runtime_source = source


class MappingPhases:
    """Scalar timers only: no locals() snapshots or retained layer objects."""
    def __init__(self):
        self.phase = None
        self.totals = defaultdict(float)
        self.by_kind = defaultdict(lambda: defaultdict(float))
        self.copied_keys = defaultdict(int)
        self.operations = 0

    def mark(self, phase):
        now = time.perf_counter()
        if self.phase:
            elapsed = now-self.started
            self.totals[self.phase] += elapsed
            self.by_kind[self.kind][self.phase] += elapsed
        self.phase, self.started = phase, time.perf_counter()

    def begin(self, kind):
        self.kind = kind
        self.operations += 1
        self.mark('cross_barrier')

    def copy(self, phase):
        from src.core_level.common.tensor import TensorRegistry
        self.mark(phase)
        self.copied_keys[phase] += len(TensorRegistry._registry)


def instrument_phases(generator, phases):
    source = generator_source(generator)
    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise RuntimeError('Nonunique phase anchor: '+old[:70])
        source = source.replace(old, new)
    replace('        # Insert cross-layer barrier before instruction-producing layers\n',
            '        _runtime_phases.begin(layer_class.__name__)\n'
            '        # Insert cross-layer barrier before instruction-producing layers\n')
    incremental = 'with TensorRegistry.track_registrations() as registrations:' in source
    if incremental:
        replace('        with TensorRegistry.track_registrations() as registrations:\n',
                '        _runtime_phases.mark("constructor_and_previous_layer_teardown")\n'
                '        with TensorRegistry.track_registrations() as registrations:\n')
        replace('            layer = layer_class(**layer_params)\n            layer.log_stats()\n',
                '            layer = layer_class(**layer_params)\n'
                '            _runtime_phases.mark("stats")\n            layer.log_stats()\n')
    else:
        replace('        registry_before = set(TensorRegistry._registry.keys())\n',
                '        _runtime_phases.copy("registry_before")\n'
                '        registry_before = set(TensorRegistry._registry.keys())\n')
        replace('        layer = layer_class(**layer_params)\n        layer.log_stats()\n',
                '        _runtime_phases.mark("constructor_and_previous_layer_teardown")\n'
                '        layer = layer_class(**layer_params)\n'
                '        _runtime_phases.mark("stats")\n        layer.log_stats()\n')
    replace('        # Release memory (C4a.5 OOM fix): decrement this op\'s input consumer\n',
            '        _runtime_phases.mark("lifetime")\n'
            '        # Release memory (C4a.5 OOM fix): decrement this op\'s input consumer\n')
    if incremental:
        replace('        for t_uid in registrations.take_surviving():\n',
                '        _runtime_phases.mark("new_name_filter")\n'
                '        _runtime_found = registrations.take_surviving()\n'
                '        _runtime_phases.mark("birth_records")\n'
                '        for t_uid in _runtime_found:\n')
    else:
        replace('        for t_uid in set(TensorRegistry._registry.keys()) - registry_before:\n',
                '        _runtime_phases.copy("registry_difference")\n'
                '        _runtime_found = set(TensorRegistry._registry.keys()) - registry_before\n'
                '        _runtime_phases.mark("birth_records")\n'
                '        for t_uid in _runtime_found:\n')
    replace('        for t_uid in set(node.input_tensors):\n'
            '            if (pending.get(t_uid, 0) <= 0\n',
            '        del _runtime_found\n        _runtime_phases.mark("input_drop")\n'
            '        for t_uid in set(node.input_tensors):\n'
            '            if (pending.get(t_uid, 0) <= 0\n')
    replace('        processed += 1\n',
            '        _runtime_phases.mark("finish")\n        processed += 1\n')
    replace('        if remaining[node_id] == 0:\n            _finish_node(node_id)\n',
            '        if remaining[node_id] == 0:\n            _finish_node(node_id)\n'
            '        _runtime_phases.mark(None)\n')
    generator.__dict__['_runtime_phases'] = phases
    install_generator_source(generator, source, '<runtime_mapping_phases>')


class IntegerProducts(ast.NodeTransformer):
    def __init__(self):
        self.replacements = 0

    def visit_Call(self, node):
        self.generic_visit(node)
        if not (isinstance(node.func, ast.Name) and node.func.id == 'eval'
                and len(node.args) == 1 and not node.keywords):
            return node
        join = node.args[0]
        if not (isinstance(join, ast.Call) and isinstance(join.func, ast.Attribute)
                and join.func.attr == 'join' and len(join.args) == 1
                and isinstance(join.func.value, ast.Constant)
                and join.func.value.value == '*'):
            return node
        mapper = join.args[0]
        if not (isinstance(mapper, ast.Call) and isinstance(mapper.func, ast.Name)
                and mapper.func.id == 'map' and len(mapper.args) == 2
                and isinstance(mapper.args[0], ast.Name) and mapper.args[0].id == 'str'):
            return node
        self.replacements += 1
        return ast.copy_location(ast.Call(func=ast.Name(id='_runtime_prod', ctx=ast.Load()),
                                         args=[mapper.args[1]], keywords=[]), node)


class SuppressedDebug(ast.NodeTransformer):
    def __init__(self):
        self.replacements = 0

    def visit_Expr(self, node):
        self.generic_visit(node)
        call = node.value
        if (isinstance(call, ast.Call) and isinstance(call.func, ast.Attribute)
                and isinstance(call.func.value, ast.Name)
                and call.func.value.id == 'logging' and call.func.attr == 'debug'):
            self.replacements += 1
            # INFO-only counterfactual: no argument rendering or logging calls.
            # A production implementation would retain dynamically enabled DEBUG.
            return ast.copy_location(ast.Pass(), node)
        return node


def replace_products(quiet_debug=False):
    """Rewrite dimension products; optionally remove INFO-suppressed DEBUG."""
    changed = {}
    for module in list(sys.modules.values()):
        if module is None or not getattr(module, '__name__', '').startswith('src.core_level.'):
            continue
        for owner in list(vars(module).values()):
            if not inspect.isclass(owner) or owner.__module__ != module.__name__:
                continue
            for name, descriptor in list(vars(owner).items()):
                function = descriptor.__func__ if isinstance(descriptor, (classmethod, staticmethod)) else descriptor
                if not inspect.isfunction(function) or function.__code__.co_freevars:
                    continue  # Don't lose zero-argument super()/other closures.
                try:
                    source = inspect.getsource(function)
                except (OSError, TypeError):
                    continue  # Generated dataclass methods have no source.
                tree = ast.parse(textwrap.dedent(source))
                transformer = IntegerProducts()
                tree = transformer.visit(tree)
                debug = SuppressedDebug()
                if quiet_debug:
                    tree = debug.visit(tree)
                if not transformer.replacements and not debug.replacements:
                    continue
                tree.body[0].decorator_list = []
                namespace = dict(function.__globals__, _runtime_prod=math.prod)
                exec(compile(ast.fix_missing_locations(tree), function.__code__.co_filename,
                             'exec'), namespace)
                replacement = namespace[function.__name__]
                if isinstance(descriptor, classmethod):
                    replacement = classmethod(replacement)
                elif isinstance(descriptor, staticmethod):
                    replacement = staticmethod(replacement)
                setattr(owner, name, replacement)
                changed[f'{owner.__name__}.{name}'] = {
                    'products': transformer.replacements, 'suppressed_debug': debug.replacements}
    if not changed:
        raise RuntimeError('No integer product anchors found')
    return changed


def incremental_registration(generator):
    from src.core_level.common.tensor import TensorRegistry
    created = []
    original_register = TensorRegistry.register.__func__

    @classmethod
    def register(cls, tensor):
        original_register(cls, tensor)
        created.append(tensor.uid)

    source = generator_source(generator)
    if 'with TensorRegistry.track_registrations() as registrations:' in source:
        return {'method': 'production operation-scoped registration capture',
                'prototype_not_applied': True}
    before = '        registry_before = set(TensorRegistry._registry.keys())\n'
    difference = '        for t_uid in set(TensorRegistry._registry.keys()) - registry_before:\n'
    if source.count(before) != 1 or source.count(difference) != 1:
        raise RuntimeError('Registry instrumentation anchors are not unique')
    source = source.replace(before, '        _runtime_created.clear()\n')
    source = source.replace(difference,
        '        for t_uid in {u for u in _runtime_created if u in TensorRegistry._registry}:\n')
    # Constructor code currently registers tensors but does not drop registry
    # entries. Filtering after the lifetime sweep matches surviving new names.
    # This assumption and rare recreation cases need broader production tests.
    TensorRegistry.register = register
    generator.__dict__['_runtime_created'] = created
    install_generator_source(generator, source, '<runtime_registry_probe>')
    return {'method': 'per-operation registration list, filtered after lifetime sweep',
            'assumption': 'no register/drop/re-register of preexisting names within a constructor'}


def snapshot_registration(generator):
    """Reconstruct old discovery in memory for small differential controls."""
    source = generator_source(generator)
    capture = ('        with TensorRegistry.track_registrations() as registrations:\n'
               '            layer = layer_class(**layer_params)\n'
               '            layer.log_stats()\n')
    loop = '        for t_uid in registrations.take_surviving():\n'
    if source.count(capture) != 1 or source.count(loop) != 1:
        raise RuntimeError('Snapshot-reference anchors are not unique')
    source = source.replace(capture,
        '        registry_before = set(TensorRegistry._registry.keys())\n'
        '        layer = layer_class(**layer_params)\n'
        '        layer.log_stats()\n')
    source = source.replace(loop,
        '        for t_uid in set(TensorRegistry._registry.keys()) - registry_before:\n')
    install_generator_source(generator, source, '<runtime_snapshot_reference>')
    return {'method': 'old two-snapshot discovery, diagnostic reference only'}


def profile_summary(profiler):
    stats = pstats.Stats(profiler)
    rows = []
    for (file, line, function), (primitive, calls, own, cumulative, callers) in stats.stats.items():
        relative = 'src/' + file.split('/src/', 1)[1] if '/src/' in file else file
        rows.append({'file': relative, 'line': line, 'function': function,
                     'primitive_calls': primitive, 'calls': calls,
                     'self_seconds': own, 'cumulative_seconds': cumulative})
    return {'total_calls': stats.total_calls, 'total_profiled_seconds': stats.total_tt,
            'functions': rows,
            'note': 'cProfile times include observer overhead; cumulative times overlap. '
                    'pstats merges equal filename/line/name keys: dynamic eval code objects '
                    'share <string>:1, so exported totals are not an exhaustive partition.'}


def main():
    from src import generate_traces as generator
    parser = argparse.ArgumentParser()
    for name in ('system_config', 'outdir', 'layers', 'iter', 'dtype', 'log', 'trace_storage'):
        parser.add_argument('--'+name, required=True)
    args = parser.parse_args()
    variant = os.environ.get('STAGE2_RUNTIME_VARIANT', 'baseline')
    if variant not in {'baseline', 'snapshot', 'registry', 'products', 'registry_products',
                       'registry_products_debug'}:
        parser.error('Unknown experimental variant')
    folder = Path(os.environ['STAGE2_PROFILE_DIR'])
    changes = {}
    if variant == 'snapshot':
        changes['snapshot'] = snapshot_registration(generator)
    if 'products' in variant:
        if variant.endswith('_debug') and args.log.lower() != 'info':
            parser.error('Suppressed-debug probe is restricted to INFO logging')
        changes['products'] = replace_products(quiet_debug=variant.endswith('_debug'))
    if 'registry' in variant:
        changes['registry'] = incremental_registration(generator)
    phases = None
    default_phases = '1' if variant == 'baseline' and os.environ.get('STAGE2_RUNTIME_CPROFILE') == '1' else '0'
    if os.environ.get('STAGE2_RUNTIME_PHASES', default_phases) == '1':
        if variant not in {'baseline', 'snapshot'}:
            parser.error('Phase timers require the unchanged baseline algorithm')
        phases = MappingPhases()
        instrument_phases(generator, phases)
    profiler = cProfile.Profile() if os.environ.get('STAGE2_RUNTIME_CPROFILE') == '1' else None
    metadata = {'variant': variant, 'changes': changes, 'cprofile': profiler is not None,
                'cpu_affinity': sorted(os.sched_getaffinity(0)),
                'scope': vars(args), 'production_sources_modified': False}
    (folder/'runtime_probe.json').write_text(json.dumps(metadata, indent=2)+'\n')
    started = time.perf_counter()
    if profiler:
        profiler.enable()
    try:
        generator.generate_traces(args)
    finally:
        if profiler:
            profiler.disable()
        metadata['generation_seconds'] = time.perf_counter()-started
        if phases:
            metadata['mapping_phases'] = dict(phases.totals)
            metadata['mapping_phases_by_kind'] = dict(phases.by_kind)
            metadata['registry_keys_copied'] = dict(phases.copied_keys)
            metadata['mapped_operations'] = phases.operations
        (folder/'runtime_probe.json').write_text(json.dumps(metadata, indent=2)+'\n')
        if profiler:
            profiler.dump_stats(folder/'runtime.pstats')
            (folder/'call_profile.json').write_text(json.dumps(profile_summary(profiler), indent=2)+'\n')


if __name__ == '__main__':
    main()
