"""Independent structural checker for generated .dag files (no adapter imports).

Usage: python tests/verify_dag.py dag/wafer56_decode0.dag
"""
import re
import sys
from collections import defaultdict


def main(path: str) -> int:
    ops, deps, order = {}, {}, []
    n_nodes = None
    with open(path) as fh:
        for ln, line in enumerate(fh, 1):
            line = line.strip()
            if not line:
                continue
            if line.startswith("#"):
                m = re.search(r"nodes=(\d+)", line)
                if m:
                    n_nodes = int(m.group(1))
                continue
            f = line.split()
            if f[0] == "OP":
                uid = f[1]
                assert uid not in ops, f"L{ln}: duplicate OP {uid}"
                if f[2] == "COMM":
                    assert len(f) == 5, f"L{ln}: bad COMM line"
                    ops[uid] = ("COMM", int(f[3]), int(f[4]))
                elif f[2] == "COMPUTE":
                    assert len(f) == 4, f"L{ln}: bad COMPUTE line"
                    ops[uid] = ("COMPUTE", int(f[3]))
                elif f[2] == "BARRIER":
                    assert len(f) == 3, f"L{ln}: bad BARRIER line"
                    ops[uid] = ("BARRIER",)
                else:
                    raise AssertionError(f"L{ln}: unknown op kind {f[2]}")
                order.append(uid)
            elif f[0] == "DEP":
                assert f[1] not in deps, f"L{ln}: duplicate DEP {f[1]}"
                deps[f[1]] = set(f[2:])
            else:
                raise AssertionError(f"L{ln}: unknown line: {line[:40]}")
    assert n_nodes, "header with nodes=N missing"

    # referential integrity + no self-deps
    ops_keys = set(ops)  # hoist: rebuilding set(ops) per DEP line is O(edges x ops)
    for uid, preds in deps.items():
        assert uid in ops, f"DEP for unknown op {uid}"
        unknown = preds - ops_keys
        assert not unknown, f"{uid}: unknown preds {sorted(unknown)[:3]}"
        assert uid not in preds, f"{uid}: self-dependency"

    # per-op checks
    uid_re = re.compile(r"^(?P<base>.+)@n(?P<src>\d+)_d(?P<dst>\d+)(?:#(?P<i>\d+))?$")
    packets = defaultdict(list)
    for uid, spec in ops.items():
        if spec[0] == "COMM":
            _, s, d = spec
            assert 0 <= s < n_nodes and 0 <= d < n_nodes, f"{uid}: endpoint out of range"
            m = uid_re.match(uid)
            assert m, f"{uid}: COMM uid does not match <base>@n<src>_d<dst>[#i]"
            assert int(m.group("src")) == s and int(m.group("dst")) == d, \
                f"{uid}: uid endpoints disagree with columns ({s},{d})"
            base = f"{m.group('base')}@n{s}_d{d}"
            packets[(base, s, d)].append(uid)
        elif spec[0] == "COMPUTE":
            assert spec[1] >= 1, f"{uid}: cycles < 1"
            assert re.search(r"@n\d+$", uid), f"{uid}: COMPUTE uid missing @n suffix"
        else:
            assert "@" not in uid, f"{uid}: BARRIER uid should be bare"

    # packet groups: k>1 -> full #0..#k-1 set, identical preds and spec
    for (base, s, d), uids in packets.items():
        idx = sorted(int(uid_re.match(u).group("i") or -1) for u in uids)
        if len(uids) == 1:
            assert idx == [-1], f"{base}: single packet must have no #i suffix"
            continue
        assert idx == list(range(len(uids))), f"{base}: packet indices {idx} not 0..k-1"
        sigs = {(ops[u], frozenset(deps.get(u, ()))) for u in uids}
        assert len(sigs) == 1, f"{base}: packets differ in spec or preds"

    # acyclicity + critical path (longest chain in ops)
    indeg = {u: 0 for u in ops}
    succ = defaultdict(list)
    for u, preds in deps.items():
        indeg[u] = len(preds)
        for p in preds:
            succ[p].append(u)
    stack = [u for u in ops if indeg[u] == 0]
    depth = {u: 1 for u in stack}
    seen = 0
    while stack:
        u = stack.pop()
        seen += 1
        for v in succ[u]:
            depth[v] = max(depth.get(v, 1), depth[u] + 1)
            indeg[v] -= 1
            if indeg[v] == 0:
                stack.append(v)
    assert seen == len(ops), f"CYCLE: {len(ops) - seen} ops trapped"

    kinds = defaultdict(int)
    for spec in ops.values():
        kinds[spec[0]] += 1
    roots = [u for u in ops if not deps.get(u)]
    fanin = max((len(p) for p in deps.values()), default=0)
    gates = {u: len(deps.get(u, ())) for u in ops if ops[u][0] == "BARRIER"}
    n_edges = sum(len(p) for p in deps.values())
    print(f"OK {path}")
    print(f"  ops={len(ops)} {dict(sorted(kinds.items()))} dep-edges={n_edges} roots={len(roots)}")
    print(f"  max-fan-in={fanin} critical-path={max(depth.values())} ops")
    print(f"  barriers={len(gates)} preds-per-gate={sorted(gates.values())}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
