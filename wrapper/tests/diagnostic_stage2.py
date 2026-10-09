"""Diagnostic-only Stage-2 driver. Compile hooks in memory; do not edit WG.

Use with profile_stage2.py --driver this_file. Timing/counters and selected
deep object walks add overhead; never present its RSS as a native benchmark.
All output semantics are checked against a separate native full run.
"""
import argparse
from collections import Counter, defaultdict
import csv
import ctypes
import functools
import gc
import inspect
import json
import os
from pathlib import Path
import sys
import threading
import time
import types

from src import generate_traces as generator
from src.core_level.common.tensor import TensorRegistry
from src.core_level.common.wafer import Core, MemoryBank, Wafer


def memory():
    result = {}
    for line in Path('/proc/self/status').read_text().splitlines():
        key, _, rest = line.partition(':')
        if key in {'VmRSS','VmHWM','VmSwap'}:
            result[key+'_kib'] = int(rest.split()[0])
    return result


class Profiler:
    def __init__(self, folder):
        self.folder = folder
        self.started = time.monotonic()
        self.events = (folder/'diagnostic_events.jsonl').open('w', buffering=1)
        self.operations = (folder/'operations.csv').open('w', newline='')
        self.operation_writer = csv.writer(self.operations)
        self.operation_writer.writerow(['uid','node','kind','wall_s','constructor_s','registry_before_s',
            'lifetime_s','registry_difference_s','birth_records_s','other_s','rss_kib',
            'registry_before_keys','registry_difference_keys','live_tensors','birth_entries',
            'dropped_entries','new_names'])
        self.totals = defaultdict(lambda:[0.0,0.0])
        self.by_kind = defaultdict(lambda:defaultdict(float))
        self.by_layer = defaultdict(lambda:defaultdict(float))
        self.names = Counter()
        self.snapshot_keys = Counter()
        self.operation_snapshot_keys = Counter()
        self.stage1_gates = 0
        self.discovery_algorithm = 'snapshot'
        self.methods = defaultdict(lambda:{'calls':0,'wall_s':0.0,'cpu_s':0.0,
            'net_new_registry_tensors':0,'max_rss_after_kib':0})
        self.phase = None
        self.uid = self.kind = ''
        self.op = defaultdict(float)
        self.hwm = 0
        self.history_capacities = None
        self.phase_peaks = defaultdict(int)
        self.deep_layers = set(os.environ.get(
            'STAGE2_PROFILE_DEEP_LAYERS','decode0,decode3,decode30,decode60,lm').split(','))
        self.stack_samples = Counter()
        self.stack_lock = threading.Lock()
        self.stop_sampling = threading.Event()
        self.main_ident = threading.get_ident()
        self.sample_thread = threading.Thread(target=self.sample_stacks,daemon=True)
        self.sample_thread.start()

    def sample_stacks(self):
        while not self.stop_sampling.wait(0.1):
            if self.phase is None:
                continue  # Exclude explicit deep-walk/cleanup observer work.
            frame = sys._current_frames().get(self.main_ident)
            chain = []
            while frame is not None:
                code = frame.f_code
                if '/src/' in code.co_filename or code.co_filename == '<diagnostic_generate_traces>':
                    chain.append((code.co_filename,frame.f_lineno,code.co_name))
                frame = frame.f_back
            if chain:
                with self.stack_lock:
                    self.stack_samples[tuple(chain)] += 1

    def event(self, event_name, **fields):
        self.events.write(json.dumps({'event':event_name,'seconds':time.monotonic()-self.started,
                                     **fields})+'\n')

    def allocator(self, label):
        dump = getattr(sys, '_debugmallocstats', None)
        self.event('allocator_stats', label=label, uid=self.uid,
                   available=dump is not None, **memory())
        if dump is not None:
            print('[allocator] '+label+' uid='+self.uid, flush=True)
            dump()  # CPython pool/arena accounting, captured in private stage2.log.
            print('[allocator-end] '+label, flush=True)

    def mark(self, phase, poll_memory=False):
        now, cpu = time.monotonic(), time.process_time()
        if self.phase is not None:
            wall, used_cpu = now-self.wall_start, cpu-self.cpu_start
            self.totals[self.phase][0] += wall
            self.totals[self.phase][1] += used_cpu
            self.op[self.phase] += wall
            self.by_kind[self.kind][self.phase] += wall
            self.by_layer[self.uid.split('_')[0]][self.phase] += wall
        if poll_memory:
            values = memory()
            ending = self.phase or 'setup'
            self.phase_peaks[ending] = max(self.phase_peaks[ending],values['VmRSS_kib'])
            if values['VmHWM_kib'] > self.hwm:
                self.hwm = values['VmHWM_kib']
                self.event('new_hwm', ending_phase=ending, uid=self.uid, **values)
        self.phase = phase
        if phase in {'registry_before', 'registry_difference'}:
            count = len(TensorRegistry._registry)
            self.snapshot_keys[phase] += count
            self.operation_snapshot_keys[phase] = count
        self.wall_start, self.cpu_start = time.monotonic(), time.process_time()

    def begin(self, uid, node, kind):
        self.uid, self.node, self.kind = uid, node, kind
        self.op = defaultdict(float)
        self.operation_snapshot_keys = Counter()
        self.birth_start = self.names['count']
        self.mark('cross_barrier')

    def begin_barrier(self, uid):
        self.uid, self.kind = uid, 'Stage1Barrier'
        self.op = defaultdict(float)
        self.stage1_gates += 1
        self.mark('stage1_barrier')

    def birth(self, uid):
        size = sys.getsizeof(uid)
        category = 'partial_sum' if '_partial_sum_' in uid else ('weight' if uid.endswith('_weight') else 'other')
        self.names['count'] += 1
        self.names['raw_bytes'] += size
        self.names['rounded_bytes'] += (size+15)//16*16 if size <= 512 else size
        self.names[category+'_count'] += 1
        self.names[category+'_raw_bytes'] += size

    def record(self, label, local):
        wafer = local.get('wafer')
        birth = local.get('birth_layer',{})
        emitted = 0
        trace_lists = 0
        retained_text = queued_ops = bank_debug_tiles = 0
        if wafer is not None:
            emitted = (wafer.trace_writer.emitted_count if wafer.trace_writer is not None else
                       sum(core.next_id for node in wafer.cores.values() for core in node.values()))
            trace_lists = sum(sys.getsizeof(core.traces) for node in wafer.cores.values() for core in node.values())
            retained_text = sum(len(core.traces) for node in wafer.cores.values() for core in node.values())
            queued_ops = sum(len(core.instruction_queue) for node in wafer.cores.values() for core in node.values())
            bank_debug_tiles = sum(len(bank.allocated_tiles) for node in wafer.banks.values() for bank in node.values())
        self.event(label, uid=local.get('uid',self.uid),processed=local.get('processed',0),
            **memory(), live_tensors=len(TensorRegistry._registry),
            registry_table_bytes=sys.getsizeof(TensorRegistry._registry),
            dropped_entries=len(TensorRegistry._dropped),dropped_table_bytes=sys.getsizeof(TensorRegistry._dropped),
            birth_entries=len(birth),birth_table_bytes=sys.getsizeof(birth),
            pending_entries=len(local.get('pending',{})),pending_table_bytes=sys.getsizeof(local.get('pending',{})),
            registry_before_table_bytes=sys.getsizeof(local.get('registry_before',set())),
            layer_remaining=local.get('layer_remaining',{}).get(local.get('lname',''),-1),
            exported=len(local.get('exported',())),instructions=emitted,
            trace_list_bytes=trace_lists,retained_trace_strings=retained_text,
            instruction_queue_entries=queued_ops,bank_debug_tiles=bank_debug_tiles,
            name_accounting=dict(self.names))

    def deep(self, label, local, setup=False):
        """Unique payload, not RSS. Exclude names/banks from live-frontier walk."""
        before = memory()
        started = time.monotonic()
        self.allocator(label)
        seen = set()
        counts, sizes = Counter(), Counter()
        def visit(value):
            if isinstance(value,(type,types.FunctionType,types.MethodType,types.ModuleType,Core,MemoryBank,Wafer)):
                return 0
            if not setup and isinstance(value,str):
                return 0
            identity = id(value)
            if identity in seen:
                return 0
            seen.add(identity)
            size = sys.getsizeof(value)
            name = type(value).__name__
            counts[name] += 1
            sizes[name] += size
            if isinstance(value,dict):
                for key,item in value.items():
                    if not setup and isinstance(key,str) and key in {'graph','wafer','graph_op','trace_writer'}:
                        continue
                    size += visit(key)+visit(item)
            elif isinstance(value,(list,tuple,set,frozenset)):
                size += sum(visit(item) for item in value)
            elif hasattr(value,'__dict__') and type(value).__module__.startswith(('src.','networkx.')):
                size += visit(value.__dict__)
            return size
        if setup:
            groups = {'graph':visit(local['graph'])}
            # Share one visited set: scheduler/attribute structures point back
            # into the source graph, which must not be charged twice.
            for key in ('layer_attrs', 'barrier_schedule', 'topo_queue', 'pending',
                        'layer_remaining', 'remaining', 'last_producing_uid', 'exported'):
                groups['setup_'+key+'_excluding_prior_groups'] = visit(local.get(key))
            category_counts = category_payload = None
        else:
            registry = TensorRegistry._registry
            # Count names separately elsewhere. Charge shared nonstring objects
            # once, to the first category encountered; total is order invariant.
            seen.add(id(registry))
            table_bytes = sys.getsizeof(registry)
            counts['dict'] += 1
            sizes['dict'] += table_bytes
            category_counts, category_payload = Counter(), Counter()
            for uid, tensor in registry.items():
                category = ('partial_sum' if '_partial_sum_' in uid else
                            'weight' if uid.endswith('_weight') else 'other')
                category_counts[category] += 1
                category_payload[category] += visit(tensor)
            groups = {'live_registry_nonstring':table_bytes + sum(category_payload.values())}
            layer = local.get('layer')
            groups['current_operation_excluding_registry_and_names'] = visit(layer) if layer else 0
        after = memory()
        observer_raised_hwm = after['VmHWM_kib'] > before['VmHWM_kib']
        self.hwm = max(self.hwm, after['VmHWM_kib'])
        self.event('deep_payload',label=label,uid=local.get('uid'),
                   live_tensors=len(TensorRegistry._registry),payload_bytes=groups,
                   live_category_counts=category_counts,live_category_payload_bytes=category_payload,
                   objects_by_type=dict(counts),bytes_by_type=dict(sizes),seen_objects=len(seen),
                   observer_seconds=time.monotonic()-started,observer_raised_hwm=observer_raised_hwm,
                   rss_before=before,rss_after=after)
        # Recursive visit owns a closure cycle: empty its large identity set
        # explicitly instead of retaining it until an unrelated cyclic GC.
        seen.clear()
        released = memory()
        self.hwm = max(self.hwm, released['VmHWM_kib'])
        self.event('deep_observer_released', label=label, **released)

    def constructed(self, local):
        lname = local['uid'].split('_')[0]
        if lname in self.deep_layers and local['layer_remaining'][lname] == 1:
            self.mark(None,True)
            self.record('before_layer_sweep',local)
            self.deep('before_layer_sweep',local)
            self.deep_layers.remove(lname)
            self.mark('stats')

    def end(self, local):
        self.mark(None,True)
        values = memory()
        birth = local['birth_layer']
        capacities = (sys.getsizeof(birth), sys.getsizeof(TensorRegistry._dropped))
        if capacities != self.history_capacities:
            self.event('history_capacity_change', uid=self.uid,
                birth_entries=len(birth), birth_table_bytes=capacities[0],
                dropped_entries=len(TensorRegistry._dropped), dropped_table_bytes=capacities[1],
                name_accounting=dict(self.names), **values)
            self.history_capacities = capacities
        measured = sum(self.op.values())
        core = ('constructor','registry_before','lifetime','registry_difference','birth_records')
        self.operation_writer.writerow([self.uid,self.node,self.kind,measured,
            *(self.op[name] for name in core),measured-sum(self.op[name] for name in core),
            values['VmRSS_kib'],self.operation_snapshot_keys['registry_before'],
            self.operation_snapshot_keys['registry_difference'],
            len(TensorRegistry._registry),len(birth),len(TensorRegistry._dropped),
            self.names['count']-self.birth_start])
        if local['processed'] % 1000 == 0:
            self.record('checkpoint',local)
            self.operations.flush()
            self.save()
        if local['layer_remaining'][local['lname']] == 0:
            self.record('layer_complete',local)

    def save(self):
        (self.folder/'phase_totals.json').write_text(json.dumps({
            'phase_wall_cpu_seconds':dict(self.totals),'by_kind':dict(self.by_kind),
            'by_layer':dict(self.by_layer),'phase_sampled_peak_rss_kib':dict(self.phase_peaks),
            'constructor_methods':dict(self.methods),
            'stage1_gate_count':self.stage1_gates,
            'registry_keys_copied_to_snapshot_sets':dict(self.snapshot_keys),
            'discovery_algorithm':self.discovery_algorithm,
            'name_accounting':dict(self.names)},indent=2)+'\n')
        with self.stack_lock:
            samples = self.stack_samples.most_common()
        (self.folder/'stack_samples.json').write_text(json.dumps([
            {'count':count,'stack':stack} for stack,count in samples],indent=2)+'\n')

    def close(self):
        self.stop_sampling.set()
        self.sample_thread.join(timeout=2)
        self.save()
        self.operations.close()
        self.events.close()


def instrument(profiler):
    def timed_method(original,key):
        @functools.wraps(original)
        def timed(*args,**kwargs):
            started,cpu = time.monotonic(),time.process_time()
            before = len(TensorRegistry._registry)
            try:
                return original(*args,**kwargs)
            finally:
                record = profiler.methods[key]
                record['calls'] += 1
                record['wall_s'] += time.monotonic()-started
                record['cpu_s'] += time.process_time()-cpu
                record['net_new_registry_tensors'] += len(TensorRegistry._registry)-before
                record['max_rss_after_kib'] = max(record['max_rss_after_kib'],memory()['VmRSS_kib'])
        return timed
    for name in ('LinearLayer','GroupedLinearLayer','MLALayer','AllreduceLayer',
                 'AddLayer','UnicastLayer','MulticastLayer','AlltoAllv','Sum',
                 'View','Split','Transpose','Concat','Slice'):
        cls = getattr(generator,name)
        for method in ('autotile','create_tiles','create_ops','map_ops','remap','_remap','_remap_merge','_remap_split'):
            if hasattr(cls,method):
                setattr(cls,method,timed_method(getattr(cls,method),name+'.'+method))
    source = inspect.getsource(generator._generate_traces)
    def replace(old,new):
        nonlocal source
        if source.count(old) != 1:
            raise RuntimeError('Stage-2 instrumentation anchor is not unique: '+old[:80])
        source = source.replace(old,new)
    replace('    processed = 0\n',
            '    processed = 0\n    _stage2_prof.record("mapping_ready", locals())\n'
            '    _stage2_prof.deep("mapping_ready", locals(), setup=True)\n')
    replace('            print(f"Mapping Barrier {node.uid} group={node.group} "\n',
            '            _stage2_prof.begin_barrier(node.uid)\n'
            '            print(f"Mapping Barrier {node.uid} group={node.group} "\n')
    replace('                    _finish_node(node_id)\n            continue\n',
            '                    _finish_node(node_id)\n'
            '            _stage2_prof.mark(None, True)\n            continue\n')
    replace('        # Insert cross-layer barrier before instruction-producing layers\n',
            '        _stage2_prof.begin(uid, node_id, layer_class.__name__)\n'
            '        # Insert cross-layer barrier before instruction-producing layers\n')
    incremental = 'with TensorRegistry.track_registrations() as registrations:' in source
    if incremental:
        profiler.discovery_algorithm = 'incremental'
        replace('        with TensorRegistry.track_registrations() as registrations:\n'
                '            layer = layer_class(**layer_params)\n'
                '            layer.log_stats()\n',
                '        _stage2_prof.mark("constructor", True)\n'
                '        with TensorRegistry.track_registrations() as registrations:\n'
                '            layer = layer_class(**layer_params)\n'
                '            _stage2_prof.mark("stats", True)\n'
                '            _stage2_prof.constructed(locals())\n'
                '            layer.log_stats()\n        _stage2_prof.mark("lifetime")\n')
        discovery = '        for t_uid in registrations.take_surviving():\n'
        expression = 'registrations.take_surviving()'
        phase = 'new_name_filter'
    else:
        replace('        registry_before = set(TensorRegistry._registry.keys())\n',
                '        _stage2_prof.mark("registry_before", True)\n'
                '        registry_before = set(TensorRegistry._registry.keys())\n')
        replace('        layer = layer_class(**layer_params)\n        layer.log_stats()\n',
                '        _stage2_prof.mark("constructor", True)\n'
                '        layer = layer_class(**layer_params)\n'
                '        _stage2_prof.mark("stats", True)\n'
                '        _stage2_prof.constructed(locals())\n'
                '        layer.log_stats()\n        _stage2_prof.mark("lifetime")\n')
        discovery = '        for t_uid in set(TensorRegistry._registry.keys()) - registry_before:\n'
        expression = 'set(TensorRegistry._registry.keys()) - registry_before'
        phase = 'registry_difference'
    replace(discovery +
            '            birth_layer[t_uid] = lname\n',
            f'        _stage2_prof.mark("{phase}", True)\n'
            f'        _stage2_new_tensors = {expression}\n'
            '        _stage2_prof.mark("birth_records", True)\n'
            '        for t_uid in _stage2_new_tensors:\n'
            '            if t_uid not in birth_layer:\n                _stage2_prof.birth(t_uid)\n'
            '            birth_layer[t_uid] = lname\n')
    replace('        for t_uid in set(node.input_tensors):\n'
            '            if (pending.get(t_uid, 0) <= 0\n',
            '        del _stage2_new_tensors\n'
            '        _stage2_prof.mark("input_drop", True)\n'
            '        for t_uid in set(node.input_tensors):\n'
            '            if (pending.get(t_uid, 0) <= 0\n')
    replace('        processed += 1\n','        _stage2_prof.mark("finish")\n        processed += 1\n')
    replace('        if remaining[node_id] == 0:\n            _finish_node(node_id)\n',
            '        if remaining[node_id] == 0:\n            _finish_node(node_id)\n'
            '        _stage2_prof.end(locals())\n')
    replace('    TensorRegistry.reset()\n',
            '    _stage2_prof.record("before_registry_reset", locals())\n'
            '    TensorRegistry.reset()\n    _stage2_prof.record("after_registry_reset", locals())\n')
    generator.__dict__['_stage2_prof'] = profiler
    (profiler.folder/'instrumented_generate_traces.py').write_text(source)
    exec(compile(source,'<diagnostic_generate_traces>','exec'),generator.__dict__)


def main():
    parser = argparse.ArgumentParser()
    for name in ('system_config','outdir','layers','iter','dtype','log','trace_storage'):
        parser.add_argument('--'+name,required=True)
    args = parser.parse_args()
    profiler = Profiler(Path(os.environ['STAGE2_PROFILE_DIR']))
    instrument(profiler)
    try:
        generator.generate_traces(args)
        profiler.record('after_generator_return',{})
        profiler.allocator('after_generator_return')
        gc.collect()
        profiler.record('after_gc',{})
        profiler.allocator('after_gc')
        try:
            trim = ctypes.CDLL(None).malloc_trim
            trim.argtypes = [ctypes.c_size_t]
            trim.restype = ctypes.c_int
            trimmed = trim(0)
            profiler.event('malloc_trim',result=trimmed,**memory())
            profiler.allocator('after_malloc_trim')
        except AttributeError:
            pass
        from src.core_level.common import graph as graph_module
        graph_module.graph = None
        gc.collect()
        if 'trim' in locals():
            trim(0)
        profiler.record('after_graph_release',{})
        profiler.allocator('after_graph_release')
    finally:
        profiler.close()


if __name__ == '__main__':
    main()
