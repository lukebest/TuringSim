# Validates a TraceProtocol trace_timing file against its DAG:
# dependency timing (succ.fire >= pred.end), COMPUTE durations,
# COMM endpoints + hop lower bound (when the graph file is given),
# BARRIER zero-duration, root firing, and statistics-file consistency.
# Copied from integration/node_level/tests/protocol/check_trace_timing.py
# (core-level copy; adds the optional graph argument for the hop bound).
import sys
import glob
import os


def parse_dag(path):
    ops = {}   # uid -> (type, src, dst, cycles)
    deps = {}  # uid -> [pred uid, ...]
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith('#'):
                continue
            t = line.split()
            if t[0] == 'OP':
                if t[2] == 'COMM':
                    ops[t[1]] = ('COMM', int(t[3]), int(t[4]), 0)
                elif t[2] == 'COMPUTE':
                    ops[t[1]] = ('COMPUTE', -1, -1, int(t[3]))
                else:
                    ops[t[1]] = ('BARRIER', -1, -1, 0)
            elif t[0] == 'DEP':
                deps[t[1]] = t[2:]
    return ops, deps


def parse_timing(path):
    rows = {}  # uid -> (type, src, dst, fire, end)
    with open(path) as f:
        next(f)  # header
        for line in f:
            t = line.split()
            rows[t[0]] = (t[1], int(t[2]), int(t[3]), int(t[4]), int(t[5]))
    return rows


def parse_positions(graph_path):
    pos = {}
    with open(graph_path) as f:
        for line in f:
            t = line.split()
            if t and t[0] == 'NodeLine':
                pos[int(t[1])] = (int(t[2]), int(t[3]))
    return pos


def main(results_dir, dag_path, selector='', graph_path=None):
    stem = os.path.splitext(os.path.basename(dag_path))[0]
    timing_file = glob.glob(os.path.join(results_dir, f'trace_timing_*{stem}*{selector}*'))[0]
    stats_file = glob.glob(os.path.join(results_dir, f'statistics_*{stem}*{selector}*'))[0]
    ops, deps = parse_dag(dag_path)
    rows = parse_timing(timing_file)
    pos = parse_positions(graph_path) if graph_path else {}
    errors = []

    if set(rows) != set(ops):
        errors.append(f"op set mismatch: {len(ops)} in DAG, {len(rows)} in timing")

    for uid, (ty, src, dst, cyc) in ops.items():
        if uid not in rows:
            continue
        rty, rsrc, rdst, fire, end = rows[uid]
        if rty != ty or rsrc != src or rdst != dst:
            errors.append(f"{uid}: row {rty},{rsrc},{rdst} != DAG {ty},{src},{dst}")
        if fire < 0 or end < fire:
            errors.append(f"{uid}: bad timing fire={fire} end={end}")
        if ty == 'COMPUTE' and end - fire != cyc:
            errors.append(f"{uid}: COMPUTE took {end-fire} cycles, DAG says {cyc}")
        if ty == 'BARRIER' and end != fire:
            errors.append(f"{uid}: BARRIER took {end-fire} cycles, must be 0")
        if ty == 'COMM' and pos and src in pos and dst in pos:
            h = abs(pos[src][0] - pos[dst][0]) + abs(pos[src][1] - pos[dst][1])
            if end - fire < h + 1:      # no-contention model: end = fire + hops + 1
                errors.append(f"{uid}: COMM {src}->{dst} took {end-fire} cycles, "
                              f"shorter than hop bound {h}+1")

    n_edges = 0
    for uid, preds in deps.items():
        fire = rows[uid][3]
        for p in preds:
            n_edges += 1
            pend = rows[p][4]
            if fire < pend:
                errors.append(f"DEP violated: {uid} fired @{fire} but {p} ends @{pend}")

    for uid in ops:
        if uid not in deps and rows[uid][3] != 0:
            errors.append(f"root {uid} fired at {rows[uid][3]}, expected 0")

    stats = dict(line.split() for line in open(stats_file))
    n_comm = sum(1 for o in ops.values() if o[0] == 'COMM')
    makespan = max(r[4] for r in rows.values()) + 1
    if int(stats['totalPackets']) != n_comm:
        errors.append(f"totalPackets {stats['totalPackets']} != {n_comm} COMM ops")
    if int(stats['deliveredPackets']) != n_comm:
        errors.append(f"deliveredPackets {stats['deliveredPackets']} != {n_comm}")
    if int(stats['totalCycles']) != makespan:
        errors.append(f"totalCycles {stats['totalCycles']} != max(end)+1 = {makespan}")

    print(f"checked {len(ops)} ops, {n_edges} dependency edges, makespan {makespan} cycles")
    print(f"avgNetworkLatency {stats['averageNetworkLatency']}, "
          f"maxNetworkLatency {stats['maxNetworkLatency']}, "
          f"avgInjectionDelay {stats['averageInjectionDelay']}, "
          f"avgDeflections {stats['averageDeflections']}")
    if errors:
        print(f"\n{len(errors)} ERRORS:")
        for e in errors[:20]:
            print(" ", e)
        sys.exit(1)
    print("ALL CHECKS PASSED")


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2],
         sys.argv[3] if len(sys.argv[3:]) > 0 else '',
         sys.argv[4] if len(sys.argv[4:]) > 0 else None)