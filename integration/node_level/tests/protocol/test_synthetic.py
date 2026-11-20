# Exact-cycle validation of TraceProtocol on small hand-written DAGs.
#
# Timing model (Mesh 4 4, Dijkstra, no contention, verified against the
# simulator): a COMM op fired at cycle F with H hops completes at F+H+1
# (one pipeline cycle plus one cycle per hop); a successor fires in the
# same cycle its last predecessor completes. Every expected value below is
# derived by hand from that model, so a single-cycle drift in the protocol
# or in Simulator delivery semantics fails loudly.
import glob
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sim_runner import run_sim
from check_trace_timing import parse_timing

CHAIN = """\
# k-fan-in: comp must wait for BOTH packets
OP fwd#0 COMM 0 8
OP fwd#1 COMM 3 7
OP comp COMPUTE 8
OP wb COMM 8 0
DEP comp fwd#0 fwd#1
DEP wb comp
"""

BARRIER = """\
# barrier is a zero-duration sync point between two transfers
OP a COMM 0 1
OP b BARRIER
OP c COMM 1 2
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
OP s COMM 0 1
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
OP c COMM 2 3
OP d COMM 3 2
DEP b a
DEP d c
"""

LONG_CHAIN = """\
# six alternating hops: checks cumulative cycle arithmetic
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
# this line and the one above are comments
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

# CHAIN with CRLF endings, blank lines and indented comments:
# must parse identically to CHAIN (guards the utils::trim fix)
CHAIN_CRLF = (b"\r\n"
              b"   # indented comment\r\n"
              b"OP fwd#0 COMM 0 8\r\n"
              b"\r\n"
              b"OP fwd#1 COMM 3 7\r\n"
              b"   \r\n"
              b"OP comp COMPUTE 8\r\n"
              b"OP wb COMM 8 0\r\n"
              b"DEP comp fwd#0 fwd#1\r\n"
              b"DEP wb comp\r\n")

CASES = [
    # (name, dag text-or-bytes, expected {uid: (fire, end)}, totalCycles, totalPackets)
    ("chain_k_fanin", CHAIN,
     {"fwd#0": (0, 3), "fwd#1": (0, 2), "comp": (3, 11), "wb": (11, 14)}, 15, 3),
    ("barrier", BARRIER,
     {"a": (0, 2), "b": (2, 2), "c": (2, 4)}, 5, 2),
    ("root_barrier", ROOT_BARRIER,
     {"root": (0, 0), "gate": (0, 0), "send": (0, 2)}, 3, 1),
    ("zero_compute", ZERO_COMPUTE,
     {"z": (0, 0), "w": (0, 2)}, 3, 1),
    ("fanout", FANOUT,
     {"s": (0, 2), "x": (2, 4), "y": (2, 6), "z": (2, 8)}, 9, 1),
    ("disjoint", DISJOINT,
     {"a": (0, 2), "b": (2, 4), "c": (0, 2), "d": (2, 4)}, 5, 4),
    ("long_chain", LONG_CHAIN,
     {"n0": (0, 2), "n1": (2, 4), "n2": (4, 6), "n3": (6, 8),
      "n4": (8, 10), "n5": (10, 12)}, 13, 3),
    ("all_compute", ALL_COMPUTE,
     {"a": (0, 3), "b": (3, 8)}, 9, 0),
    ("empty", EMPTY, {}, 0, 0),
    ("crlf_chain", CHAIN_CRLF,
     {"fwd#0": (0, 3), "fwd#1": (0, 2), "comp": (3, 11), "wb": (11, 14)}, 15, 3),
]


def read_stats(res_dir):
    f = glob.glob(os.path.join(res_dir, 'statistics_*'))[0]
    return dict(line.split() for line in open(f))


def main():
    workdir = tempfile.mkdtemp(prefix='proto_synth_')
    failures = []
    for name, dag, expect, cycles, pkts in CASES:
        dag_path = os.path.join(workdir, name + '.dag')
        with open(dag_path, 'wb' if isinstance(dag, bytes) else 'w') as f:
            f.write(dag)
        rc, out, res = run_sim(dag_path, graph='Mesh 4 4', timeout=60)
        errs = []
        if rc != 0:
            errs.append(f"exit code {rc}")
        else:
            timing_file = glob.glob(os.path.join(res, 'trace_timing_*'))[0]
            rows = parse_timing(timing_file)
            if set(rows) != set(expect):
                errs.append(f"op set {sorted(rows)} != expected {sorted(expect)}")
            for uid, (fire, end) in expect.items():
                if uid not in rows:
                    continue
                got = (rows[uid][3], rows[uid][4])
                if got != (fire, end):
                    errs.append(f"{uid}: got fire,end {got}, expected {(fire, end)}")
            stats = read_stats(res)
            if int(stats['totalCycles']) != cycles:
                errs.append(f"totalCycles {stats['totalCycles']} != {cycles}")
            if int(stats['totalPackets']) != pkts:
                errs.append(f"totalPackets {stats['totalPackets']} != {pkts}")
            if int(stats['deliveredPackets']) != pkts:
                errs.append(f"deliveredPackets {stats['deliveredPackets']} != {pkts}")
        if errs:
            failures.append(name)
            print(f"[FAIL] {name}  (results kept at {res})")
            for e in errs:
                print(f"       {e}")
        else:
            shutil.rmtree(res, ignore_errors=True)
            print(f"[PASS] {name}")

    # contention: invariants only (deflection timing is not hand-computable)
    name = "contention"
    dag_path = os.path.join(workdir, name + '.dag')
    with open(dag_path, 'w') as f:
        f.write(CONTENTION)
    rc, out, res = run_sim(dag_path, graph='Mesh 4 4', timeout=60)
    errs = []
    if rc != 0:
        errs.append(f"exit code {rc}")
    else:
        timing_file = glob.glob(os.path.join(res, 'trace_timing_*'))[0]
        rows = parse_timing(timing_file)
        for i in range(6):
            fire, end = rows[f'p{i}'][3], rows[f'p{i}'][4]
            if fire != 0:
                errs.append(f"p{i} fired at {fire}, expected 0")
            if end < 7:
                errs.append(f"p{i} ended at {end}, minimum is 7 (6 hops + 1)")
        stats = read_stats(res)
        if int(stats['deliveredPackets']) != 6:
            errs.append(f"delivered {stats['deliveredPackets']} != 6 (packet lost)")
        if abs(float(stats['averageInjectionDelay']) - 1.0) > 1e-9:
            errs.append(f"avgInjectionDelay {stats['averageInjectionDelay']} != 1.0")
    if errs:
        failures.append(name)
        print(f"[FAIL] {name}  (results kept at {res})")
        for e in errs:
            print(f"       {e}")
    else:
        shutil.rmtree(res, ignore_errors=True)
        print(f"[PASS] {name}")

    shutil.rmtree(workdir, ignore_errors=True)
    n = len(CASES) + 1
    print(f"\n{n - len(failures)}/{n} synthetic cases passed")
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
