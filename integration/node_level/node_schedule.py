"""Path A adapter (S3): WSE node+graph CSVs -> NoC dependency DAG.

nodes CSVs give op rows (bytes, MACs, comm groups); graph CSVs give
tensor-level dependencies. Joined on uid per node (graph = nodes - Barrier).
"""
import argparse
import ast
import csv
import glob
import json
import math
import os
import re
import sys
from typing import NamedTuple, Optional

csv.field_size_limit(sys.maxsize)  # prefill CSVs carry input/output lists > 128 KB

# canonical names for the spelling drift between the two CSV families
_OP_ALIASES = {
    "allgather": "AllGather",
    "allreduce": "AllReduce",
    "alltoall": "AllToAll",
    "alltoallv": "AllToAll",
    "multicast": "Multicast",
}


def canon_op(raw: str) -> str:
    return _OP_ALIASES.get(raw.strip().lower(), raw.strip())


class NodeRow(NamedTuple):
    uid: str
    op: str                     # canonicalized
    macs: int
    network_data: int
    group: Optional[list]       # comm. group, None if N/A
    dims: str                   # raw Dimensions column


class GraphRow(NamedTuple):
    uid: str
    op: str                     # canonicalized
    inputs: list                # tensor names '<node>:<name>'
    outputs: list


def parse_nodes_csv(path: str) -> list:
    rows = []
    with open(path, newline="", encoding="utf-8", errors="replace") as fh:
        rd = csv.reader(fh, delimiter=";")
        next(rd, None)  # header
        for r in rd:
            if len(r) < 8:
                continue
            rows.append(NodeRow(
                uid=r[0].strip(),
                op=canon_op(r[1]),
                macs=int(r[3] or 0),
                network_data=int(r[5] or 0),
                group=None if r[6].strip() == "N/A" else ast.literal_eval(r[6]),
                dims=r[7].strip(),
            ))
    return rows


def parse_graph_csv(path: str) -> list:
    rows = []
    with open(path, newline="", encoding="utf-8", errors="replace") as fh:
        rd = csv.reader(fh, delimiter=";")
        next(rd, None)  # header
        for r in rd:
            if len(r) < 4:
                continue
            rows.append(GraphRow(
                uid=r[0].strip(),
                op=canon_op(r[1]),
                inputs=[t.strip() for t in ast.literal_eval(r[2])],
                outputs=[t.strip() for t in ast.literal_eval(r[3])],
            ))
    return rows


def _load_dir(pattern: str, parser) -> dict:
    out = {}
    for f in sorted(glob.glob(pattern)):
        m = re.search(r"node_(\d+)", f)
        out[int(m.group(1))] = parser(f)
    return out


def load_nodes(nodes_dir: str, iteration: str) -> dict:
    return _load_dir(os.path.join(nodes_dir, "node_*", f"{iteration}.csv"), parse_nodes_csv)


def load_graph(graph_dir: str, iteration: str) -> dict:
    return _load_dir(os.path.join(graph_dir, "node_*", f"{iteration}.csv"), parse_graph_csv)


def validate(nodes: dict, graph: dict) -> None:
    """Per node: uids unique in both files; graph uids == nodes uids - Barrier."""
    assert set(nodes) == set(graph), f"node id mismatch: {sorted(set(nodes) ^ set(graph))}"
    n_rows = n_barrier = 0
    for n in nodes:
        n_uids = [r.uid for r in nodes[n]]
        g_uids = [r.uid for r in graph[n]]
        assert len(n_uids) == len(set(n_uids)), f"node {n}: duplicate uids in nodes CSV"
        assert len(g_uids) == len(set(g_uids)), f"node {n}: duplicate uids in graph CSV"
        barrier = {r.uid for r in nodes[n] if r.op == "Barrier"}
        assert set(n_uids) - barrier == set(g_uids), (
            f"node {n}: uid mismatch nodes-vs-graph "
            f"(only-nodes: {sorted(set(n_uids) - barrier - set(g_uids))[:3]}, "
            f"only-graph: {sorted(set(g_uids) - set(n_uids))[:3]})")
        n_rows += len(n_uids)
        n_barrier += len(barrier)
    print(f"[validate] {len(nodes)} nodes OK: graph = nodes - Barrier "
          f"({n_barrier} Barrier rows in {n_rows} rows)")


# --- Step 2: op classification + global tensor map --------------------------

COMM_OPS = {"AllReduce", "AllToAll", "Multicast", "AllGather", "Unicast"}  # -> COMM ops
COMP_OPS = {"Linear", "GroupedLinear", "MLAAbsorbAttention",          # -> COMPUTE ops
            "MLANaiveAttention", "SelfAttention",                     # (prefill / llama attention forms)
            "Add", "Sum"}                                             # (Add/Sum: element-wise)
NOOP_OPS = {"Slice", "Concat", "View", "Transpose", "Split"}          # dropped, edge-contracted


class Op(NamedTuple):
    uid: str
    op: str                     # canonicalized op type
    kind: str                   # "COMM" | "COMP" | "NOOP" | "BARRIER"
    macs: int
    network_data: int
    group: Optional[list]
    dims: str


def classify(row: NodeRow) -> str:
    """Kind from the op table, cross-checked against the recorded byte/MAC data."""
    if row.op == "Barrier":
        return "BARRIER"
    if row.op in COMM_OPS:
        assert row.network_data >= 0, f"{row.uid}: {row.op} with network_data<0"
        return "COMM"
    if row.op in COMP_OPS:
        assert row.network_data == 0, f"{row.uid}: {row.op} with network_data>0"
        return "COMP"
    assert row.op in NOOP_OPS, f"{row.uid}: unknown op type {row.op!r}"
    assert row.network_data == 0 and row.macs == 0, f"{row.uid}: no-op {row.op} carries data"
    return "NOOP"


def join_ops(nodes: dict) -> dict:
    """nodes rows -> classified ops; row order preserved (Barrier wiring needs it)."""
    return {n: [Op(r.uid, r.op, classify(r), r.macs, r.network_data, r.group, r.dims) for r in rows] for n, rows in nodes.items()}


_EXEMPT_RES = (re.compile(r"^\d+:queries$"),
               re.compile(r"^\d+:decode\d+_moe_empty_tensor_\d+$"),
               re.compile(r"^\d+:decode\d+_moe_empty_combine_out_concat_\d+$"),
               re.compile(r"^\d+:decode\d+_attn_(absorb|naive)_ar_tp_out_empty_dispatch_tensor$"),
               re.compile(r"^\d+:decode\d+_moe_empty_combine_concat$"))


def build_edges(graph: dict):
    """Global tensor->producer map + op->preds edges. Fails on non-exempt unmatched inputs."""
    producers = {}
    for n, rows in graph.items():
        for r in rows:
            for t in r.outputs:
                assert t not in producers, f"tensor produced twice: {t} ({producers[t]} and {(n, r.uid)})"
                producers[t] = (n, r.uid)
    deps = {}
    exempt = {"queries": set(), "empty_tensor": set()}
    bad = []
    for n, rows in graph.items():
        for r in rows:
            preds = set()
            for t in r.inputs:
                if t in producers:
                    preds.add(producers[t])
                elif _EXEMPT_RES[0].match(t):
                    exempt["queries"].add(t)
                elif any(rx.match(t) for rx in _EXEMPT_RES[1:]):
                    exempt["empty_tensor"].add(t)
                else:
                    bad.append(t)
            deps[(n, r.uid)] = preds
    assert not bad, f"unmatched non-exempt inputs ({len(bad)}): {sorted(set(bad))[:5]}"
    n_edges = sum(len(p) for p in deps.values())
    print(f"[edges] {len(producers)} producer tensors, {n_edges} dep edges; "
          f"unmatched inputs all exempt: {len(exempt['queries'])} queries + "
          f"{len(exempt['empty_tensor'])} empty_tensor")
    return producers, deps


# --- Step 3: collective expansion -> per-pair transfers ----------------------

class Transfer(NamedTuple):
    src: int
    dst: int
    bytes: int
    k: int                      # packets after bytes_per_packet expansion


def _n_packets(nbytes: int, bpp: int) -> int:
    return 1 if bpp <= 0 else max(1, math.ceil(nbytes / bpp))


def _prefix(t: str) -> int:
    return int(t.split(":", 1)[0])


def expand_comm(node: int, op: Op, grow: GraphRow, bpp: int):
    """One COMM row -> (per-pair transfers, self-share bytes), cross-checked."""
    g = op.group
    if op.op == "Unicast":                  # point-to-point; group field = dst node id
        assert isinstance(g, int), f"{op.uid}: unicast dst is not a single node: {g!r}"
        assert len(grow.outputs) == 1 and _prefix(grow.outputs[0]) == g, \
            f"{op.uid}: unicast outputs {grow.outputs} != dst {g}"
        if g == node:
            return [], op.network_data      # self-send: intra-node, not inter-node traffic
        if op.network_data > 0:
            return [Transfer(node, g, op.network_data, _n_packets(op.network_data, bpp))], 0
        return [], 0
    if op.op == "AllToAll":
        assert node in g, f"{op.uid}: node {node} not in group {g}"
        brackets = re.findall(r"\[[^\]]*\]", op.dims)
        assert len(brackets) >= 3, f"{op.uid}: cannot parse a2a splits from dims"
        splits = ast.literal_eval(brackets[1])              # send split = 2nd bracket
        assert len(splits) == len(g) == len(grow.inputs), f"{op.uid}: split/group/input mismatch"
        assert {_prefix(t) for t in grow.outputs} == set(g), f"{op.uid}: a2a outputs != group"
        total = sum(splits)
        assert total > 0 or op.network_data == 0, f"{op.uid}: a2a splits sum to zero"
        remote_total = total - splits[g.index(node)]
        if remote_total == 0:
            assert op.network_data == 0, f'{op.uid}: local-only a2a records remote bytes'
            return [], 0
        assert op.network_data > 0 and op.network_data % remote_total == 0, \
            f'{op.uid}: a2a remote bytes do not encode whole token stripes'
        # WG network_data ALREADY excludes the local share. Dividing by all
        # splits understated remote payload whenever the self split was nonzero.
        stripe_bytes = op.network_data // remote_total
        out = []
        self_bytes = 0
        for j, dst in enumerate(g):
            is_empty = "empty_tensor" in grow.inputs[j]
            assert (splits[j] == 0) == is_empty, f"{op.uid}: split[{j}]={splits[j]} but input[{j}]={grow.inputs[j]!r}"
            nbytes = stripe_bytes * splits[j]
            if splits[j] == 0:
                continue
            if dst == node:
                self_bytes = nbytes                         # intra-node share: not inter-node traffic
                continue
            out.append(Transfer(node, dst, nbytes, _n_packets(nbytes, bpp)))
        return out, self_bytes
    if op.network_data == 0:
        return [], 0                            # zero-byte collective: nothing moves
    if op.op == "AllReduce":
        assert node in g, f"{op.uid}: node {node} not in group {g}"
        assert all(_prefix(t) == node for t in grow.outputs), f"{op.uid}: non-local AllReduce outputs"
        if len(g) == 1:
            return [], 0                            # self-only group: no inter-node traffic
        idx = g.index(node)
        dims = ast.literal_eval(op.dims)
        width = dims[-1]
        if width % len(g) == 0:
            # Preserve the existing divisible-group byte convention exactly.
            nbytes = op.network_data * 2 * (len(g) - 1) // len(g)
        else:
            if width <= 0 or op.network_data % width:
                raise ValueError(f'{op.uid}: AllReduce payload does not encode whole last-axis stripes')
            base, remainder = divmod(width, len(g))
            # The two send phases each visit all chunks except one. Partition
            # elements, not raw bytes, so fp16 elements cannot be split in half.
            excluded = sum(base + (position < remainder)
                           for position in ((idx + 1) % len(g), (idx + 2) % len(g)))
            nbytes = (2 * width - excluded) * (op.network_data // width)
        return [Transfer(node, g[(idx + 1) % len(g)], nbytes, _n_packets(nbytes, bpp))], 0
    if op.op == "Multicast":
        assert node not in g, f"{op.uid}: multicast group contains source"
        assert {_prefix(t) for t in grow.outputs} == set(g), f"{op.uid}: multicast outputs != group"
        return [Transfer(node, dst, op.network_data, _n_packets(op.network_data, bpp)) for dst in g], 0
    if op.op == "AllGather":
        assert node in g, f"{op.uid}: node {node} not in group {g}"
        assert {_prefix(t) for t in grow.outputs} == set(g), f"{op.uid}: allgather outputs != group"
        return [Transfer(node, dst, op.network_data, _n_packets(op.network_data, bpp))
                for dst in g if dst != node], op.network_data  # self copy stays intra-node
    raise AssertionError(f"{op.uid}: unexpected COMM op {op.op}")


def expand_all(ops: dict, graph: dict, bpp: int) -> dict:
    """All COMM rows -> {(node, uid): [Transfer]}; prints expansion stats."""
    transfers = {}
    n_rows = n_pairs = n_packets = n_zero = self_total = floor_max = 0
    for n, rows in ops.items():
        grows = {r.uid: r for r in graph[n]}
        for o in rows:
            if o.kind != "COMM":
                continue
            tr, self_bytes = expand_comm(n, o, grows[o.uid], bpp)
            transfers[(n, o.uid)] = tr
            n_rows += 1
            n_pairs += len(tr)
            n_packets += sum(t.k for t in tr)
            self_total += self_bytes
            if o.op == "AllToAll":
                n_zero += len(o.group) - len(tr) - (1 if self_bytes else 0)
                loss = o.network_data - sum(t.bytes for t in tr)
                assert loss == 0, f"{o.uid}: a2a byte accounting off by {loss}"
                floor_max = max(floor_max, loss)
    print(f"[expand] {n_rows} COMM rows -> {n_pairs} transfers, {n_packets} packets (bpp={bpp}); "
          f"a2a self-share excluded {self_total} B, floor-loss max {floor_max} B; "
          f"zero-split pairs skipped {n_zero}")
    if n_packets > 100_000:
        est_mb = 0.6 * n_packets ** 1.74 / 1e6  # calibrated: 11 MB @ bpp=65536, 958 MB @ bpp=4096
        print(f"[expand] WARNING: {n_packets:,} packets -> DAG file will be ~{est_mb:,.0f} MB "
              "and parsing it will need several GB of RAM; consider a larger bpp "
              "(or the deferred range-syntax feature)")
    return transfers


# --- Step 4: DAG emission ----------------------------------------------------

def compute_cycles(o: Op, mac_rate: int, elem_rate: int) -> int:
    """v1 trivial compute-time model (replaceable by a real unit model later).
    Matmul-like ops scale with recorded MACs; Add/Sum with input element count."""
    if o.op in ("Add", "Sum"):
        first = ast.literal_eval(re.findall(r"\[[^\]]*\]", o.dims)[0])
        return max(1, math.ceil(math.prod(first) / elem_rate))
    return max(1, math.ceil(o.macs / mac_rate))


def emit_dag(ops: dict, deps: dict, transfers: dict, out_path: str, mac_rate: int, elem_rate: int, header: str = "") -> None:
    """Emits the dependency DAG (OP/DEP lines) + static validation."""
    op_map = {(n, o.uid): o for n, rows in ops.items() for o in rows}
    n_nodes = len(ops)

    def transfer_uid(n: int, u: str, t: Transfer, i: int) -> str:
        base = f"{u}@n{n}_d{t.dst}"
        return base if t.k == 1 else f"{base}#{i}"

    contracted = {}

    def contract(p) -> set:
        """Kept (non-NOOP) predecessors of op p, with NOOP chains bypassed."""
        if p not in contracted:
            out, seen, stack = set(), set(), list(deps.get(p, ()))
            while stack:
                q = stack.pop()
                if q in seen:
                    continue
                seen.add(q)
                if op_map[q].kind == "NOOP":
                    stack.extend(deps.get(q, ()))
                else:
                    out.add(q)
            contracted[p] = out
        return contracted[p]

    def resolve(c: int, p) -> set:
        """DAG uids a consumer on node c must wait on, for kept pred op p=(n, uid)."""
        n, u = p
        o = op_map[p]
        if o.kind == "COMP":
            assert n == c, f"{p}: COMPUTE op consumed cross-node by node {c} (no collective)"
            return {f"{u}@n{n}"}
        incoming = [t for t in transfers[(n, u)] if t.dst == c]
        if incoming:                                # collective transfer arriving at c
            t = incoming[0]
            return {transfer_uid(n, u, t, i) for i in range(t.k)}
        assert n == c, f"no transfer from collective {p} to consumer node {c}"
        out = set()
        if o.op == "AllReduce" and len(o.group) > 1:  # local output needs prev's ring transfer
            prev = o.group[o.group.index(n) - 1]
            inc = [t for t in transfers[(prev, u)] if t.dst == c]
            assert len(inc) == 1, f"{p}: ring transfer from prev {prev} to {c} missing"
            out |= {transfer_uid(prev, u, inc[0], i) for i in range(inc[0].k)}
        for q in contract(p):                       # + local contribution readiness
            out |= resolve(c, q)
        return out

    dag_ops, dag_deps = {}, {}
    gates = {}                                      # barrier uid -> {"preds": set()}
    pending = {n: set() for n in ops}               # latest gate uid per node (strict barriers)
    last_kept = {n: set() for n in ops}

    def add_op(uid: str, spec: tuple) -> None:
        assert uid not in dag_ops, f"duplicate dag op {uid}"
        dag_ops[uid] = spec
        dag_deps[uid] = set()

    for n in sorted(ops):
        for o in ops[n]:
            if o.kind == "NOOP":
                continue
            if o.kind == "BARRIER":
                gate = gates.setdefault(o.uid, {"preds": set()})
                gate["preds"] |= pending[n]         # consecutive barriers stay ordered
                gate["preds"] |= last_kept[n]       # this node's pre-barrier ops
                pending[n] = {o.uid}
                continue
            if o.kind == "COMP":
                uid = f"{o.uid}@n{n}"
                add_op(uid, ("COMPUTE", compute_cycles(o, mac_rate, elem_rate)))
                uids = {uid}
            else:                                   # COMM row -> its transfer ops
                uids = set()
                for t in transfers[(n, o.uid)]:
                    for i in range(t.k):
                        uid = transfer_uid(n, o.uid, t, i)
                        add_op(uid, ("COMM", t.src, t.dst))
                        uids.add(uid)
            preds = set()
            for q in contract((n, o.uid)):
                preds |= resolve(n, q)
            preds |= pending[n]                     # every op after a barrier waits on its gate
            for uid in uids:
                dag_deps[uid] |= preds - {uid}
            if uids:
                last_kept[n] = uids

    for gu, gw in gates.items():
        add_op(gu, ("BARRIER",))
        dag_deps[gu] = gw["preds"]

    # static validation: referential integrity, endpoint range, acyclicity
    valid = set(dag_ops)
    for uid, preds in dag_deps.items():
        assert preds <= valid, f"{uid}: unknown preds {sorted(preds - valid)[:3]}"
        if dag_ops[uid][0] == "COMM":
            _, s, d = dag_ops[uid]
            assert 0 <= s < n_nodes and 0 <= d < n_nodes, f"{uid}: endpoint out of range"
    indeg = {u: len(p) for u, p in dag_deps.items()}
    succ = {u: [] for u in dag_ops}
    for u, preds in dag_deps.items():
        for p in preds:
            succ[p].append(u)
    stack = [u for u, d in indeg.items() if d == 0]
    seen = 0
    while stack:
        u = stack.pop()
        seen += 1
        for v in succ[u]:
            indeg[v] -= 1
            if indeg[v] == 0:
                stack.append(v)
    assert seen == len(dag_ops), f"DAG has a cycle ({len(dag_ops) - seen} ops trapped)"

    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)
    kinds = {}
    with open(out_path, "w") as fh:
        fh.write(f"# generated by node_schedule.py - nodes={n_nodes} {header}\n")
        fh.write("# OP <uid> COMM <src> <dst> | OP <uid> COMPUTE <cycles> | "
                 "OP <uid> BARRIER ; DEP <uid> <pred...>\n")
        for uid, spec in dag_ops.items():
            kinds[spec[0]] = kinds.get(spec[0], 0) + 1
            if spec[0] == "COMM":
                fh.write(f"OP {uid} COMM {spec[1]} {spec[2]}\n")
            elif spec[0] == "COMPUTE":
                fh.write(f"OP {uid} COMPUTE {spec[1]}\n")
            else:
                fh.write(f"OP {uid} BARRIER\n")
        for uid, preds in dag_deps.items():
            if preds:
                fh.write(f"DEP {uid} {' '.join(sorted(preds))}\n")
    print(f"[dag] {len(dag_ops)} ops (" +
          " ".join(f"{k}={v}" for k, v in sorted(kinds.items())) +
          f"), {sum(1 for p in dag_deps.values() if p)} DEP lines -> {out_path}")
    # Byte evidence is per logical transfer, not per packet; keep DAG semantics
    # unchanged while allowing an independent source-volume audit at bpp=0.
    with open(str(out_path) + '.transfers.jsonl', 'w') as stream:
        for (node, uid), flows in transfers.items():
            for flow in flows:
                stream.write(json.dumps(dict(uid=uid, src=node, dst=flow.dst,
                                             bytes=flow.bytes, packets=flow.k)) + '\n')


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--nodes_dir", default="../../wse-workload-generator/output/nodes/decode")
    ap.add_argument("--graph_dir", default="../../wse-workload-generator/output/graph")
    ap.add_argument("--iter", default="decode0")
    ap.add_argument("--bytes_per_packet", type=int, default=0, help="0 = one packet per pair (k=1); else k = ceil(bytes/bpp) packets")
    ap.add_argument("--mac_rate", type=int, default=1024, help="placeholder: MACs per cycle for matmul-like COMPUTE ops")
    ap.add_argument("--elem_rate", type=int, default=64, help="placeholder: elements per cycle for Add/Sum COMPUTE ops")
    ap.add_argument("--out", default=None)
    args = ap.parse_args()

    nodes = load_nodes(args.nodes_dir, args.iter)
    graph = load_graph(args.graph_dir, args.iter)
    print(f"[nodes] {len(nodes)} files, {sum(len(v) for v in nodes.values())} rows ({args.iter})")
    print(f"[graph] {len(graph)} files, {sum(len(v) for v in graph.values())} rows ({args.iter})")
    validate(nodes, graph)

    ops = join_ops(nodes)
    kinds = {}
    for rows in ops.values():
        for o in rows:
            kinds[o.kind] = kinds.get(o.kind, 0) + 1
    print("[ops] " + " ".join(f"{k}={v}" for k, v in sorted(kinds.items())))
    _, deps = build_edges(graph)
    transfers = expand_all(ops, graph, args.bytes_per_packet)
    out = args.out or f"dag/wafer{len(nodes)}_{args.iter}.dag"
    emit_dag(ops, deps, transfers, out, args.mac_rate, args.elem_rate, header=f"iter={args.iter} bpp={args.bytes_per_packet} mac_rate={args.mac_rate} elem_rate={args.elem_rate}")


if __name__ == "__main__":
    main()
