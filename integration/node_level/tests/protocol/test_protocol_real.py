# Real-workload validation of TraceProtocol: runs the adapter-generated
# Wafer56 DAGs end-to-end and checks (a) full trace-vs-DAG consistency via
# check_trace_timing.py, (b) golden statistics pinned from verified runs.
# DAGs live in integration/dag/ and are regenerated from the small bsz=8
# fixture tree (see tests/fixtures/README.md).
# The simulator is deterministic (no RNG on this path), so exact integers
# must match; floats are compared with tolerance for print precision.
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sim_runner import run_sim, REPO

CHECKER = os.path.join(HERE, 'check_trace_timing.py')

GOLDEN = {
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
FLOAT_TOL = 1e-4  # relative tolerance; stats are printed with 6 significant digits


def read_stats(res_dir):
    f = glob.glob(os.path.join(res_dir, 'statistics_*'))[0]
    return dict(line.split() for line in open(f))


def main():
    failures = []
    for stem, gold in GOLDEN.items():
        dag = os.path.join(REPO, 'integration', 'node_level', 'dag', stem + '.dag')
        print(f"... running {stem}", flush=True)
        rc, out, res = run_sim(dag, graph='Wafer56', timeout=1800)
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


if __name__ == '__main__':
    main()
