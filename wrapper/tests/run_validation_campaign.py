"""Opt-in, serial, resumable Linux integration validation campaign.

Default: small parameter sweeps, interactions, node checks, four full regressions.
No runs start on import or under pytest. See wrapper/README.md for launch/resume.
"""
import argparse
from contextlib import contextmanager
from datetime import datetime
import fcntl
import hashlib
import importlib.metadata
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time
import traceback
from zoneinfo import ZoneInfo

from profile_run import Profiler, install_hooks, machine_memory, timed_popen_class
from report_profile import render, warning_summary
from validate_core_mapping import wrapper_module
from validation_matrix import cases, config_text

HERE = Path(__file__).resolve().parent
WRAPPER, REPO = HERE.parent, HERE.parent.parent
PROFILING = WRAPPER / 'profiling'
CONFIG = REPO / 'noc-simulator/config.txt'
GIB = 1024 ** 3
FAILED = {'FAIL', 'BLOCKED', 'INTERRUPTED', 'RESOURCE_LIMIT'}


def now():
    return datetime.now(ZoneInfo('Europe/Zurich')).isoformat(timespec='seconds')


def interrupt_signal(*_):
    raise KeyboardInterrupt


def save(path, document):
    temporary = path.with_name(path.name + '.tmp')
    with temporary.open('w') as stream:
        json.dump(document, stream, indent=2, allow_nan=False)
        stream.write('\n')
        stream.flush()
        os.fsync(stream.fileno())
    temporary.replace(path)


def fingerprints():
    roots = [WRAPPER, REPO / 'integration/core_level', REPO / 'integration/node_level',
             REPO / 'wse-workload-generator/src', REPO / 'wse-workload-generator/configs',
             REPO / 'noc-simulator/src', REPO / 'noc-simulator/include']
    files = {REPO / 'noc-simulator/CMakeLists.txt', WRAPPER / 'config.toml'}
    for root in roots:
        # Do not recursively traverse the potentially enormous run/profiling trees.
        if root == WRAPPER:
            files.update(WRAPPER.glob('*.py'))
            files.update(HERE.glob('*.py'))
        else:
            files.update(path for path in root.rglob('*') if path.suffix in {'.py', '.json', '.cpp', '.h'}
                         and 'fixtures' not in path.parts and '__pycache__' not in path.parts)
    simulator = wrapper_module()._find_simulator_executable()
    if simulator:
        files.add(simulator)
    result = {}
    for path in sorted(files):
        result[str(path.relative_to(REPO))] = hashlib.sha256(path.read_bytes()).hexdigest()
    packages = {}
    for name in ('numpy', 'pandas', 'torch', 'networkx', 'pytest'):
        try:
            packages[name] = importlib.metadata.version(name)
        except importlib.metadata.PackageNotFoundError:
            packages[name] = None
    return {'python': sys.version, 'executable': sys.executable, 'packages': packages, 'files': result}


def select_cases(suite, only=None, *, case_factory=None):
    matrix = (case_factory or cases)()
    if only:
        requested = set(only.split(','))
        known = {case['id'] for case in matrix}
        if requested - known:
            raise ValueError(f'unknown case IDs: {sorted(requested - known)}')
        # A selected full case always brings its small prerequisites.
        while True:
            extra = {item for case in matrix if case['id'] in requested for item in case['requires']}
            if extra <= requested:
                break
            requested |= extra
        matrix = [case for case in matrix if case['id'] in requested]
    elif suite == 'small':
        matrix = [case for case in matrix if case['group'] != 'full']
    elif suite == 'smoke':
        matrix = [case for case in matrix if case['id'] in {'baseline', 'fp8', 'bpp_4096', 'node_baseline'}]
    return matrix


def report(root, state):
    save(root / 'campaign.json', state)
    lines = ['# Integration validation campaign', '',
             f"Status: **{state['status']}**. Updated: {now()}.", '',
             'PASS requires wrapper completion and the applicable independent audits. '
             'BLOCKED is not a pass. Failed attempts and partial outputs are retained.', '',
             '| Case | Group | Status | Attempts | Latest run |',
             '|---|---|---|---:|---|']
    for case in state['cases']:
        attempts = case['attempts']
        path = attempts[-1]['run_dir'] if attempts else ''
        lines.append(f"| {case['id']} | {case['group']} | {case['status']} | {len(attempts)} | {path} |")
    (root / 'summary.md').write_text('\n'.join(lines) + '\n')
    import csv
    with (root / 'stages.csv').open('w', newline='') as stream:
        writer = csv.writer(stream)
        writer.writerow(['case', 'attempt', 'case_status', 'stage', 'stage_status', 'wall_s',
                         'sampled_tree_peak_gib', 'max_child_peak_gib', 'min_available_gib'])
        for case in state['cases']:
            for attempt in case['attempts']:
                resource = Path(attempt['evidence']) / 'monitor/stage_resources.json'
                if not resource.exists():
                    continue
                data = json.loads(resource.read_text())
                for stage in data['stages']:
                    peaks = [child['max_rss_kib'] for child in data['children']
                             if child.get('stage') == stage['name'] and 'max_rss_kib' in child]
                    writer.writerow([case['id'], attempt['number'], attempt['status'], stage['name'],
                                     stage['status'], stage['duration_s'],
                                     stage['peak_tree_rss_kib'] / 1024 ** 2,
                                     max(peaks) / 1024 ** 2 if peaks else '',
                                     stage['min_available_kib'] / 1024 ** 2])


@contextmanager
def campaign_lock(path):
    with path.open('a+') as stream:
        try:
            fcntl.flock(stream.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise RuntimeError('another validation campaign/worker holds the global lock') from None
        yield stream.fileno()


def known_config_restore(root, state):
    """Restore only an exact campaign-owned temporary config after a hard stop."""
    original = (root / 'original_noc_config.txt').read_bytes()
    current = CONFIG.read_bytes()
    if current == original:
        return
    for case in state['cases']:
        for attempt in case['attempts']:
            candidate = Path(attempt['run_dir']) / case['parameters']['level'] / 'noc_sim/in/config.txt'
            if candidate.is_file() and candidate.read_bytes() == current:
                CONFIG.write_bytes(original)
                print('[campaign] restored an exact campaign-owned NoC config after interruption', flush=True)
                return
    raise RuntimeError('NoC config differs from the saved original and is not a known campaign config; '
                       'refusing to overwrite it. Inspect config.txt before resuming.')


def group_running(pgid):
    for path in Path('/proc').glob('[0-9]*/stat'):
        try:
            fields = path.read_text().rsplit(')', 1)[1].split()
            if int(fields[2]) == pgid and fields[0] != 'Z':
                return True
        except (OSError, ValueError, IndexError):
            continue
    return False


def stop_process(process):
    # Signal the whole tree, including GNU time, WG and simulator, not just Python.
    for sig, seconds in ((signal.SIGINT, 20), (signal.SIGTERM, 10), (signal.SIGKILL, 5)):
        if not group_running(process.pid):
            break
        try:
            os.killpg(process.pid, sig)
        except ProcessLookupError:
            break
        deadline = time.monotonic() + seconds
        while group_running(process.pid) and time.monotonic() < deadline:
            process.poll()
            time.sleep(.2)
    process.wait(timeout=5)
    if group_running(process.pid):
        raise RuntimeError('worker process group is still active; refusing to start another run')


def wait_worker(process, evidence, limits):
    started, progress = time.monotonic(), 0
    low_memory = 0
    try:
        while process.poll() is None:
            time.sleep(1)
            if process.poll() is not None:
                break
            memory = machine_memory()['MemAvailable'] / 1024 ** 2
            low_memory = low_memory + 1 if memory < limits['emergency_ram_gib'] else 0
            disk = shutil.disk_usage(WRAPPER).free / GIB
            if low_memory >= 5 or disk < limits['emergency_disk_gib']:
                stop_process(process)
                return 'RESOURCE_LIMIT', f'available RAM={memory:.2f} GiB, disk={disk:.2f} GiB'
            if time.monotonic() - started > limits['case_hours'] * 3600:
                stop_process(process)
                return 'FAIL', 'case wall-time limit exceeded'
            if time.monotonic() >= progress:
                resource = evidence / 'monitor/stage_resources.json'
                data = json.loads(resource.read_text()) if resource.exists() else {}
                print(f"[campaign] active={data.get('active_stage', 'starting')} "
                      f"elapsed={(time.monotonic()-started)/60:.1f} min, "
                      f"available RAM={memory:.1f} GiB, disk={disk:.1f} GiB", flush=True)
                progress = time.monotonic() + 60
        # A killed wrapper must not leave a live simulator before the next case.
        if group_running(process.pid):
            stop_process(process)
        return None, None
    except BaseException:
        stop_process(process)
        raise


def manifest_checks(module, plan):
    module._validate_generation_manifest(plan)
    for key in ('bsz', 'prefill_len', 'dtype'):
        changed = dict(plan)
        changed[key] = ('fp8' if plan['dtype'] == 'fp16' else 'fp16') if key == 'dtype' else plan[key] + 1
        try:
            module._validate_generation_manifest(changed)
        except module.StageError:
            continue
        raise ValueError(f'stale generation unexpectedly accepted after changing {key}')
    module._validate_generation_manifest({**plan, 'bpp': plan['bpp'] + 1})
    return {'status': 'PASS', 'checked': ['matching', 'batch', 'context', 'dtype', 'bpp_reuse']}


def worker(request_path):
    """One isolated process per case: profiler hooks and allocators cannot leak."""
    from campaign_audit import run_audits, trace_accounting
    request = json.loads(request_path.read_text())
    evidence, config = Path(request['evidence']), Path(request['config'])
    module = wrapper_module()
    plan = module.load_and_validate(config)
    initial = CONFIG.read_bytes()
    profiler = Profiler(evidence / 'monitor', 1.0)
    original_popen, original_argv = subprocess.Popen, sys.argv
    previous_signal = signal.signal(signal.SIGTERM, interrupt_signal)
    result = {'status': 'FAIL', 'started': now()}
    blocked = []
    expected = None

    def measured(label, callback):
        profiler.begin(label)
        try:
            value = callback()
        except BaseException:
            profiler.end('failed')
            raise
        profiler.end()
        return value

    install_hooks(module, profiler)
    original_adapt = module.stage_adapt

    def guarded_adapt(p):
        nonlocal expected
        if p['level'] == 'core_level' and p['bpp']:
            expected = measured('packetization_preflight', lambda: trace_accounting(p))
            limits = request['limits']
            if (expected['trace_bytes'] > limits['packetized_trace_gib'] * GIB or
                    expected['packets'] > limits['packetized_packets']):
                blocked.append('positive-bpp legacy adapter exceeds campaign input/packet budget; '
                               f"{expected['trace_bytes']/GIB:.3f} trace GiB, {expected['packets']} packets")
                raise module.StageError(blocked[0])
        return original_adapt(p)

    module.stage_adapt = guarded_adapt
    try:
        subprocess.Popen = timed_popen_class(profiler, original_popen)
        sys.argv = [str(WRAPPER / 'run.py'), '--config', str(config)]
        code = module.main()
        if code:
            result.update(status='BLOCKED' if blocked else 'FAIL', wrapper_exit_code=code,
                          error=blocked[0] if blocked else f'wrapper exited {code}; inspect wrapper.log')
        else:
            with module._tee_console(evidence / 'audit.log'):
                stats = measured('independent_audits', lambda: run_audits(plan, evidence, expected))
                reuse = measured('manifest_checks', lambda: manifest_checks(module, plan))
            counts, examples = warning_summary(plan['level_dir'])
            # Keep ordinary warnings for review, but never certify skipped work.
            fatal = re.compile(r'Operation .*not recognized|CANARY|Traceback|unsupported operation', re.I)
            for log in (plan['results_dir'] / 'logs').glob('*.log'):
                with log.open(errors='replace') as stream:
                    if any(fatal.search(line) for line in stream):
                        raise ValueError(f'fatal operation/tensor warning in {log}')
            result.update(status='PASS', wrapper_exit_code=0, statistics=stats,
                          manifest_checks=reuse, warnings=dict(counts), warning_examples=examples)
    except KeyboardInterrupt:
        result.update(status='INTERRUPTED', error='worker interrupted')
    except Exception:
        result['error'] = traceback.format_exc()
        traceback.print_exc()
    finally:
        subprocess.Popen, sys.argv = original_popen, original_argv
        signal.signal(signal.SIGTERM, previous_signal)
        if CONFIG.read_bytes() != initial:
            result.update(status='FAIL', error='NoC configuration was not restored')
        result['finished'] = now()
        profiler.close(0 if result['status'] == 'PASS' else 1)
        counts, examples = warning_summary(plan['level_dir'])
        result.setdefault('warnings', dict(counts))
        result.setdefault('warning_examples', examples)
        data = json.loads((evidence / 'monitor/stage_resources.json').read_text())
        (evidence / 'resources.md').write_text(render(data, counts, examples).replace(
            '# Fresh full-model resource summary', '# Validation resource summary'))
        # Publish PASS last, after every required evidence file is complete.
        save(evidence / 'result.json', result)
    print(f"[case] {result['status']}: {config}", flush=True)
    return 0 if result['status'] == 'PASS' else 1


def prerequisites(root):
    tests = [HERE / name for name in ('test_generation_manifest.py', 'test_level_output_isolation.py',
             'test_numeric_core_dag.py', 'test_streaming_validation.py', 'test_mapping_comparison_audit.py',
             'test_validation_campaign.py', 'test_outstanding_validation.py',
             'test_remaining_validation.py')]
    tests += [REPO / 'wse-workload-generator/src/core_level/tests' / name for name in (
        'test_add.py', 'test_allreduce_chunks.py', 'test_empty_ranks.py', 'test_stage2_semantics.py')]
    with (root / 'prerequisites.log').open('a') as log:
        log.write(f'\n=== Prerequisite attempt {now()} ===\n')
        log.flush()
        return subprocess.run([sys.executable, '-m', 'pytest', '-q', *map(str, tests)],
                              cwd=REPO, stdout=log, stderr=subprocess.STDOUT).returncode


def execute_campaign(root, state, lock_fd, retry_failed):
    if fingerprints() != state['fingerprints']:
        raise RuntimeError('code/config/Python/simulator changed since campaign creation; '
                           'start a new campaign rather than mixing versions')
    for case in state['cases']:
        if case['attempts']:
            last = case['attempts'][-1]
            if last.get('pid') and group_running(last['pid']):
                raise RuntimeError(f"prior worker process group {last['pid']} is still active; "
                                   'stop/wait for it before resuming; no new runs started')
            # The launcher may have died after a detached worker finished.
            # Honour a fully published result instead of repeating completed work.
            result_path = Path(last['evidence']) / 'result.json'
            if case['status'] in {'RUNNING', 'INTERRUPTED'} and result_path.is_file():
                result = json.loads(result_path.read_text())
                last.update(result)
                case['status'] = result['status']
        if case['status'] == 'RUNNING':
            case['status'] = 'INTERRUPTED'
            case['attempts'][-1]['status'] = 'INTERRUPTED'
        if case['status'] in {'INTERRUPTED', 'RESOURCE_LIMIT'} or (retry_failed and case['status'] in FAILED):
            case['status'] = 'PENDING'
    known_config_restore(root, state)
    state['status'] = 'RUNNING'
    report(root, state)
    if state.get('prerequisites') != 'PASS':
        print(f'[campaign] prerequisite tests; log: {root / "prerequisites.log"}', flush=True)
        state['prerequisites'] = 'PASS' if prerequisites(root) == 0 else 'FAIL'
        report(root, state)
        if state['prerequisites'] != 'PASS':
            state['status'] = 'PREREQUISITES_FAILED'
            report(root, state)
            return 1
    limits = state['limits']
    for index, case in enumerate(state['cases']):
        if case['status'] != 'PENDING':
            continue
        if fingerprints() != state['fingerprints']:
            raise RuntimeError('source changed during campaign; no further cases will run')
        statuses = {row['id']: row['status'] for row in state['cases']}
        missing = [name for name in case['requires'] if statuses.get(name) != 'PASS']
        if missing:
            case.update(status='BLOCKED', reason=f'prerequisites did not pass: {missing}')
            report(root, state)
            continue
        full = case['group'] == 'full'
        available = machine_memory()['MemAvailable'] / 1024 ** 2
        disk = shutil.disk_usage(WRAPPER).free / GIB
        if available < (20 if full else 8) or disk < (90 if full else 15):
            state.update(status='PAUSED_RESOURCES', reason=f'RAM {available:.1f} GiB, disk {disk:.1f} GiB')
            report(root, state)
            print(f"[campaign] paused: {state['reason']}; free resources, then --resume {root.name}", flush=True)
            return 75
        number = len(case['attempts']) + 1
        name = f"{root.name}__{case['id']}__a{number:02d}"
        run_dir = WRAPPER / 'run' / name
        run_dir.mkdir(parents=True, exist_ok=False)
        evidence = run_dir / case['parameters']['level'] / 'validation'
        evidence.mkdir(parents=True)
        config = run_dir / 'config.toml'
        config.write_text(config_text(name, case['parameters']))
        wrapper_module().load_and_validate(config)
        request = {'config': str(config), 'evidence': str(evidence), 'limits': limits}
        save(evidence / 'request.json', request)
        attempt = dict(number=number, run_dir=str(run_dir), evidence=str(evidence), status='RUNNING', started=now())
        case['attempts'].append(attempt)
        case['status'] = 'RUNNING'
        report(root, state)
        print(f"[campaign] {index+1}/{len(state['cases'])}: {case['id']}; {run_dir}", flush=True)
        process = None
        try:
            with (evidence / 'console.log').open('w') as log:
                process = subprocess.Popen([sys.executable, '-u', str(Path(__file__).resolve()),
                    '_worker', str(evidence / 'request.json')], cwd=REPO, stdout=log,
                    stderr=subprocess.STDOUT, start_new_session=True, pass_fds=(lock_fd,),
                    env={**os.environ, 'PYTHONUNBUFFERED': '1'})
                attempt['pid'] = process.pid
                report(root, state)
                override, reason = wait_worker(process, evidence, limits)
            result_path = evidence / 'result.json'
            result = json.loads(result_path.read_text()) if result_path.exists() else {
                'status': 'FAIL', 'error': f'worker exited {process.returncode} without a result'}
            if process.returncode != 0 and result['status'] == 'PASS':
                result.update(status='FAIL', error=f'worker exit {process.returncode} despite PASS')
            attempt.update(result, finished=now())
            if override:
                attempt.update(status=override, error=reason)
            case['status'] = attempt['status']
            known_config_restore(root, state)
            if fingerprints() != state['fingerprints']:
                raise RuntimeError('code/config/Python/simulator changed during this case; '
                                   'start a new campaign with the new version')
            print(f"[campaign] {case['id']}: {case['status']}", flush=True)
            if override == 'RESOURCE_LIMIT':
                state['status'] = 'PAUSED_RESOURCES'
                report(root, state)
                return 75
        except BaseException:
            if process is not None:
                stop_process(process)
            attempt.update(status='INTERRUPTED', finished=now())
            case['status'] = 'INTERRUPTED'
            state['status'] = 'INTERRUPTED'
            report(root, state)
            known_config_restore(root, state)
            raise
        report(root, state)
    state['status'] = 'COMPLETE' if all(row['status'] == 'PASS' for row in state['cases']) else 'COMPLETE_WITH_FAILURES'
    state['finished'] = now()
    report(root, state)
    print(f"[campaign] {state['status']}; summary: {root / 'summary.md'}", flush=True)
    return 0 if state['status'] == 'COMPLETE' else 1


def main(*, case_factory=None, campaign_kind='robustness_v1', description=None):
    if len(sys.argv) == 3 and sys.argv[1] == '_worker':
        return worker(Path(sys.argv[2]))
    parser = argparse.ArgumentParser(description=description or __doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--campaign', help='new campaign name (letters/digits/underscore/hyphen)')
    group.add_argument('--resume', help='existing campaign name; completed cases are not rerun')
    parser.add_argument('--suite', choices=['all', 'small'] if case_factory else ['all', 'small', 'smoke'], default='all')
    parser.add_argument('--only', help='comma-separated case IDs (includes their prerequisites)')
    parser.add_argument('--list', action='store_true', help='print the matrix without launching or creating a campaign')
    parser.add_argument('--retry-failed', action='store_true', help='on resume, retry failed/blocked cases into NEW attempt folders')
    parser.add_argument('--case-hours', type=float, default=24, help='maximum wall time per case (default 24 hours)')
    args = parser.parse_args()
    if not args.case_hours > 0 or not args.case_hours < float('inf'):
        parser.error('--case-hours must be finite and positive')
    if args.retry_failed and not args.resume:
        parser.error('--retry-failed requires --resume')
    if args.resume and (args.only or args.suite != 'all'):
        parser.error('--resume uses the saved matrix; do not combine with --only/--suite')
    name = args.resume or args.campaign or datetime.now(ZoneInfo('Europe/Zurich')).strftime('validation_%Y%m%d_%H%M%S')
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_-]{0,63}', name):
        parser.error('campaign name must be 1-64 letters/digits/underscore/hyphen; no paths')
    root = PROFILING / name
    resumed = None
    if args.resume:
        resumed = json.loads((root / 'campaign.json').read_text())
        if resumed.get('kind', 'robustness_v1') != campaign_kind:
            parser.error('campaign belongs to a different validation plan; use its original launcher')
    if args.list:
        matrix = resumed['cases'] if resumed is not None else select_cases(args.suite, args.only, case_factory=case_factory)
        for i, case in enumerate(matrix, 1):
            print(f"{i:02d} {case['id']:30} {case['group']:12} {json.dumps(case['parameters'], sort_keys=True)}")
        print(f'{len(matrix)} cases. Fresh generation per case; full regressions require small prerequisites.')
        return 0
    if sys.platform != 'linux' or not Path('/usr/bin/time').is_file():
        parser.error('this runner requires Linux /proc and GNU /usr/bin/time')
    PROFILING.mkdir(exist_ok=True)
    signal.signal(signal.SIGTERM, interrupt_signal)
    with campaign_lock(PROFILING / '.validation_campaign.lock') as lock_fd:
        if args.resume:
            # Re-read under the lock: the earlier read was only scope validation.
            state = json.loads((root / 'campaign.json').read_text())
            if state.get('kind', 'robustness_v1') != campaign_kind:
                parser.error('campaign belongs to a different validation plan')
        else:
            matrix = select_cases(args.suite, args.only, case_factory=case_factory)
            root.mkdir(exist_ok=False)
            # Build before recording fingerprints, so a first run does not alter its own provenance.
            wrapper_module().ensure_simulator_built({'results_dir': root / 'build'})
            (root / 'original_noc_config.txt').write_bytes(CONFIG.read_bytes())
            state = dict(schema=1, kind=campaign_kind, name=name, created=now(), status='NEW',
                         fingerprints=fingerprints(),
                         limits=dict(case_hours=args.case_hours, emergency_ram_gib=2,
                                     emergency_disk_gib=5, packetized_trace_gib=.5,
                                     packetized_packets=5_000_000),
                         cases=[case | {'status': 'PENDING', 'attempts': []} for case in matrix])
            report(root, state)
        try:
            return execute_campaign(root, state, lock_fd, args.retry_failed)
        except KeyboardInterrupt:
            state['status'] = 'INTERRUPTED'
            report(root, state)
            print(f'[campaign] interrupted; resume with --resume {name}', flush=True)
            return 130
        except Exception:
            state['status'] = 'STOPPED_ERROR'
            state['error'] = traceback.format_exc()
            report(root, state)
            raise


if __name__ == '__main__':
    sys.exit(main())
