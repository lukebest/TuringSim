"""Preserve and verify an isolated Stage-2 runtime campaign, without rerunning it.

Usage: python wrapper/tests/summarize_stage2_runtime.py CAMPAIGN OUTPUT
OUTPUT should be a new directory under the gitignored wrapper/profiling/ tree.
"""
import argparse
import json
from pathlib import Path
import shutil

from profile_stage2 import WARNING_LINE
from summarize_stage2_profile import compare, read_time, text_payload


CASES = (
    'native10_first', 'native10_last', 'native0', 'registry10', 'products10',
    'combined10', 'combined10_repeat', 'quiet_debug10', 'phases10',
    'cprofile10', 'cprofile0',
)


def summarize(campaign):
    results = {}
    for name in CASES:
        case = campaign/name
        metadata = json.loads((case/'metadata.json').read_text())
        sampled = json.loads((case/'summary.json').read_text())
        timing = read_time(case/'stage2.time')
        if timing['exit_code'] != 0 or sampled['exit_code'] != 0:
            raise ValueError(f'Failed case: {name}')
        files = [case/'stage2.log', *sorted((case/'logs').rglob('*.log'))]
        warning_counts = {}
        for path in files:
            with path.open(errors='replace') as source:
                warning_counts[str(path.relative_to(case))] = sum(
                    bool(WARNING_LINE.search(line)) for line in source)
        records = json.loads((case/'trace_accounting.json').read_text())
        row = dict(timing, output=text_payload(records),
                   trace_files=len(records), audited_log_files=len(files),
                   warning_counts=warning_counts,
                   sampled_swap_kib=sampled['max_sampled_swap_kib'],
                   source_sha256=metadata['source_sha256'],
                   tiling_sha256=metadata['tiling_sha256'])
        if name not in {'native10_first', 'native0'}:
            reference = 'native0' if name == 'cprofile0' else 'native10_first'
            row['equivalence'] = dict(reference=reference,
                                      **compare(campaign/reference, case))
        if (case/'runtime_probe.json').exists():
            row['probe'] = json.loads((case/'runtime_probe.json').read_text())
        if (case/'call_profile.json').exists():
            # Retain bounded call statistics; raw pstats is preserved separately.
            profile = json.loads((case/'call_profile.json').read_text())
            rows = profile['functions']
            row['top_cumulative_functions'] = sorted(
                rows, key=lambda item: item['cumulative_seconds'], reverse=True)[:40]
            row['top_self_functions'] = sorted(
                rows, key=lambda item: item['self_seconds'], reverse=True)[:40]
        results[name] = row
    return {
        'raw_campaign': str(campaign), 'production_sources_modified': False,
        'scope': 'Cached DSv3 bsz=8 decode0 Stage 1; 56 nodes, 2016 cores; '
                 'individual decode0/decode10 layer prefixes, alltoall, fp16, INFO, stream.',
        'timing_note': 'GNU time child wall/RSS; excludes setup/hash verification by launcher. '
                       'Sequential CPU-0-affined native comparisons. cProfile is diagnostic, '
                       'not an unbiased runtime or memory benchmark; cumulative times overlap.',
        'profile_note': 'pstats merges equal filename/line/name keys. Millions of dynamic '
                        'eval code objects share <string>:1; reported total calls/time are '
                        'not an exhaustive partition. Named hot-path/builtin call counts '
                        'and native counterfactual timings are the useful evidence.',
        'cases': results,
        'microbench': json.loads((campaign/'microbench.json').read_text()),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('campaign', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    result = summarize(args.campaign)
    args.output.mkdir(parents=True, exist_ok=False)
    for name in CASES:
        destination = args.output/name
        destination.mkdir()
        for filename in ('metadata.json', 'summary.json', 'stage2.time', 'samples.csv',
                         'runtime_probe.json', 'diagnostic_driver.py', 'runtime.pstats',
                         'call_profile.json'):
            source = args.campaign/name/filename
            if source.exists():
                shutil.copy2(source, destination/filename)
    for name in ('native10_first', 'native0'):
        shutil.copy2(args.campaign/name/'trace_accounting.json',
                     args.output/name/'trace_accounting.json')
    for filename in ('campaign.py', 'extra.py', 'microbench.py', 'microbench.json'):
        shutil.copy2(args.campaign/filename, args.output/filename)
    shutil.copy2(args.campaign/'native10_first/source/configs/tiling.json',
                 args.output/'tiling.json')
    (args.output/'measurements.json').write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps({name: {
        'wall_seconds': case['wall_seconds'], 'peak_gib': case['peak_rss_kib']/2**20,
        'warning_lines': sum(case['warning_counts'].values()),
        'audited_logs': case['audited_log_files'],
        'matching_traces': case.get('equivalence', {}).get('byte_identical_trace_files'),
    } for name, case in result['cases'].items()}, indent=2))


if __name__ == '__main__':
    main()
