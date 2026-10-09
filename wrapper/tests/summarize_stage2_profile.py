"""Summarize completed profile_stage2.py experiments without rerunning WG.

All comparisons require matching frozen source, system and Stage-1 inputs.
Python text-storage accounting is a payload model, never an RSS partition.
"""
import argparse
from collections import defaultdict
import csv
import hashlib
import heapq
import json
from pathlib import Path
import re
import shutil
import struct
import sys


def elapsed_seconds(value):
    result = 0.0
    for field in value.split(':'):
        result = result * 60 + float(field)
    return result


def read_time(path):
    result = {}
    for line in path.read_text().splitlines():
        if 'Elapsed (wall clock)' in line:
            result['wall_seconds'] = elapsed_seconds(line.rsplit(': ', 1)[1])
        elif 'Maximum resident set size' in line:
            result['peak_rss_kib'] = int(line.rsplit(': ', 1)[1])
        elif 'User time (seconds)' in line:
            result['user_seconds'] = float(line.rsplit(': ', 1)[1])
        elif 'System time (seconds)' in line:
            result['system_seconds'] = float(line.rsplit(': ', 1)[1])
        elif 'Exit status' in line:
            result['exit_code'] = int(line.rsplit(': ', 1)[1])
    return result


def list_allocation(count):
    # CPython 3.12 list_resize(), for repeated one-element append.
    capacity = 0
    while capacity < count:
        used = capacity + 1
        capacity = (used + (used >> 3) + 6) & ~3
    return sys.getsizeof([]) + capacity * struct.calcsize('P')


def text_payload(records):
    instructions = sum(record['lines'] for record in records.values())
    disk = sum(record['bytes'] for record in records.values())
    return {
        'instructions': instructions,
        'disk_bytes': disk,
        'ascii_strings_raw_bytes': disk + (sys.getsizeof('') - 1) * instructions,
        'core_list_allocation_bytes': sum(list_allocation(v['lines']) for v in records.values()),
        'model_python': sys.version,
        'note': 'ASCII lines without stored newline; CPython-3.12 append lists; excludes allocator rounding.'}


def sample_summary(path):
    layers = defaultdict(lambda: {
        'samples': 0, 'sampled_label_seconds': 0.0, 'max_rss_kib': 0,
        'max_hwm_kib': 0, 'max_live_checkpoint': 0})
    previous = None
    peak = None
    max_fds = max_threads = 0
    with path.open() as source:
        for row in csv.DictReader(source):
            seconds = float(row['seconds'])
            rss = int(row['rss_kib'])
            layer = layers[row['layer']]
            layer.setdefault('first_sample_seconds', seconds)
            layer['last_sample_seconds'] = seconds
            layer['samples'] += 1
            layer['max_rss_kib'] = max(layer['max_rss_kib'], rss)
            layer['max_hwm_kib'] = max(layer['max_hwm_kib'], int(row['hwm_kib']))
            layer['max_live_checkpoint'] = max(layer['max_live_checkpoint'], int(row['live_tensor_checkpoint']))
            if previous is not None:
                layers[previous['layer']]['sampled_label_seconds'] += seconds - float(previous['seconds'])
            if peak is None or rss > int(peak['rss_kib']):
                peak = row
            max_fds = max(max_fds, int(row['fd_count']))
            max_threads = max(max_threads, int(row['threads']))
            previous = row
    return {'layers': dict(layers), 'sampled_peak_context': peak,
            'max_file_descriptors': max_fds, 'max_threads': max_threads,
            'note': 'Label residence is sampled; interleaved layers have overlapping first/last spans. '
                    'Live counts are the latest 1000-operation checkpoint, not per-sample counts.'}


def checkpoints(path):
    result = {}
    for line in path.read_text().splitlines():
        if line.startswith('[mem] '):
            fields = dict(re.findall(r'(\w+)=([^ ]+)', line))
            result[fields['ops']] = fields
    return result


def allocator_snapshots(path):
    """Parse labelled CPython _debugmallocstats output, ignoring free-list rows."""
    result, current = [], None
    with path.open() as source:
        for line in source:
            if line.startswith('[allocator] '):
                label, _, uid = line.removeprefix('[allocator] ').strip().partition(' uid=')
                current = {'label': label, 'uid': uid, 'size_classes': []}
            elif line.startswith('[allocator-end] '):
                if current is None:
                    raise ValueError('Unmatched allocator snapshot end')
                result.append(current)
                current = None
            elif current is not None:
                row = re.fullmatch(r'\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s*', line)
                scalar = re.fullmatch(r'#\s+(.+?)\s*=\s*([\d,]+)\s*', line)
                arenas = re.match(r'\d+ arenas \* \d+ bytes/arena\s*=\s*([\d,]+)', line)
                unused = re.match(r'\d+ unused pools \* \d+ bytes\s*=\s*([\d,]+)', line)
                if row:
                    current['size_classes'].append(dict(zip(
                        ('index', 'block_bytes', 'pools', 'blocks_in_use', 'available_blocks'),
                        map(int, row.groups()))))
                elif scalar:
                    key = re.sub(r'[^a-z0-9]+', '_', scalar[1].lower()).strip('_')
                    current[key] = int(scalar[2].replace(',', ''))
                elif arenas:
                    current['arena_total_bytes'] = int(arenas[1].replace(',', ''))
                elif unused:
                    current['unused_pool_bytes'] = int(unused[1].replace(',', ''))
    if current is not None:
        raise ValueError('Incomplete allocator snapshot')
    return result


def operation_summary(path):
    """Bounded aggregation; do not retain one Python record per operation."""
    kinds = defaultdict(lambda: defaultdict(float))
    maxima, expensive = {}, []
    phases = ('wall_s', 'constructor_s', 'registry_before_s', 'lifetime_s',
              'registry_difference_s', 'birth_records_s', 'other_s')
    counts = ('registry_before_keys', 'registry_difference_keys', 'new_names')
    total = 0
    with path.open() as source:
        for row in csv.DictReader(source):
            total += 1
            kind = kinds[row['kind']]
            kind['operations'] += 1
            for field in phases:
                kind[field] += float(row[field])
            for field in counts:
                kind[field] += int(row[field])
            for field in ('live_tensors', 'birth_entries', 'dropped_entries', 'new_names'):
                if field not in maxima or int(row[field]) > int(maxima[field][field]):
                    maxima[field] = dict(row)
            item = (float(row['wall_s']), total, dict(row))
            if len(expensive) < 30:
                heapq.heappush(expensive, item)
            elif item[:2] > expensive[0][:2]:
                heapq.heapreplace(expensive, item)
    return {'operations': total, 'by_kind': dict(kinds), 'maxima': maxima,
            'most_expensive_operations': [row for _, _, row in sorted(expensive, reverse=True)]}


def stack_summary(path):
    records = json.loads(path.read_text())
    leaves, functions = defaultdict(int), defaultdict(int)
    for record in records:
        count, stack = record['count'], record['stack']
        if not stack:
            continue
        def relative(filename):
            return 'src/' + filename.split('/src/', 1)[1] if '/src/' in filename else filename
        filename, line, function = stack[0]
        leaves[f'{relative(filename)}:{line} {function}'] += count
        for key in {f'{relative(filename)} {function}' for filename, _, function in stack}:
            functions[key] += count
    def ranked(counter):
        return dict(sorted(counter.items(), key=lambda item: item[1], reverse=True)[:100])
    return {'samples': sum(record['count'] for record in records),
            'leaf_locations': ranked(leaves), 'inclusive_functions': ranked(functions),
            'note': 'Statistical wall-stack samples with GIL/sampling bias; inclusive functions overlap.'}


def warning_audit(case):
    pattern = re.compile(r'\b(?:warning|warn|error|canary|traceback|unsupported|nan|inf)\b'
                         r'|not recognized', re.I)
    counts, examples = {}, []
    for path in [case/'stage2.log', *sorted((case/'logs').rglob('*.log'))]:
        matched = 0
        with path.open(errors='replace') as source:
            for number, line in enumerate(source, 1):
                if pattern.search(line):
                    matched += 1
                    if len(examples) < 30:
                        examples.append({'file': str(path.relative_to(case)),
                                         'line': number, 'text': line.strip()[:500]})
        counts[str(path.relative_to(case))] = matched
    return {'matching_lines': sum(counts.values()), 'files_checked': len(counts),
            'by_file': counts, 'examples': examples}


def plot_native(campaign, output):
    """Five-second maximum buckets, plus kernel HWM; outside child timing."""
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt

    fig, axes = plt.subplots(1, 2, figsize=(12, 4.5), constrained_layout=True)
    for name, label, color in (
        ('memory_native', 'Retained instruction text', '#d97706'),
        ('stream_native', 'Buffered streaming', '#2563eb'),
    ):
        buckets = defaultdict(lambda: {'rss_kib': 0, 'hwm_kib': 0})
        with (campaign/name/'samples.csv').open() as source:
            for row in csv.DictReader(source):
                point = buckets[int(float(row['seconds']) // 5) * 5]
                for field in point:
                    point[field] = max(point[field], int(row[field]))
        times = sorted(buckets)
        minutes = [seconds/60 for seconds in times]
        rss = [buckets[seconds]['rss_kib']/2**20 for seconds in times]
        axes[0].plot(minutes, rss, label=label, color=color, linewidth=1.3)
        with (output/f'{name}_curve.csv').open('w', newline='') as target:
            writer = csv.writer(target)
            writer.writerow(['bucket_start_seconds', 'max_sampled_rss_kib', 'max_kernel_hwm_kib'])
            writer.writerows((second, *buckets[second].values()) for second in times)
        if name == 'stream_native':
            axes[1].plot(minutes, rss, label='RSS (5-s maxima)', color=color, linewidth=1.3)
            axes[1].plot(minutes, [buckets[t]['hwm_kib']/2**20 for t in times],
                         label='Kernel peak so far', color='#475569', linestyle='--', linewidth=1)
    for axis in axes:
        axis.set_xlabel('Minutes since child launch')
        axis.set_ylabel('GiB resident RAM')
        axis.set_ylim(bottom=0)
        axis.grid(alpha=.2)
        axis.legend(loc='upper left', fontsize=8)
    axes[0].set_title('Matched full-model native runs')
    axes[1].set_title('Streaming run: remaining growth and short peaks')
    fig.savefig(output/'native_memory_curves.svg')
    fig.savefig(output/'native_memory_curves.png', dpi=150)
    plt.close(fig)


def compare(reference, candidate, *, source_hash_pair=None):
    """Require identical sources, or an explicitly supplied old/new hash pair.

    A pair is for intentional production changes only. Callers must inspect the
    frozen source diff; inputs, configuration, outputs and checkpoints still
    undergo the same strict checks. There is no generic 'ignore source' flag.
    """
    left = json.loads((reference/'metadata.json').read_text())
    right = json.loads((candidate/'metadata.json').read_text())
    actual_sources = left['source_sha256'], right['source_sha256']
    if source_hash_pair is None:
        if actual_sources[0] != actual_sources[1]:
            raise ValueError(f'Mismatched source_sha256: {reference.name}, {candidate.name}')
    elif tuple(source_hash_pair) != actual_sources:
        raise ValueError('Explicit production source hash pair does not match frozen sources')
    for field in ('python', 'system', 'input_hashes', 'OMP_NUM_THREADS'):
        if left[field] != right[field]:
            raise ValueError(f'Mismatched {field}: {reference.name}, {candidate.name}')
    if ((reference/'source/configs/tiling.json').read_bytes()
            != (candidate/'source/configs/tiling.json').read_bytes()):
        raise ValueError('Mismatched frozen tiling configuration')
    for flag in ('--iter', '--layers', '--dtype', '--log'):
        if (left['command'][left['command'].index(flag) + 1]
                != right['command'][right['command'].index(flag) + 1]):
            raise ValueError(f'Mismatched command-line scope: {flag}')
    records = json.loads((reference/'trace_accounting.json').read_text())
    other = json.loads((candidate/'trace_accounting.json').read_text())
    if records != other:
        raise ValueError(f'Trace mismatch: {reference.name}, {candidate.name}')
    def stats(folder):
        return {path.name: hashlib.sha256(path.read_bytes()).hexdigest()
                for path in (folder/'logs/core_level').glob('node*.log')}
    stats_reference = stats(reference)
    if stats_reference != stats(candidate):
        raise ValueError('Per-node arithmetic/traffic statistics differ')
    if len(stats_reference) != left['system']['decode']['num_nodes']:
        raise ValueError('Incomplete per-node statistics')
    a, b = checkpoints(reference/'stage2.log'), checkpoints(candidate/'stage2.log')
    if a.keys() != b.keys():
        raise ValueError('Checkpoint counts differ')
    pairs = []
    for count in a:
        for field in ('layer', 'tensors', 'traces', 'exported'):
            if a[count][field] != b[count][field]:
                raise ValueError(f'Checkpoint {count}: mismatched {field}')
        pairs.append({'ops': int(count), 'layer': a[count]['layer'],
                      'instructions': int(a[count]['traces']), 'live_tensors': int(a[count]['tensors']),
                      'reference_rss_mib': float(a[count]['rss'].removesuffix('MB')),
                      'candidate_rss_mib': float(b[count]['rss'].removesuffix('MB'))})
    return {'byte_identical_trace_files': len(records),
            'byte_identical_node_statistics': len(stats_reference), 'matched_checkpoints': pairs}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--campaign', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True, help='New evidence directory')
    parser.add_argument('--plot', action='store_true', help='Write native RSS curves; requires matplotlib')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    result = {'cases': {}, 'comparisons': {}}
    for name in ('stream_native', 'memory_native', 'stream_diagnostic'):
        case = args.campaign/name
        summary = json.loads((case/'summary.json').read_text())
        summary['layer_transition_count'] = len(summary.pop('layer_transitions', []))
        timing = read_time(case/'stage2.time')
        if summary['exit_code'] or timing['exit_code']:
            raise ValueError(f'{name} did not complete successfully')
        metadata = json.loads((case/'metadata.json').read_text())
        records = json.loads((case/'trace_accounting.json').read_text())
        expected = metadata['system']['decode']['num_nodes']
        cores = metadata['system']['decode']['core_grid']
        expected_paths = {f'decode/node_{n}/decode0/core_{c}.csv'
                          for n in range(expected) for c in range(cores[0]*cores[1])}
        if set(records) != expected_paths:
            raise ValueError(f'{name}: incomplete output path set')
        sampled = sample_summary(case/'samples.csv')
        result['cases'][name] = {'summary': summary, 'gnu_time': timing,
                                'sampling': sampled,
                                'warning_audit': warning_audit(case),
                                'tiling_sha256': hashlib.sha256(
                                    (case/'source/configs/tiling.json').read_bytes()).hexdigest(),
                                'source_sha256': metadata['source_sha256']}
        for filename in ('metadata.json', 'stage2.time'):
            shutil.copyfile(case/filename, args.output/f'{name}_{filename}')
        with (args.output/f'{name}_layers.csv').open('w', newline='') as target:
            fields = ['layer', *next(iter(sampled['layers'].values())).keys()]
            writer = csv.DictWriter(target, fieldnames=fields)
            writer.writeheader()
            for layer, values in sampled['layers'].items():
                writer.writerow({'layer': layer, **values})
    reference = args.campaign/'stream_native'
    for name in ('memory_native', 'stream_diagnostic'):
        result['comparisons'][name] = compare(reference, args.campaign/name)
    records = json.loads((reference/'trace_accounting.json').read_text())
    shutil.copyfile(reference/'trace_accounting.json', args.output/'common_trace_inventory.json')
    result['retained_text_payload_model'] = text_payload(records)
    diagnostic = args.campaign/'stream_diagnostic'
    result['diagnostic_phase_totals'] = json.loads((diagnostic/'phase_totals.json').read_text())
    result['diagnostic_operations'] = operation_summary(diagnostic/'operations.csv')
    result['diagnostic_stacks'] = stack_summary(diagnostic/'stack_samples.json')
    result['diagnostic_allocator_snapshots'] = allocator_snapshots(diagnostic/'stage2.log')
    events = [json.loads(line) for line in (diagnostic/'diagnostic_events.jsonl').read_text().splitlines()]
    result['diagnostic_checkpoints'] = [event for event in events if event['event'] != 'new_hwm']
    for filename in ('diagnostic_driver.py', 'instrumented_generate_traces.py'):
        shutil.copyfile(diagnostic/filename, args.output/filename)
    model = args.campaign/'text_allocation_model.json'
    if model.is_file():
        result['rounded_text_allocation_model'] = json.loads(model.read_text())
        shutil.copyfile(model, args.output/model.name)
    for name, field in (('memory_saved_kib', 'peak_rss_kib'), ('runtime_saved_seconds', 'wall_seconds')):
        result[name] = (result['cases']['memory_native']['gnu_time'][field]
                        - result['cases']['stream_native']['gnu_time'][field])
    (args.output/'measurements.json').write_text(json.dumps(result, indent=2)+'\n')
    if args.plot:
        plot_native(args.campaign, args.output)
    print(json.dumps({key: result[key] for key in ('memory_saved_kib', 'runtime_saved_seconds')}, indent=2))


if __name__ == '__main__':
    main()
