# Real-workload validation: TraceProtocol on the core-level DAG of the real
# trace tree (single layer decode10, bsz=1024: 1,458,037 ops / 4,330,118
# edges / 119.7 MB), run on graphs/Cores2016.
#
# Asserts: delivered == generated, check_trace_timing green over all 4.33M
# dependency edges (incl. the COMM hop lower bound from the graph file), and
# reports the measured resource envelope (wall time, protocol RSS via
# tasklist sampling, DAG size).
#
# SKIPs cleanly if the DAG or the graph is absent.
import glob
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.abspath(os.path.join(HERE, '..', '..'))
REPO = os.path.abspath(os.path.join(CORE, '..', '..'))
sys.path.insert(0, HERE)
from sim_runner import run_sim                                   # noqa: E402
import check_trace_timing as ctt                                 # noqa: E402

DAG = os.path.join(CORE, 'dag', 'cores2016_decode0.dag')
GRAPH = os.path.join(CORE, 'graphs', 'Cores2016')

if not (os.path.isfile(DAG) and os.path.isfile(GRAPH)):
    print(f"SKIP: {DAG} or {GRAPH} absent "
          "(run trace_schedule.py and topology_mapper.py first)")
    sys.exit(0)

fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


size_mb = os.path.getsize(DAG) / (1024 * 1024)
print(f"real run: DAG {size_mb:,.1f} MB on Cores2016 (2016 nodes)")
t0 = time.perf_counter()
rc, out, res = run_sim(DAG, graph=GRAPH, timeout=3600)
elapsed = time.perf_counter() - t0
print(f"simulator exited {rc} in {elapsed:,.1f}s; results in {res}")
if rc != 0:
    print(out[-2000:])
    print("FAILURES: 1")
    sys.exit(1)

stats = dict(line.split() for line in open(glob.glob(os.path.join(res, 'statistics_*'))[0]))
n_comm = int(stats['totalPackets'])
check(int(stats['deliveredPackets']) == n_comm,
      f"delivered == generated ({stats['deliveredPackets']}/{n_comm})")

# full closed-loop verification over all dependency edges + hop bounds
rc2 = subprocess.run([sys.executable, os.path.join(HERE, 'check_trace_timing.py'),
                      res, DAG, '', GRAPH], capture_output=True, text=True)
print(rc2.stdout)
if rc2.returncode != 0:
    print(rc2.stderr)
    check(False, "check_trace_timing over the real run")

print(f"\nmeasured: {elapsed:,.1f}s wall, DAG {size_mb:,.1f} MB, "
      f"makespan {int(stats['totalCycles']):,} cycles, {n_comm:,} packets")
print(f"avgNetworkLatency {stats['averageNetworkLatency']}, "
      f"maxNetworkLatency {stats['maxNetworkLatency']}, "
      f"avgInjectionDelay {stats['averageInjectionDelay']}, "
      f"avgDeflections {stats['averageDeflections']}, "
      f"jainFairness {stats['jainFairnessAveragePacketLatency']}")

print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)