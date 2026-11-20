# Real-workload validation of TraceProtocol: runs the adapter-generated
# Wafer56 DAGs end-to-end and checks (a) full trace-vs-DAG consistency via
# check_trace_timing.py, (b) golden statistics pinned from verified runs.
# DAGs are generated in a temporary directory from the small bsz=8 fixture
# tree; a clean checkout must not depend on pre-existing ignored DAG files.
# The simulator is deterministic (no RNG on this path), so exact integers
# must match; floats are compared with tolerance for print precision.
import glob
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sim_runner import run_sim, REPO

CHECKER = os.path.join(HERE, 'check_trace_timing.py')
NODE = os.path.abspath(os.path.join(HERE, '..', '..'))
WG_OUT = os.path.join(NODE, 'tests', 'fixtures', 'wg_output')

LEGACY_GOLDEN = {
    'wafer56_decode0': dict(pkts=17928, cycles=11781327, maxlat=19,
                            avgnet=5.7954, avginj=0.717648, avgdefl=0.309237,
                            avgload=3.7615e-05, maxload=0.000122312),
    'wafer56_decode9': dict(pkts=17884, cycles=11486328, maxlat=19,
                            avgnet=5.78551, avginj=0.713319, avgdefl=0.304686,
                            avgload=3.84069e-05, maxload=0.000126063),
    'wafer56_decode0_bpp65536': dict(pkts=17936, cycles=11781329, maxlat=19,
                                     avgnet=5.79494, avginj=0.717328, avgdefl=0.309545,
                                     avgload=3.76281e-05, maxload=0.000122397),
}
# Linux reference measured 2026-10-12 on freshly adapter-generated fixture
# DAGs, with every dependency/timing/accounting invariant independently checked.
# Repeated runs reproduced these values. Retain historical pins separately:
# exact deflection/injection tie ordering is not a cross-platform guarantee
# (the simulator iterates std::unordered_set collections).
LINUX_GOLDEN = {
    'wafer56_decode0': dict(pkts=17928, cycles=11781381, maxlat=19,
                            avgnet=5.78592, avginj=0.720549, avgdefl=0.304496,
                            avgload=3.75405e-05, maxload=0.000130545),
    'wafer56_decode9': dict(pkts=17884, cycles=11486381, maxlat=19,
                            avgnet=5.76784, avginj=0.714549, avgdefl=0.295851,
                            avgload=3.82649e-05, maxload=0.000134855),
    'wafer56_decode0_bpp65536': dict(pkts=17936, cycles=11781383, maxlat=19,
                                     avgnet=5.78546, avginj=0.720227, avgdefl=0.304806,
                                     avgload=3.75536e-05, maxload=0.00013063),
}
GOLDEN = LINUX_GOLDEN if sys.platform == 'linux' else LEGACY_GOLDEN
DAG_BODY_SHA256 = {
    'wafer56_decode0': 'ec8e35b195485359ef37f6fe5d8d0c9dd31d36cb68898694077ec405f4f00544',
    'wafer56_decode9': 'b346d0b1e004178fc566f803f0c407d0bac16aba8e9cfb7e77960cca5f1e1273',
    'wafer56_decode0_bpp65536': '716c88723d4bfe41c9b6307e706fc51bdbdcadf8cb2c0c408a0737a334d6fc4a',
}
FLOAT_TOL = 1e-4  # relative tolerance; stats are printed with 6 significant digits


def read_stats(res_dir):
    f = glob.glob(os.path.join(res_dir, 'statistics_*'))[0]
    return dict(line.split() for line in open(f))


def _run_cases(workdir):
    failures = []
    for stem, gold in GOLDEN.items():
        dag = os.path.join(workdir, stem + '.dag')
        iteration = 'decode9' if stem == 'wafer56_decode9' else 'decode0'
        bpp = 65536 if stem.endswith('_bpp65536') else 0
        generated = subprocess.run([
            sys.executable, os.path.join(NODE, 'node_schedule.py'),
            '--nodes_dir', os.path.join(WG_OUT, 'nodes', 'decode'),
            '--graph_dir', os.path.join(WG_OUT, 'graph'), '--iter', iteration,
            '--bytes_per_packet', str(bpp), '--out', dag,
        ], capture_output=True, text=True)
        if generated.returncode != 0:
            failures.append(stem)
            print(f"[FAIL] {stem}: adapter failed:\n{generated.stdout}{generated.stderr}")
            continue
        with open(dag) as fh:
            body = '\n'.join(line for line in fh.read().splitlines()
                             if line and not line.startswith('#')) + '\n'
        digest = hashlib.sha256(body.encode()).hexdigest()
        if digest != DAG_BODY_SHA256[stem]:
            failures.append(stem)
            print(f"[FAIL] {stem}: DAG body changed: {digest}")
            continue
        print(f"... running {stem}", flush=True)
        rc, out, res = run_sim(dag, graph='Mesh 8 7', timeout=1800)
        errs = []
        if rc != 0:
            errs.append(f"exit code {rc}")
        else:
            # full trace-vs-DAG consistency (deps, durations, accounting)
            c = subprocess.run([sys.executable, CHECKER, res, dag],
                               capture_output=True, text=True)
            if c.returncode != 0:
                errs.append("check_trace_timing failed:\n" + c.stdout[-800:])
            # golden statistics
            s = read_stats(res)
            for key, want in [('totalCycles', gold['cycles']),
                              ('totalPackets', gold['pkts']),
                              ('deliveredPackets', gold['pkts']),
                              ('maxNetworkLatency', gold['maxlat'])]:
                if int(s[key]) != want:
                    errs.append(f"{key} {s[key]} != golden {want}")
            for key, want in [('averageNetworkLatency', gold['avgnet']),
                              ('averageInjectionDelay', gold['avginj']),
                              ('averageDeflections', gold['avgdefl']),
                              ('averageChannelLoad', gold['avgload']),
                              ('maxChannelLoad', gold['maxload'])]:
                if abs(float(s[key]) - want) > want * FLOAT_TOL:
                    errs.append(f"{key} {s[key]} != golden {want}")
        if errs:
            failures.append(stem)
            print(f"[FAIL] {stem}  (results kept at {res})")
            for e in errs:
                print(f"       {e}")
        else:
            shutil.rmtree(res, ignore_errors=True)
            print(f"[PASS] {stem} (makespan {gold['cycles']} cycles)", flush=True)

    print(f"\n{len(GOLDEN) - len(failures)}/{len(GOLDEN)} real workloads passed")
    sys.exit(1 if failures else 0)


def main():
    for iteration in ('decode0', 'decode9'):
        if not glob.glob(os.path.join(WG_OUT, 'nodes', 'decode', 'node_*', iteration + '.csv')):
            print(f"SKIP: WG fixture tree missing {iteration} at {WG_OUT}")
            return
    with tempfile.TemporaryDirectory(prefix='protocol_real_dags_') as workdir:
        _run_cases(workdir)


if __name__ == '__main__':
    main()
