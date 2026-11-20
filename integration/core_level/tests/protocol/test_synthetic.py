# Exact-cycle validation of TraceProtocol on small hand-written DAGs,
# run on the flat 4x4 Mesh with units placed by OUR mapper
# (2x2 nodes x 2x2 cores = 16 units) plus one chain on the real 48x42 Mesh.
#
# Timing model (Dijkstra, no contention, verified against the simulator):
# a COMM op fired at cycle F with H hops completes at F+H+1 (one pipeline
# cycle plus one cycle per hop); a successor fires in the same cycle its
# last predecessor completes. Hops are hand-derived from the block layout:
# node blocks are 2x2, laid out 2x2 row-major, so unit u (node u//4, core
# u%4) sits at (x = (u//4 % 2)*2 + u%4 % 2, y = (u//4 // 2)*2 + u%4 // 2):
#   0:(0,0) 1:(1,0) 2:(0,1) 3:(1,1)   4:(2,0) 5:(3,0) 6:(2,1) 7:(3,1)
#   8:(0,2) 9:(1,2) 10:(0,3) 11:(1,3) 12:(2,2) 13:(3,2) 14:(2,3) 15:(3,3)
# (deliberately NOT row-major - unit 4 is at (2,0), exercising the layout)
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.abspath(os.path.join(HERE, '..', '..'))          # integration/core_level
sys.path.insert(0, HERE)
from sim_runner import run_sim                                   # noqa: E402
from timing_rows import parse_timing                      # noqa: E402

MAPPER = os.path.join(CORE, 'topology_mapper.py')
SMALL_GRAPH = 'Mesh 4 4'
# ejection latency is a topology parameter: those cases need the same 4x4
# mesh as a file
SMALL_GRAPH_FILE = 'Graph Mesh4x4'
REAL_GRAPH = 'Mesh 48 42'
sys.path.insert(0, os.path.join(CORE, "tests"))
from reference_system import write_reference_system

# --- place the units with our own mapper ------------------------------------
TMP = tempfile.mkdtemp(prefix='proto_synth_')
SYSCFG = os.path.join(TMP, 'sys.json')
with open(SYSCFG, 'w') as f:
    json.dump({"decode": {"num_nodes": 4, "node_grid": [2, 2], "core_grid": [2, 2]}}, f)
SMALL_MAPPING = os.path.join(TMP, 'Cores16.csv')
subprocess.run([sys.executable, MAPPER, '--system_config', SYSCFG,
                '--out', SMALL_MAPPING], check=True, capture_output=True)
REFERENCE_CONFIG = os.path.join(TMP, 'reference_system.json')
write_reference_system(REFERENCE_CONFIG)
REAL_MAPPING = os.path.join(TMP, 'Cores2016.csv')
subprocess.run([sys.executable, MAPPER, '--system_config', REFERENCE_CONFIG,
                '--out', REAL_MAPPING], check=True, capture_output=True)

# --- DAGs (endpoints chosen for hand-derivable hops on the 4x4 grid) -------
# H(0,5)=3 (0,0)->(3,0); H(0,3)=2; H(0,4)=2; H(4,15)=4 (2,0)->(3,3);
# H(0,12)=4; H(2,13)=4 (0,1)->(3,2); H(1,2)=2; H(0,15)=6.
CHAIN = """\
# k-fan-in: comp must wait for BOTH packets (3-hop and 2-hop)
OP fwd#0 COMM 0 5
OP fwd#1 COMM 0 3
OP comp COMPUTE 8
OP wb COMM 5 0
DEP comp fwd#0 fwd#1
DEP wb comp
"""

BARRIER = """\
# barrier is a zero-duration sync point between two transfers
OP a COMM 0 4
OP b BARRIER
OP c COMM 4 15
DEP b a
DEP c b
"""

ROOT_BARRIER = """\
# zero-duration roots may release successors while roots are initialized;
# every op must still fire and complete exactly once
OP root BARRIER
OP gate BARRIER
OP send COMM 0 1
DEP gate root
DEP send gate
"""

ZERO_COMPUTE = """\
# a 0-cycle COMPUTE completes in the same cycle it fires
OP z COMPUTE 0
OP w COMM 0 1
DEP w z
"""

FANOUT = """\
# one transfer releases three computes
OP s COMM 0 12
OP x COMPUTE 2
OP y COMPUTE 4
OP z COMPUTE 6
DEP x s
DEP y s
DEP z s
"""

DISJOINT = """\
# two independent chains in one DAG
OP a COMM 0 1
OP b COMM 1 0
OP c COMM 2 13
OP d COMM 13 2
DEP b a
DEP d c
"""

LONG_CHAIN = """\
# alternating hops across node blocks: 0->1 (1), 1->2 (2), 2->3 (1)
OP n0 COMM 0 1
OP n1 COMPUTE 2
OP n2 COMM 1 2
OP n3 COMPUTE 2
OP n4 COMM 2 3
OP n5 COMPUTE 2
DEP n1 n0
DEP n2 n1
DEP n3 n2
DEP n4 n3
DEP n5 n4
"""

ALL_COMPUTE = """\
# no COMM at all: run must complete; stats averages go nan (Metrics
# divides by totalPackets=0) - only cycles/packets are asserted
OP a COMPUTE 3
OP b COMPUTE 5
DEP b a
"""

EMPTY = """\
# a DAG with no ops must succeed trivially (0 cycles, 0 packets)
"""

CONTENTION = """\
# 6 packets 0->15 (6 hops) from a corner node (2 ports):
# injection serializes 2/cycle -> injectionDelay 0,0,1,1,2,2
OP p0 COMM 0 15
OP p1 COMM 0 15
OP p2 COMM 0 15
OP p3 COMM 0 15
OP p4 COMM 0 15
OP p5 COMM 0 15
"""

# CRLF + blank lines + indented comments: must parse identically to CHAIN
CHAIN_CRLF = (b"\r\n"
              b"   # indented comment\r\n"
              b"OP fwd#0 COMM 0 5\r\n"
              b"\r\n"
              b"OP fwd#1 COMM 0 3\r\n"
              b"   \r\n"
              b"OP comp COMPUTE 8\r\n"
              b"OP wb COMM 5 0\r\n"
              b"DEP comp fwd#0 fwd#1\r\n"
              b"DEP wb comp\r\n")

CASES = [
    # (name, dag text-or-bytes, expected {uid: (fire, end)}, totalCycles, totalPackets)
    ("chain_k_fanin", CHAIN,
     {"fwd#0": (0, 4), "fwd#1": (0, 3), "comp": (4, 12), "wb": (12, 16)}, 17, 3),
    ("barrier", BARRIER,
     {"a": (0, 3), "b": (3, 3), "c": (3, 8)}, 9, 2),
    ("root_barrier", ROOT_BARRIER,
     {"root": (0, 0), "gate": (0, 0), "send": (0, 2)}, 3, 1),
    ("zero_compute", ZERO_COMPUTE,
     {"z": (0, 0), "w": (0, 2)}, 3, 1),
    ("fanout", FANOUT,
     {"s": (0, 5), "x": (5, 7), "y": (5, 9), "z": (5, 11)}, 12, 1),
    ("disjoint", DISJOINT,
     {"a": (0, 2), "b": (2, 4), "c": (0, 5), "d": (5, 10)}, 11, 4),
    ("long_chain", LONG_CHAIN,
     {"n0": (0, 2), "n1": (2, 4), "n2": (4, 7), "n3": (7, 9),
      "n4": (9, 11), "n5": (11, 13)}, 14, 3),
    ("all_compute", ALL_COMPUTE,
     {"a": (0, 3), "b": (3, 8)}, 9, 0),
    ("empty", EMPTY, {}, 0, 0),
    ("crlf_chain", CHAIN_CRLF,
     {"fwd#0": (0, 4), "fwd#1": (0, 3), "comp": (4, 12), "wb": (12, 16)}, 17, 3),
]


def read_stats(res_dir):
    f = glob.glob(os.path.join(res_dir, 'statistics_*'))[0]
    return dict(line.split() for line in open(f))


def read_audit(res_dir):
    f = glob.glob(os.path.join(res_dir, 'trace_validation_*'))[0]
    return dict(line.split() for line in open(f))


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    return cond


def main():
    failures = []
    for name, dag, expect, cycles, pkts in CASES:
        dag_path = os.path.join(TMP, name + '.dag')
        with open(dag_path, 'wb') as f:
            f.write(dag if isinstance(dag, bytes) else dag.encode())
        rc, out, res = run_sim(dag_path, graph=SMALL_GRAPH, timeout=120,
                               mapping=SMALL_MAPPING)
        errs = []
        if rc != 0:
            errs.append(f"simulator exited {rc}")
        else:
            stats = read_stats(res)
            audit = read_audit(res)
            timing = glob.glob(os.path.join(res, 'trace_timing_*'))[0]
            rows = parse_timing(timing)
            for uid, (fire, end) in expect.items():
                if uid not in rows:
                    errs.append(f"{uid}: missing from trace_timing")
                elif (rows[uid][3], rows[uid][4]) != (fire, end):
                    errs.append(f"{uid}: fire/end {rows[uid][3]},{rows[uid][4]} "
                                f"!= expected {fire},{end}")
            if int(stats['totalCycles']) != cycles:
                errs.append(f"totalCycles {stats['totalCycles']} != {cycles}")
            if int(stats['totalPackets']) != pkts or int(stats['deliveredPackets']) != pkts:
                errs.append(f"packets {stats['totalPackets']}/{stats['deliveredPackets']} != {pkts}")
            if audit['status'] != 'PASS':
                errs.append(f"TraceProtocol audit status {audit['status']} != PASS")
            if int(audit['opCount']) != len(expect):
                errs.append(f"audit opCount {audit['opCount']} != {len(expect)}")
            if int(audit['commOps']) != pkts:
                errs.append(f"audit commOps {audit['commOps']} != {pkts}")
            if int(audit['makespan']) != cycles:
                errs.append(f"audit makespan {audit['makespan']} != {cycles}")
            for key in ('timingViolations', 'dependencyViolations', 'rootViolations',
                        'packetCountViolations', 'cycleCountViolations',
                        'completionViolations'):
                if int(audit[key]) != 0:
                    errs.append(f"audit {key} {audit[key]} != 0")
        if errs:
            failures.append(name)
            print(f"[FAIL] {name}  (results kept at {res})")
            for e in errs:
                print(f"       {e}")
        else:
            shutil.rmtree(res, ignore_errors=True)
            print(f"[PASS] {name}")

    # contention case: all 6 ops fire at cycle 0 (all ready); the 2/cycle
    # injection serialization shows up as averageInjectionDelay = mean of
    # 0,0,1,1,2,2 = 1 (fireCycle is the op fire, not the packet injection)
    dag_path = os.path.join(TMP, 'contention.dag')
    with open(dag_path, 'w') as f:
        f.write(CONTENTION)
    rc, out, res = run_sim(dag_path, graph=SMALL_GRAPH, timeout=120,
                           mapping=SMALL_MAPPING)
    ok = rc == 0
    if ok:
        stats = read_stats(res)
        audit = read_audit(res)
        ok = check(float(stats['averageInjectionDelay']) == 1.0,
                   f"contention: averageInjectionDelay {stats['averageInjectionDelay']} == 1.0")
        ok = ok and check(int(stats['totalPackets']) == 6 and int(stats['deliveredPackets']) == 6,
                          "contention: 6/6 packets delivered")
        ok = ok and check(audit['status'] == 'PASS', "contention: audit passed")
    if not ok:
        failures.append("contention")
        print(f"[FAIL] contention (results kept at {res})")

    # Each isolated transfer traverses three links, then waits L cycles for
    # ejection. The second transfer depends on a two-cycle compute. Derive
    # the expected timings from F + hops + L, independently of the simulator.
    ejection_latencies = (0, 1, 4)
    for latency in ejection_latencies:
        name = f"ejection_latency_{latency}"
        dag_path = os.path.join(TMP, name + '.dag')
        with open(dag_path, 'w') as f:
            f.write("OP fwd COMM 0 5\nOP comp COMPUTE 2\nOP wb COMM 5 0\n"
                    "DEP comp fwd\nDEP wb comp\n")
        rc, out, res = run_sim(dag_path, graph=SMALL_GRAPH_FILE, timeout=120,
                               mapping=SMALL_MAPPING, ejection_latency=latency)
        ok = rc == 0
        if ok:
            stats = read_stats(res)
            audit = read_audit(res)
            rows = parse_timing(glob.glob(os.path.join(res, 'trace_timing_*'))[0])
            forward_end = 3 + latency
            compute_end = forward_end + 2
            write_end = compute_end + 3 + latency
            expected = {
                'fwd': ('COMM', 0, 5, 0, forward_end),
                'comp': ('COMPUTE', -1, -1, forward_end, compute_end),
                'wb': ('COMM', 5, 0, compute_end, write_end),
            }
            ok = check(rows == expected, f"{name}: exact dependency/timer timings")
            ok = check(int(stats['totalCycles']) == write_end + 1,
                       f"{name}: makespan includes ejection drain") and ok
            ok = check(int(stats['totalPackets']) == 2 and int(stats['deliveredPackets']) == 2,
                       f"{name}: packet metrics counted exactly once") and ok
            ok = check(float(stats['averageNetworkLatency']) == 3 + latency,
                       f"{name}: network latency includes ejection") and ok
            ok = check(float(stats['averageInjectionDelay']) == 0,
                       f"{name}: ejection is not injection delay") and ok
            ok = check(audit['status'] == 'PASS', f"{name}: dependency audit passed") and ok
        if not ok:
            failures.append(name)
            print(f"[FAIL] {name} (results kept at {res})")
        else:
            shutil.rmtree(res)
            print(f"[PASS] {name}")

    # one chain on the fixed reference 48x42 Mesh (validates the big graph end to
    # end; costs only the ~4s Dijkstra precompute). unit 48 = node 1, core 12
    # -> block (1,0), core (0,2) -> (6,2): 8 hops from unit 0 at (0,0).
    dag_path = os.path.join(TMP, 'real_chain.dag')
    with open(dag_path, 'w') as f:
        f.write("OP fwd COMM 0 48\nOP comp COMPUTE 8\nOP wb COMM 48 0\n"
                "DEP comp fwd\nDEP wb comp\n")
    rc, out, res = run_sim(dag_path, graph=REAL_GRAPH, timeout=300,
                           mapping=REAL_MAPPING)
    ok = rc == 0
    if ok:
        stats = read_stats(res)
        timing = glob.glob(os.path.join(res, 'trace_timing_*'))[0]
        rows = parse_timing(timing)
        ok = check(rows['fwd'] == ('COMM', 0, 48, 0, 9),
                   "real graph: fwd 0->48 fires 0 ends 9 (8 hops + 1)")
        ok = ok and check(rows['comp'] == ('COMPUTE', -1, -1, 9, 17),
                          "real graph: comp fires 9 ends 17")
        ok = ok and check(rows['wb'] == ('COMM', 48, 0, 17, 26),
                          "real graph: wb fires 17 ends 26")
        ok = ok and check(int(stats['totalCycles']) == 27, "real graph: totalCycles 27")
    if not ok:
        failures.append("real_chain")
        print(f"[FAIL] real_chain (results kept at {res})")

    shutil.rmtree(TMP, ignore_errors=True)
    count = len(CASES) + 2 + len(ejection_latencies)
    print(f"\n{count - len(failures)}/{count} synthetic cases passed")
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
