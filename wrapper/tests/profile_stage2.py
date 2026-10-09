"""Isolated, externally sampled WSE Stage-2 runs (Linux + GNU time).

Never regenerate Stage 1 or replace retained wrapper outputs. Freeze Python
source and input metadata per experiment; symlink read-only Stage-1 trees.
Native generator runs have no tracing or allocation-profiler hooks.
"""
import argparse
from collections import Counter
import csv
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time


REPO = Path(__file__).resolve().parents[2]
SAVED = REPO / 'wrapper/run/deepseekv3_decode0_alltoall_bpp0/core_level/wse_wg'
WARNING_LINE = re.compile(r'\b(?:WARNING|WARN|ERROR|CANARY|Traceback|Unsupported)\b|not recognized', re.I)


def proc_values(path):
    values = {}
    for line in path.read_text().splitlines():
        key, separator, value = line.partition(':')
        fields = value.split()
        if separator and fields and fields[0].isdigit():
            values[key] = int(fields[0])
    return values


def source_digest(source):
    value = hashlib.sha256()
    for path in sorted(source.rglob('*.py')):
        value.update(str(path.relative_to(source)).encode() + b'\0' + path.read_bytes())
    return value.hexdigest()


class Progress:
    def __init__(self, log):
        self.stream = log.open(errors='replace')
        self.partial = ''
        self.layer = self.uid = ''
        self.phase = 'imports/setup'
        self.processed = self.traces = self.live_tensors = self.exported = 0
        self.warning_count = 0
        self.transitions = []

    def read(self, elapsed):
        text = self.partial + self.stream.read()
        lines = text.split('\n')
        self.partial = lines.pop()
        for line in lines:
            if line.startswith('Mapping '):
                uid = line.split()[2 if line.startswith('Mapping Barrier ') else 1]
                layer = uid.split('_')[0]
                if layer != self.layer:
                    self.transitions.append({'seconds':elapsed, 'layer':layer})
                    self.layer = layer
                self.uid, self.phase = uid, 'mapping'
            elif line.startswith('[mem] '):
                fields = dict(re.findall(r'(\w+)=([^ ]+)', line))
                self.processed = int(fields['ops'])
                self.traces = int(fields['traces'])
                self.live_tensors = int(fields['tensors'])
                self.exported = int(fields['exported'])
            elif line.startswith('Exported traces for node '):
                self.exported += 1
            if WARNING_LINE.search(line):
                self.warning_count += 1


def trace_files(case):
    final = case/'out/traces'
    roots = [final] if final.exists() else list((case/'out').glob('.traces-stage2-*'))
    return sorted(path for root in roots for path in root.rglob('core_*.csv'))


def account_output(case):
    records = {}
    for path in trace_files(case):
        digest = hashlib.sha256()
        count = size = 0
        with path.open('rb') as source:
            for block in iter(lambda:source.read(1024*1024), b''):
                digest.update(block)
                count += block.count(b'\n')
                size += len(block)
        records[str(path.relative_to(case/'out/traces'))] = {
            'sha256':digest.hexdigest(), 'lines':count, 'bytes':size}
    (case/'trace_accounting.json').write_text(json.dumps(records,indent=2)+'\n')
    return {'trace_files':len(records), 'trace_instructions':sum(v['lines'] for v in records.values()),
            'trace_bytes':sum(v['bytes'] for v in records.values())}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--inputs', type=Path, default=SAVED)
    parser.add_argument('--storage', choices=['stream','memory'], default='stream')
    parser.add_argument('--layers', default='all')
    parser.add_argument('--source', type=Path, default=REPO/'wse-workload-generator')
    parser.add_argument('--driver', type=Path, help='Optional diagnostic child, kept separate from native runs')
    parser.add_argument('--sample-seconds', type=float, default=0.5)
    args = parser.parse_args()
    if args.sample_seconds <= 0:
        parser.error('sample-seconds must be positive')
    case = args.output.resolve()
    case.mkdir(parents=True, exist_ok=False)
    snapshot = case/'source'
    snapshot.mkdir()
    shutil.copytree(args.source/'src', snapshot/'src',
                    ignore=shutil.ignore_patterns('__pycache__','tests'))
    shutil.copytree(args.source/'configs', snapshot/'configs')
    (case/'configs').symlink_to(snapshot/'configs', target_is_directory=True)
    (case/'logs/core_level').mkdir(parents=True)
    (case/'out').mkdir()
    for name in ('nodes','graph'):
        (case/'out'/name).symlink_to(args.inputs.resolve()/'out'/name, target_is_directory=True)
    shutil.copyfile(args.inputs/'in/system.json', case/'system.json')
    command = [sys.executable, '-u']
    driver = None
    if args.driver:
        driver = case/'diagnostic_driver.py'
        shutil.copyfile(args.driver.resolve(),driver)
    command += [str(driver)] if driver else ['-m', 'src.generate_traces']
    command += ['--system_config', str(case/'system.json'), '--outdir', str(case/'out'),
                '--layers', args.layers, '--iter', 'decode0', '--dtype', 'fp16',
                '--log', 'info', '--trace_storage', args.storage]
    input_hashes = {}
    for name in ('nodes/decode','graph'):
        for path in sorted((case/'out'/name).glob('node_*/decode0.csv')):
            input_hashes[str(path.relative_to(case/'out'))] = hashlib.sha256(path.read_bytes()).hexdigest()
    (case/'metadata.json').write_text(json.dumps({
        'started_utc':datetime.now(timezone.utc).isoformat(), 'command':command,
        'python':sys.version, 'source_sha256':source_digest(snapshot/'src'),
        'tiling_sha256':hashlib.sha256((snapshot/'configs/tiling.json').read_bytes()).hexdigest(),
        'system':json.loads((case/'system.json').read_text()), 'input_hashes':input_hashes,
        'initial_machine_memory_kib':proc_values(Path('/proc/meminfo')),
        'input_manifest':(json.loads((args.inputs/'out/.wrapper_generation_manifest.json').read_text())
                          if (args.inputs/'out/.wrapper_generation_manifest.json').is_file() else None),
        'driver_sha256':hashlib.sha256(driver.read_bytes()).hexdigest() if driver else None,
        'driver':str(args.driver) if args.driver else None, 'sample_seconds':args.sample_seconds,
        'OMP_NUM_THREADS':'1'},indent=2)+'\n')
    fields = ['seconds','pid','phase','layer','uid','processed_checkpoint','trace_checkpoint',
              'live_tensor_checkpoint','exported','rss_kib','hwm_kib','swap_kib','pss_kib',
              'private_dirty_kib','anonymous_kib','available_kib','cached_kib','machine_swap_kib',
              'utime_ticks','stime_ticks','read_bytes','write_bytes','wchar','threads','fd_count',
              'output_files','output_bytes','warning_count','processor']
    started = time.monotonic()
    pid = None
    last_status = last_disk = -100
    disk_files = disk_bytes = 0
    peak_rss = peak_hwm = peak_swap = 0
    minimum_available = 1<<60
    skipped_samples = Counter()
    log_path = case/'stage2.log'
    with log_path.open('w') as log, (case/'samples.csv').open('w', newline='') as sample:
        process = subprocess.Popen(['/usr/bin/time','-v','-o',str(case/'stage2.time'),*command],
            cwd=case, stdout=log, stderr=subprocess.STDOUT, start_new_session=True,
            env=dict(os.environ, PYTHONPATH=str(snapshot), PYTHONUNBUFFERED='1',
                     OMP_NUM_THREADS='1', MPLBACKEND='Agg', STAGE2_PROFILE_DIR=str(case)))
        progress = Progress(log_path)
        writer = csv.DictWriter(sample,fieldnames=fields)
        writer.writeheader()
        try:
            while process.poll() is None:
                elapsed = time.monotonic()-started
                progress.read(elapsed)
                try:
                    if pid is None:
                        children = Path(f'/proc/{process.pid}/task/{process.pid}/children').read_text().split()
                        if children:
                            pid = int(children[0])
                    if pid is not None:
                        proc = Path(f'/proc/{pid}')
                        status = proc_values(proc/'status')
                        smaps = proc_values(proc/'smaps_rollup')
                        io = proc_values(proc/'io')
                        stat = (proc/'stat').read_text().rpartition(') ')[2].split()
                        memory = proc_values(Path('/proc/meminfo'))
                        if elapsed-last_disk >= 30:
                            paths = trace_files(case)
                            disk_files = len(paths)
                            disk_bytes = sum(p.stat().st_size for p in paths)
                            last_disk = elapsed
                        row = dict(zip(fields,[round(elapsed,3),pid,progress.phase,progress.layer,
                            progress.uid,progress.processed,progress.traces,progress.live_tensors,
                            progress.exported,status.get('VmRSS',0),status.get('VmHWM',0),
                            status.get('VmSwap',0),smaps.get('Pss',0),smaps.get('Private_Dirty',0),
                            smaps.get('Anonymous',0),memory['MemAvailable'],memory['Cached'],
                            memory['SwapTotal']-memory['SwapFree'],int(stat[11]),int(stat[12]),
                            io.get('read_bytes',0),io.get('write_bytes',0),io.get('wchar',0),
                            status.get('Threads',0),len(list((proc/'fd').iterdir())),disk_files,
                            disk_bytes,progress.warning_count,int(stat[36])]))
                        writer.writerow(row)
                        sample.flush()
                        peak_rss = max(peak_rss,row['rss_kib'])
                        peak_hwm = max(peak_hwm,row['hwm_kib'])
                        peak_swap = max(peak_swap,row['swap_kib'])
                        minimum_available = min(minimum_available,row['available_kib'])
                        if elapsed-last_status >= 30:
                            temporary = case/'progress.json.tmp'
                            temporary.write_text(json.dumps(row,indent=2)+'\n')
                            temporary.replace(case/'progress.json')
                            print(f"[stage2] {args.storage}: {elapsed/60:.1f} min; {progress.layer} "
                                  f"ops~{progress.processed:,}; RSS {row['rss_kib']/2**20:.3f} GiB; "
                                  f"HWM {row['hwm_kib']/2**20:.3f} GiB; "
                                  f"output {disk_bytes/2**30:.3f} GiB; warnings {progress.warning_count}",
                                  flush=True)
                            last_status = elapsed
                except (FileNotFoundError, ProcessLookupError, PermissionError) as error:
                    # Linux can revoke access to /proc/<pid>/fd while the child
                    # exits, before GNU time itself has exited. Missing one
                    # sample must not terminate an otherwise successful run.
                    skipped_samples[type(error).__name__] += 1
                time.sleep(args.sample_seconds)
        finally:
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGTERM)
                process.wait()
            progress.read(time.monotonic()-started)
            progress.stream.close()
    wall = time.monotonic()-started
    summary = {'exit_code':process.returncode, 'wall_seconds_including_sampling_tail':wall,
               'max_sampled_rss_kib':peak_rss,'max_observed_hwm_kib':peak_hwm,
               'max_sampled_swap_kib':peak_swap,'min_machine_available_kib':minimum_available,
               'warning_count':progress.warning_count,'layer_transitions':progress.transitions,
               'skipped_proc_samples':dict(skipped_samples)}
    (case/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    if process.returncode == 0:
        post_started = time.monotonic()
        summary.update(account_output(case))
        system = json.loads((case/'system.json').read_text())['decode']
        expected_files = math.prod(system['node_grid'])*math.prod(system['core_grid'])
        summary['expected_trace_files'] = expected_files
        summary['output_complete'] = summary['trace_files'] == expected_files
        if not summary['output_complete']:
            summary['exit_code'] = 1
        summary['postflight_seconds'] = time.monotonic()-post_started
        (case/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    displayed = {key: value for key, value in summary.items() if key != 'layer_transitions'}
    displayed['layer_transition_count'] = len(summary['layer_transitions'])
    print(json.dumps(displayed,indent=2),flush=True)
    return summary['exit_code']


if __name__ == '__main__':
    raise SystemExit(main())
