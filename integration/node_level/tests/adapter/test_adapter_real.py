"""Real-workload validation for node_schedule.py (decode0/decode9 + packetization).

Runs the adapter on the actual WSE WG CSVs into a temp dir, then checks the
DAGs against independently re-derived expectations (fresh CSV parsing + math,
no adapter imports):
  1. verify_dag.py structural check
  2. golden op/edge/gate counts (pin current WG output)
  3. transfer endpoint sets for EVERY collective row (a2a splits, ring order)
  4. COMPUTE cycles for EVERY kept compute row (pinned rates 1024/64)
  5. DEP locality invariant: an op's COMM preds end at its node, COMPUTE preds
     live on its node
  6. collective->consumer wiring: consumers wait on the transfer resolve() promises
  7. bpp=65536: per-row packet uid sets + golden packet total
Skips cleanly (exit 0) if the WG output tree is absent (it is gitignored).
Run from anywhere:  python tests/adapter/test_adapter_real.py
"""
import ast
import csv
import glob
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
NODE = os.path.join(HERE, "..", "..")              # integration/node_level
ADAPTER = os.path.join(NODE, "node_schedule.py")
VERIFY = os.path.join(HERE, "verify_dag.py")
WG_OUT = os.path.join(NODE, "tests", "fixtures", "wg_output")  # small bsz=8 fixture tree (see fixtures/README.md)
NODES_DIR = os.path.join(WG_OUT, "nodes", "decode")
GRAPH_DIR = os.path.join(WG_OUT, "graph")

MAC_RATE, ELEM_RATE = 1024, 64  # pinned adapter defaults

GOLDEN = {  # (ops, {kind counts}, dep-edges, sorted gate preds, roots, critical path)
    ("decode0", 0): (60266, {"BARRIER": 174, "COMM": 17928, "COMPUTE": 42164}, 165032, [85, 86, 88, 88, 90, 90, 91, 92, 92, 94, 94, 95, 95, 95, 95, 97, 97, 98, 98, 99, 99, 99, 100, 100, 100, 101, 101, 101, 102, 103, 104, 104, 105, 106, 106, 107, 107, 108, 108, 109, 109, 109, 110, 110, 110, 110, 110, 111, 111, 112, 112, 112, 112, 112, 112, 112, 112, 113, 113, 113, 113, 113, 113, 113, 113, 113, 114, 114, 114, 114, 114, 114, 114, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 117, 117, 117, 117, 117, 117, 117, 118, 118, 118, 118, 119, 119, 122, 123, 123, 124, 124, 124, 125, 126, 126, 127, 127, 127, 127, 127, 127, 127, 127, 128, 128, 128, 128, 128, 128, 129, 129, 129, 129, 129, 129, 129, 130, 130, 130, 130, 130, 130, 131, 131, 131, 131, 131, 131, 131, 131, 132, 132, 132, 132, 132, 132, 132, 132, 132, 133, 133, 133, 134, 134, 138, 138], 112, 1082),
    ("decode9", 0): (60462, {"BARRIER": 174, "COMM": 17884, "COMPUTE": 42404}, 164813, [79, 80, 82, 87, 89, 89, 89, 90, 90, 91, 91, 91, 92, 92, 92, 93, 94, 95, 96, 96, 96, 96, 96, 96, 96, 97, 97, 97, 97, 98, 98, 100, 100, 102, 102, 102, 102, 102, 103, 105, 106, 106, 107, 107, 107, 107, 108, 108, 109, 109, 109, 109, 110, 110, 110, 110, 111, 111, 111, 111, 112, 113, 113, 113, 113, 113, 113, 113, 113, 113, 113, 113, 113, 114, 114, 114, 114, 114, 114, 114, 114, 114, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 116, 116, 116, 116, 116, 116, 116, 116, 117, 117, 117, 117, 117, 117, 117, 117, 118, 118, 118, 120, 120, 120, 124, 124, 124, 125, 125, 125, 125, 125, 125, 126, 126, 126, 126, 126, 127, 127, 127, 127, 127, 127, 127, 127, 128, 128, 128, 128, 128, 128, 128, 129, 129, 129, 129, 129, 129, 129, 129, 130, 130, 130, 130, 130, 130, 131, 131, 131, 131, 131, 132, 132, 132, 133, 133, 134, 134, 134, 135, 135], 112, 1082),
    ("decode0", 65536): (60274, {"BARRIER": 174, "COMM": 17936, "COMPUTE": 42164}, 165048, [85, 86, 88, 88, 90, 90, 91, 92, 92, 94, 94, 95, 95, 95, 95, 97, 97, 98, 98, 99, 99, 99, 100, 100, 100, 101, 101, 101, 102, 103, 104, 104, 105, 106, 106, 107, 107, 108, 108, 109, 109, 109, 110, 110, 110, 110, 110, 111, 111, 112, 112, 112, 112, 112, 112, 112, 112, 113, 113, 113, 113, 113, 113, 113, 113, 113, 114, 114, 114, 114, 114, 114, 114, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 117, 117, 117, 117, 117, 117, 117, 118, 118, 118, 118, 119, 119, 122, 123, 123, 124, 124, 124, 125, 126, 126, 127, 127, 127, 127, 127, 127, 127, 127, 128, 128, 128, 128, 128, 128, 129, 129, 129, 129, 129, 129, 129, 130, 130, 130, 130, 130, 130, 131, 131, 131, 131, 131, 131, 131, 131, 132, 132, 132, 132, 132, 132, 132, 132, 132, 133, 133, 133, 134, 134, 138, 138], 112, 1082),
}

TMP = tempfile.mkdtemp(prefix="adapter_real_")
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


if not glob.glob(os.path.join(NODES_DIR, "node_*", "decode0.csv")):
    print(f"SKIP: WG output tree not found at {WG_OUT} (gitignored; regenerate with the WG)")
    sys.exit(0)

# --- independent CSV load -----------------------------------------------------
_ALIASES = {"allreduce": "AllReduce", "alltoall": "AllToAll", "alltoallv": "AllToAll",
            "multicast": "Multicast"}


def canon(op):
    return _ALIASES.get(op.strip().lower(), op.strip())


COMM_OPS = {"AllReduce", "AllToAll", "Multicast"}
COMP_OPS = {"Linear", "GroupedLinear", "MLAAbsorbAttention", "Add", "Sum"}
NOOP_OPS = {"Slice", "Concat", "View", "Transpose", "Split"}


def load(it):
    nodes, graph = {}, {}
    for pat, out, mincols in ((os.path.join(NODES_DIR, "node_*", f"{it}.csv"), nodes, 8),
                              (os.path.join(GRAPH_DIR, "node_*", f"{it}.csv"), graph, 4)):
        for f in glob.glob(pat):
            n = int(re.search(r"node_(\d+)", f).group(1))
            with open(f, newline="") as fh:
                rd = csv.reader(fh, delimiter=";")
                next(rd, None)
                out[n] = [r for r in rd if len(r) >= mincols]
    return nodes, graph


def op_tables(nodes):
    """node -> {uid: canonical op}; node -> {uid: kind} (from the spec table)."""
    ops, kinds = {}, {}
    for n, rows in nodes.items():
        ops[n], kinds[n] = {}, {}
        for r in rows:
            op = canon(r[1])
            ops[n][r[0].strip()] = op
            kinds[n][r[0].strip()] = ("BARRIER" if op == "Barrier" else "COMM" if op in COMM_OPS
                                      else "COMP" if op in COMP_OPS else "NOOP")
    return ops, kinds


def expected_transfers(n, r):
    """(src, dst, bytes) per collective nodes-row — the documented model, restated."""
    op, nd = canon(r[1]), int(r[5] or 0)
    g = ast.literal_eval(r[6])
    if nd == 0:
        return []  # zero-byte collective: nothing moves (adapter expand_comm zero-guard)
    if op == "AllToAll":
        splits = ast.literal_eval(re.findall(r"\[[^\]]*\]", r[7])[1])
        total = sum(splits)
        return [(n, dst, nd * splits[j] // total) for j, dst in enumerate(g)
                if splits[j] and dst != n]
    if op == "AllReduce":
        if len(g) == 1:
            return []
        return [(n, g[(g.index(n) + 1) % len(g)], nd * 2 * (len(g) - 1) // len(g))]
    return [(n, d, nd) for d in g]  # Multicast


def run_adapter(it, bpp):
    out = os.path.join(TMP, f"{it}_bpp{bpp}.dag")
    r = subprocess.run([sys.executable, ADAPTER, "--nodes_dir", NODES_DIR, "--graph_dir", GRAPH_DIR,
                        "--iter", it, "--bytes_per_packet", str(bpp), "--out", out],
                       capture_output=True, text=True)
    assert r.returncode == 0, f"adapter failed on {it} bpp={bpp}:\n{r.stderr[-2000:]}"
    return out


def parse_dag(path):
    ops, deps = {}, {}
    with open(path) as fh:
        for line in fh:
            f = line.split()
            if not f or f[0].startswith("#"):
                continue
            if f[0] == "OP":
                ops[f[1]] = f[2:]
            elif f[0] == "DEP":
                deps[f[1]] = set(f[2:])
    return ops, deps


def critical_path(ops, deps):
    indeg = {u: len(deps.get(u, ())) for u in ops}
    succ = defaultdict(list)
    for u, preds in deps.items():
        for p in preds:
            succ[p].append(u)
    stack, depth, seen = [u for u in ops if indeg[u] == 0], {}, 0
    for u in stack:
        depth[u] = 1
    while stack:
        u = stack.pop()
        seen += 1
        for v in succ[u]:
            depth[v] = max(depth.get(v, 1), depth[u] + 1)
            indeg[v] -= 1
            if indeg[v] == 0:
                stack.append(v)
    assert seen == len(ops), "cycle in emitted DAG"
    return max(depth.values())


uid_re = re.compile(r"^(?P<base>.+)@n(?P<src>\d+)_d(?P<dst>\d+)(?:#(?P<i>\d+))?$")


def index_comm(dag_ops):
    """(base uid, src node) -> [(full uid, dst)] for COMM ops; validates uid dst == column dst.

    Built once per DAG so the per-row checks below do O(1) lookups instead of
    rescanning every op for every collective row (quadratic at scale).
    """
    idx = defaultdict(list)
    for u, v in dag_ops.items():
        if v[0] != "COMM":
            continue
        m = uid_re.match(u)
        assert m, f"COMM uid not in expected form: {u}"
        assert int(m.group("dst")) == int(v[2]), f"{u}: uid dst != column dst"
        idx[(m.group("base"), int(m.group("src")))].append((u, int(v[2])))
    return idx

# --- per-iteration checks -----------------------------------------------------
for it in ("decode0", "decode9"):
    print(f"{it} (bpp=0)")
    nodes, graph = load(it)
    ops_t, kinds_t = op_tables(nodes)
    dag_ops, dag_deps = parse_dag(run_adapter(it, 0))

    # 1. structural
    r = subprocess.run([sys.executable, VERIFY, os.path.join(TMP, f"{it}_bpp0.dag")],
                       capture_output=True, text=True)
    check(r.returncode == 0, f"verify_dag structural check{'' if r.returncode == 0 else ': ' + r.stdout[-300:]}")

    # 2. golden counts
    kinds = defaultdict(int)
    for v in dag_ops.values():
        kinds[v[0]] += 1
    gates = sorted(len(dag_deps.get(u, ())) for u, v in dag_ops.items() if v[0] == "BARRIER")
    got = (len(dag_ops), dict(sorted(kinds.items())), sum(len(p) for p in dag_deps.values()),
           gates, sum(1 for u in dag_ops if not dag_deps.get(u)), critical_path(dag_ops, dag_deps))
    check(got == GOLDEN[(it, 0)], f"golden counts {GOLDEN[(it, 0)]}"
                                  + ("" if got == GOLDEN[(it, 0)] else f" != got {got}"))

    # 3. transfer endpoints for every collective row
    comm_idx = index_comm(dag_ops)
    n_rows = 0
    bad = []
    for n, rows in nodes.items():
        for r in rows:
            if canon(r[1]) not in COMM_OPS:
                continue
            n_rows += 1
            uid = r[0].strip()
            want = {(s, d) for s, d, _ in expected_transfers(n, r)}
            got_pairs = {(n, d) for _, d in comm_idx.get((uid, n), [])}
            if got_pairs != want:
                bad.append((uid, n, sorted(got_pairs), sorted(want)))
    check(not bad, f"transfer endpoints exact for all {n_rows} collective rows"
                   + ("" if not bad else f" — first mismatch: {bad[0]}"))

    # 4. COMPUTE cycles for every kept compute row
    n_comp = bad_cyc = 0
    for n, rows in nodes.items():
        for r in rows:
            op = canon(r[1])
            if op not in COMP_OPS:
                continue
            n_comp += 1
            uid = f"{r[0].strip()}@n{n}"
            if op in ("Add", "Sum"):
                first = ast.literal_eval(re.findall(r"\[[^\]]*\]", r[7])[0])
                want = max(1, math.ceil(math.prod(first) / ELEM_RATE))
            else:
                want = max(1, math.ceil(int(r[3] or 0) / MAC_RATE))
            got_c = dag_ops.get(uid)
            if got_c is None or got_c[0] != "COMPUTE" or int(got_c[1]) != want:
                bad_cyc += 1
    check(bad_cyc == 0, f"COMPUTE cycles exact for all {n_comp} compute rows ({bad_cyc} bad)")

    # 5. DEP locality invariant
    bad_loc = []
    for u, preds in dag_deps.items():
        spec = dag_ops[u]
        if spec[0] == "BARRIER":
            continue
        node_u = int(spec[1]) if spec[0] == "COMM" else int(u.rsplit("@n", 1)[1])
        for p in preds:
            ps = dag_ops[p]
            if ps[0] == "COMM" and int(ps[2]) != node_u:
                bad_loc.append((u, p))
            elif ps[0] == "COMPUTE" and int(p.rsplit("@n", 1)[1]) != node_u:
                bad_loc.append((u, p))
    check(not bad_loc, f"locality: every COMM pred ends at / COMPUTE pred lives on the op's node"
                       + ("" if not bad_loc else f" — first violation: {bad_loc[0]}"))

    # 6. collective -> consumer wiring (resolve() semantics, restated)
    producers, consumers = {}, defaultdict(list)
    for n, rows in graph.items():
        for r in rows:
            for t in ast.literal_eval(r[3]):
                producers[t.strip()] = (n, r[0].strip())
    for n, rows in graph.items():
        for r in rows:
            for t in ast.literal_eval(r[2]):
                if t.strip() in producers:
                    consumers[producers[t.strip()]].append((n, r[0].strip()))

    checked_w = skipped_w = 0
    bad_w = []
    for n, rows in nodes.items():
        for r in rows:
            op = canon(r[1])
            if op not in COMM_OPS:
                continue
            uid = r[0].strip()
            g = ast.literal_eval(r[6])
            # walk from this collective's output consumers through NOOP chains
            # down to the kept consumers (contract() restated)
            kept, work, seen = [], list(consumers.get((n, uid), [])), set()
            while work:
                cc, ccu = work.pop()
                if (cc, ccu) in seen:
                    continue
                seen.add((cc, ccu))
                if kinds_t[cc][ccu] == "NOOP":
                    work.extend(consumers.get((cc, ccu), []))
                elif kinds_t[cc][ccu] != "BARRIER":
                    kept.append((cc, ccu))
            if not kept:
                skipped_w += 1
                continue
            for c, cu in kept:
                if op == "AllReduce" and c == n and len(g) > 1:
                    want_pred = f"{uid}@n{g[g.index(n) - 1]}_d{n}"  # ring prev -> local
                elif c == n:
                    continue  # a2a self-share / group-of-1: local readiness, no transfer
                else:
                    want_pred = f"{uid}@n{n}_d{c}"  # transfer reaching the consumer's node
                targets = ([f"{cu}@n{c}"] if kinds_t[c][cu] == "COMP"
                           else [u for u, _ in comm_idx.get((cu, c), [])])
                if not targets:
                    skipped_w += 1
                    continue
                for tu in targets:
                    checked_w += 1
                    if want_pred not in dag_deps.get(tu, set()):
                        bad_w.append((tu, want_pred))
    check(not bad_w and checked_w > 0,
          f"consumer wiring exact for {checked_w} (consumer, collective) pairs "
          f"({skipped_w} noop/local skipped)" + ("" if not bad_w else f" — first miss: {bad_w[0]}"))

# --- packetization on real data -------------------------------------------------
print("decode0 (bpp=65536)")
nodes, _ = load("decode0")
dag_ops, dag_deps = parse_dag(run_adapter("decode0", 65536))
comm_idx = index_comm(dag_ops)
r = subprocess.run([sys.executable, VERIFY, os.path.join(TMP, "decode0_bpp65536.dag")],
                   capture_output=True, text=True)
check(r.returncode == 0, "verify_dag structural check")

kinds = defaultdict(int)
for v in dag_ops.values():
    kinds[v[0]] += 1
check(len(dag_ops) == GOLDEN[("decode0", 65536)][0] and kinds["COMM"] == GOLDEN[("decode0", 65536)][1]["COMM"],
      f"golden packet total: {GOLDEN[('decode0', 65536)][0]} ops / {GOLDEN[('decode0', 65536)][1]['COMM']} COMM")

bad_k = []
for n, rows in nodes.items():
    for r in rows:
        if canon(r[1]) not in COMM_OPS:
            continue
        uid = r[0].strip()
        want = set()
        for s, d, nbytes in expected_transfers(n, r):
            k = max(1, math.ceil(nbytes / 65536))
            base = f"{uid}@n{n}_d{d}"
            want |= {base} if k == 1 else {f"{base}#{i}" for i in range(k)}
        got = {u for u, _ in comm_idx.get((uid, n), [])}
        if got != want:
            bad_k.append((uid, n, len(got), len(want)))
check(not bad_k, f"per-row packet uid sets exact for all collective rows (k = ceil(bytes/65536))"
                 + ("" if not bad_k else f" — first mismatch: {bad_k[0]}"))

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)
