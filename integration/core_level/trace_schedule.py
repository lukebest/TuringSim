"""Core-level adapter (D-C2): WSE stage-2 core traces -> TraceProtocol DAG.

Reads traces/<phase>/node_<N>/<iter>/core_<C>.csv (one instruction per line:
"<gid> <OPCODE> <args...> [dep_ids]\\t\\t;<comment>") and emits the OP/DEP DAG
consumed by TraceProtocol, per CORE_INTEGRATION_PLAN.md section 5:

  READ/WRITE/COPY/MULTICAST -> COMM ops. Endpoints are the global bank/core
    ids, which ARE the NoC node ids (co-located core+bank pairs). Only exact
    self-transfers are dropped (bank i <-> core i = the same NoC node, zero
    hops): dropped + edge-contracted (dependents inherit their preds).
    Zero-byte transfers are likewise dropped + edge-contracted; negative
    transfer sizes are invalid.
  GEMM/ADD -> COMPUTE ops (trivial dims-based model: --gemm_rate MACs/cycle,
    --elem_rate elements/cycle).
  BARRIER -> zero-duration gate op per (hash, occurrence); the o-th occurrence
    of a hash binds the o-th occurrence on every participating core.

Dependency model (barrier-ordered DMA, user decision 2026-09-22):
  COMM ops:    dep_ids + the core's most recent barrier gate. Comm ops are NOT
               chained to each other. The simulator FIFO preserves issue order,
               but currently admits up to one packet per free direction/cycle
               (known mismatch with the intended 1/source/cycle DMA model).
  COMPUTE ops: dep_ids + the previous COMPUTE in the same barrier segment
               (in-order core; the gate orders across segments) + last gate.
  Gate preds:  every op each participating core emitted since its previous
               barrier (dropped ops contribute their resolved preds), plus
               that core's previous gate (consecutive barriers stay ordered).

DAG uids: "c{core}_i{gid}" per instruction, "_d{dst}" per multicast fan-out,
"#{i}" per bpp packet, "b_{hash}_{occ}" per gate. (core, gid) is the join key
back to the trace comment (WG op uid) for per-op metrics.

Scale path: bytes_per_packet=0 uses a two-pass, one-core-at-a-time converter.
Regular OP/DEP lines and barrier contributions are spooled to disk, and a
compact gate-only graph preserves cycle detection. Positive packet sizes keep
the legacy materializing path until packet-range encoding is designed.
"""
import argparse
from array import array
import ctypes
import gc
import heapq
import math
import os
import re
import shutil
import struct
import sys
import tempfile
import time
from collections import defaultdict
from pathlib import Path

COMM_OPS = ("READ", "WRITE", "COPY", "MULTICAST")
COMPUTE_OPS = ("GEMM", "ADD")
KNOWN_OPS = COMM_OPS + COMPUTE_OPS + ("BARRIER",)

_DEP_RE = re.compile(r"\[([\d\s]*)\]\s*$")


# ------------------------------------------------------------------ parsing


def iter_trace_file(path):
    """Yield one core's ``(gid, opcode, args, deps)`` instructions.

    Trace comments are intentionally discarded.  DAG ids use (core, gid), and
    retaining hundreds of millions of otherwise-unused comment strings caused
    avoidable memory pressure on large inputs.
    """
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            line = line.strip()
            if not line:
                continue
            main = line.split(";", 1)[0].strip()
            if not main:
                continue
            deps = []
            m = _DEP_RE.search(main)
            if m:
                deps = [int(x) for x in m.group(1).split()]
                main = main[:m.start()].strip()
            f = main.split()
            if len(f) < 2:
                sys.exit(f"ERROR: {path}: cannot parse line: {line[:60]}")
            yield int(f[0]), f[1], f[2:], deps


def parse_trace_file(path):
    """One core's trace file -> materialized instruction list (legacy path)."""
    return list(iter_trace_file(path))


def discover_trace_files(traces_dir, iteration, cores_per_node, num_nodes):
    """Validate and return one trace path for every configured core.

    Empty files are valid empty cores, but missing, duplicate, malformed, and
    out-of-range node/core names are rejected. Validate the entire layout
    before parsing so a partial stage-2 export can never become a partial DAG.
    """
    root = Path(traces_dir)
    if not root.is_dir():
        sys.exit(f"ERROR: trace directory not found: {traces_dir}")

    node_dirs = {}
    problems = []
    for path in sorted(root.glob("node_*")):
        match = re.fullmatch(r"node_(\d+)", path.name)
        if not path.is_dir() or match is None:
            problems.append(f"malformed node entry {path.name!r}")
            continue
        node = int(match.group(1))
        if node in node_dirs:
            problems.append(
                f"duplicate node id {node} ({node_dirs[node].name!r}, {path.name!r})")
            continue
        node_dirs[node] = path

    expected_nodes = set(range(num_nodes))
    missing_nodes = sorted(expected_nodes - set(node_dirs))
    extra_nodes = sorted(set(node_dirs) - expected_nodes)
    if missing_nodes:
        problems.append(f"missing node ids {missing_nodes}")
    if extra_nodes:
        problems.append(f"unexpected node ids {extra_nodes}")

    core_files = {}
    expected_cores = set(range(cores_per_node))
    for node in sorted(expected_nodes & set(node_dirs)):
        idir = node_dirs[node] / iteration
        if not idir.is_dir():
            problems.append(f"node {node}: iteration '{iteration}' not found: {idir}")
            continue

        found = {}
        malformed = []
        duplicates = []
        for path in sorted(idir.iterdir()):
            match = re.fullmatch(r"core_(\d+)\.csv", path.name)
            if not path.is_file() or match is None:
                malformed.append(path.name)
                continue
            core_local = int(match.group(1))
            if core_local in found:
                duplicates.append(core_local)
                continue
            found[core_local] = path

        missing_cores = sorted(expected_cores - set(found))
        extra_cores = sorted(set(found) - expected_cores)
        details = []
        if missing_cores:
            details.append(f"missing core ids {missing_cores}")
        if extra_cores:
            details.append(f"unexpected core ids {extra_cores}")
        if duplicates:
            details.append(f"duplicate core ids {sorted(set(duplicates))}")
        if malformed:
            details.append(f"malformed core entries {malformed}")
        if details:
            problems.append(f"node {node}: " + ", ".join(details))

        for core_local in sorted(expected_cores & set(found)):
            core_global = node * cores_per_node + core_local
            core_files[core_global] = found[core_local]

    if problems:
        sys.exit("ERROR: invalid core trace layout:\n  - " +
                 "\n  - ".join(problems))

    return dict(sorted(core_files.items()))


def load_traces(traces_dir, iteration, cores_per_node, num_nodes):
    """Load all validated traces for the legacy packetized adapter path."""
    core_files = discover_trace_files(
        traces_dir, iteration, cores_per_node, num_nodes)

    return {core: parse_trace_file(path) for core, path in core_files.items()}


# ------------------------------------------------------------- compute model


def compute_cycles(op, args, gemm_rate, elem_rate):
    """Trivial v1 model (replaceable): dims from the trace instruction."""
    if op == "GEMM":
        if len(args) != 3:
            sys.exit(f"ERROR: GEMM needs M K N, got {args}")
        m, k, n = (int(x) for x in args)
        if min(m, k, n) < 0:
            sys.exit(f"ERROR: GEMM dimensions must be non-negative, got {args}")
        return max(1, math.ceil(m * k * n / gemm_rate))
    dims = [int(x) for x in args]          # ADD dims...
    if not dims:
        sys.exit(f"ERROR: ADD needs dims, got {args}")
    if any(dim < 0 for dim in dims):
        sys.exit(f"ERROR: ADD dimensions must be non-negative, got {args}")
    return max(1, math.ceil(math.prod(dims) / elem_rate))


def _n_packets(size, bpp):
    """Return the packet count for an already-validated transfer size."""
    if size < 0 or bpp < 0:
        raise ValueError("size and bytes_per_packet must be non-negative")
    if size == 0:
        return 0
    return 1 if bpp == 0 else math.ceil(size / bpp)


def _transfer_size(op, value, args):
    size = int(value)
    if size < 0:
        sys.exit(f"ERROR: {op} transfer size must be non-negative, got {args}")
    return size


def _transfers(core, op, args):
    """Return (transfers, drop_reason) for one comm instruction.

    Self-transfer = src == dst (bank i <-> core i sit on the same NoC node).
    Zero-byte instructions and self-transfers are dropped and edge-contracted.
    Everything else is kept - intra- and inter-WSE-node alike (full fidelity).
    """
    if op == "READ":
        if len(args) != 2:
            sys.exit(f"ERROR: READ needs bank size, got {args}")
        bank, size = int(args[0]), _transfer_size(op, args[1], args)
        if size == 0:
            return [], "zero"
        return ([], "self") if bank == core else ([(bank, core, size)], None)
    if op == "WRITE":
        if len(args) != 2:
            sys.exit(f"ERROR: WRITE needs bank size, got {args}")
        bank, size = int(args[0]), _transfer_size(op, args[1], args)
        if size == 0:
            return [], "zero"
        return ([], "self") if bank == core else ([(core, bank, size)], None)
    if op == "COPY":
        if len(args) != 3:
            sys.exit(f"ERROR: COPY needs src dst size, got {args}")
        s, d = int(args[0]), int(args[1])
        size = _transfer_size(op, args[2], args)
        if size == 0:
            return [], "zero"
        return ([], "self") if s == d else ([(s, d, size)], None)
    if op == "MULTICAST":
        if len(args) < 3:
            sys.exit(f"ERROR: MULTICAST needs src dsts... size, got {args}")
        s, size = int(args[0]), _transfer_size(op, args[-1], args)
        if size == 0:
            return [], "zero"
        transfers = [(s, int(d), size) for d in args[1:-1] if int(d) != s]
        return (transfers, None) if transfers else ([], "self")
    sys.exit(f"ERROR: unknown comm opcode {op!r}")


# ------------------------------------------------------------------- build


def build_dag(cores, num_units, cores_per_node, bpp, gemm_rate, elem_rate):
    """Traces -> (op_order, ops, deps, stats). See module docstring for the
    dependency model. ops: uid -> ("COMM", s, d) | ("COMPUTE", c) | ("BARRIER",)
    deps: uid -> set of pred uids; op_order: deterministic emission order."""
    t0 = time.perf_counter()
    ops, deps, op_order = {}, {}, []

    def add_op(uid, spec):
        if uid in ops:
            sys.exit(f"ERROR: duplicate dag op {uid}")
        ops[uid] = spec
        op_order.append(uid)
        deps[uid] = set()

    gates, gate_order, gate_cores = {}, [], {}
    stats = defaultdict(int)
    stats["drop"] = defaultdict(int)
    stats["drop_zero"] = defaultdict(int)
    max_segment = 0
    packets_per_src_node = defaultdict(int)

    # barrier occurrence audit: every core carrying a hash must carry it the
    # same number of times, else the (hash, occurrence) binding is ambiguous
    hash_per_core = defaultdict(dict)          # hash -> {core: count}
    for c, instrs in cores.items():
        cnt = defaultdict(int)
        for gid, op, args, _ in instrs:
            if op == "BARRIER":
                cnt[args[0]] += 1
        for h, n in cnt.items():
            hash_per_core[h][c] = n
    for h, per_core in sorted(hash_per_core.items()):
        if len(set(per_core.values())) > 1:
            sys.exit(f"ERROR: barrier hash {h} has inconsistent occurrence counts "
                     f"across cores: {dict(sorted(per_core.items()))}")
    print(f"[build] occurrence audit done: {len(hash_per_core):,} distinct hashes "
          f"({time.perf_counter() - t0:.1f}s)", flush=True)

    t_build = time.perf_counter()
    for c in sorted(cores):
        if c % 256 == 0:
            print(f"[build] core {c} ({time.perf_counter() - t_build:.1f}s)", flush=True)
        instrs = cores[c]
        if [g for g, *_ in instrs] != list(range(len(instrs))):
            sys.exit(f"ERROR: core {c}: instruction ids are not contiguous from 0")
        emitted = {}                            # gid -> set of DAG uids it maps to
        pending_gate = None                     # this core's most recent gate
        last_compute = None                     # previous COMPUTE in the segment
        segment = set()                         # ops emitted since the last barrier
        occ = defaultdict(int)                  # per-core hash occurrence counter

        for gid, op, args, dep_ids in instrs:
            stats[op] += 1
            if op not in KNOWN_OPS:
                sys.exit(f"ERROR: core {c} instr {gid}: unknown opcode {op!r}")
            base = set()
            for g in dep_ids:
                if g not in emitted:
                    sys.exit(f"ERROR: core {c} instr {gid}: dep on unknown instruction {g}")
                base |= emitted[g]
            if pending_gate:
                base.add(pending_gate)

            if op == "BARRIER":
                h = args[0]
                guid = f"b_{h}_{occ[h]}"
                occ[h] += 1
                if guid not in gates:
                    gates[guid] = set()
                    gate_order.append(guid)
                    gate_cores[guid] = set()
                contrib = segment | ({pending_gate} if pending_gate else set())
                gates[guid] |= contrib
                gate_cores[guid].add(c)
                max_segment = max(max_segment, len(segment))
                emitted[gid] = {guid}
                pending_gate = guid
                segment = set()
                last_compute = None
            elif op in COMPUTE_OPS:
                uid = f"c{c}_i{gid}"
                add_op(uid, ("COMPUTE", compute_cycles(op, args, gemm_rate, elem_rate)))
                preds = base | ({last_compute} if last_compute else set())
                deps[uid] |= preds
                emitted[gid] = {uid}
                segment.add(uid)
                last_compute = uid
            else:                               # COMM instruction
                trs, drop_reason = _transfers(c, op, args)
                if not trs:                     # zero/self transfer: drop + contract
                    stats["drop" if drop_reason == "self" else "drop_zero"][op] += 1
                    emitted[gid] = set(base)
                    segment |= base
                    continue
                uids = set()
                for s, d, size in trs:
                    k = _n_packets(size, bpp)
                    for i in range(k):
                        uid = f"c{c}_i{gid}"
                        if op == "MULTICAST":
                            uid += f"_d{d}"
                        if k > 1:
                            uid += f"#{i}"
                        if not (0 <= s < num_units and 0 <= d < num_units):
                            sys.exit(f"ERROR: core {c} instr {gid}: endpoint out of range "
                                     f"({s} -> {d}, num_units={num_units})")
                        add_op(uid, ("COMM", s, d))
                        deps[uid] |= base       # all k packets share the preds
                        uids.add(uid)
                        stats["packets"] += 1
                        packets_per_src_node[s // cores_per_node] += 1
                emitted[gid] = uids
                segment |= uids

    for guid in gate_order:
        add_op(guid, ("BARRIER",))
        deps[guid] = gates[guid]

    stats["gates"] = len(gate_order)
    stats["max_segment"] = max_segment
    parts = sorted(len(v) for v in gate_cores.values())
    stats["gate_participants_min"] = parts[0] if parts else 0
    stats["gate_participants_max"] = parts[-1] if parts else 0
    stats["gate_participants_median"] = parts[len(parts) // 2] if parts else 0
    stats["packets_per_src_node"] = packets_per_src_node
    print(f"[build] done: {len(op_order):,} ops ({time.perf_counter() - t_build:.1f}s)",
          flush=True)
    return op_order, ops, deps, stats


# --------------------------------------------------------------- validation


def validate_dag(op_order, ops, deps, num_units):
    """Referential integrity + acyclicity. Fails loudly."""
    t0 = time.perf_counter()
    for uid in op_order:
        # membership check per pred - NOT `deps[uid] - ops.keys()`, which
        # iterates all 1.4M dict keys per op (set - dict_keys) -> O(V^2)
        for p in deps[uid]:
            if p not in ops:
                sys.exit(f"ERROR: {uid}: unknown pred {p}")
    indeg = {u: len(deps[u]) for u in op_order}
    succ = defaultdict(list)
    for u in op_order:
        for p in deps[u]:
            succ[p].append(u)
    stack = [u for u in op_order if indeg[u] == 0]
    seen = 0
    while stack:
        u = stack.pop()
        seen += 1
        for v in succ[u]:
            indeg[v] -= 1
            if indeg[v] == 0:
                stack.append(v)
    if seen != len(op_order):
        sys.exit(f"ERROR: DAG has a cycle ({len(op_order) - seen} ops trapped)")
    print(f"[validate] referential + acyclicity done ({time.perf_counter() - t0:.1f}s)",
          flush=True)


# ------------------------------------------------------ streaming bpp=0 path


_EDGE = struct.Struct("=II")


def _scan_streaming_metadata(core_files, temp_dir, numeric_ids=False):
    """First pass: validate gids/barrier occurrences and make compact metadata.

    Gate identities are the only model-wide objects retained temporarily.  A
    per-core schedule lets the build pass use integer gate sequence numbers
    without retaining the gate dictionary.  The gate-order graph is spooled as
    fixed-width integer pairs for a compact cycle check after construction.
    """
    t0 = time.perf_counter()
    gate_index = {}
    gate_uids = []
    gate_participants = array("I")
    expected_hash_counts = {}
    schedules = {}
    edge_path = temp_dir / "gate_edges.bin"
    n_instr = 0
    regular_count = 0

    with open(edge_path, "wb") as edge_fh:
        for core, trace_path in core_files.items():
            schedule_path = temp_dir / f"barriers_{core}.tsv"
            schedules[core] = schedule_path
            occurrences = defaultdict(int)
            previous_gate = None
            expected_gid = 0
            with open(schedule_path, "w", encoding="utf-8", newline="\n") as schedule:
                for gid, op, args, _ in iter_trace_file(trace_path):
                    if gid != expected_gid:
                        sys.exit(f"ERROR: core {core}: instruction ids are not "
                                 "contiguous from 0")
                    expected_gid += 1
                    n_instr += 1
                    if numeric_ids:
                        if op in COMPUTE_OPS:
                            regular_count += 1
                        elif op in COMM_OPS:
                            regular_count += len(_transfers(core, op, args)[0])
                    if op != "BARRIER":
                        continue
                    if len(args) != 1:
                        sys.exit(f"ERROR: core {core} instr {gid}: BARRIER needs hash, "
                                 f"got {args}")
                    barrier_hash = args[0]
                    occurrence = occurrences[barrier_hash]
                    occurrences[barrier_hash] += 1
                    guid = f"b_{barrier_hash}_{occurrence}"
                    sequence = gate_index.get(guid)
                    if sequence is None:
                        sequence = len(gate_uids)
                        if sequence >= 2 ** 32:
                            sys.exit("ERROR: more than 2^32 barrier gates are unsupported")
                        gate_index[guid] = sequence
                        gate_uids.append(guid)
                        gate_participants.append(0)
                    gate_participants[sequence] += 1
                    schedule.write(f"{gid}\t{sequence}\n")
                    if previous_gate is not None:
                        edge_fh.write(_EDGE.pack(previous_gate, sequence))
                    previous_gate = sequence

            for barrier_hash, count in occurrences.items():
                previous = expected_hash_counts.get(barrier_hash)
                if previous is None:
                    expected_hash_counts[barrier_hash] = (count, core)
                elif previous[0] != count:
                    sys.exit(
                        f"ERROR: barrier hash {barrier_hash} has inconsistent "
                        f"occurrence counts across cores: core {previous[1]} has "
                        f"{previous[0]}, core {core} has {count}")

    gate_order_path = temp_dir / "gate_order.txt"
    with open(gate_order_path, "w", encoding="utf-8", newline="\n") as gate_order:
        for uid in gate_uids:
            gate_order.write(uid + "\n")

    histogram = [0] * (len(core_files) + 1)
    for count in gate_participants:
        histogram[count] += 1
    gate_count = len(gate_uids)
    if gate_count:
        participant_min = next(i for i, n in enumerate(histogram) if n)
        participant_max = len(histogram) - 1 - next(
            i for i, n in enumerate(reversed(histogram)) if n)
        target = gate_count // 2
        cumulative = 0
        participant_median = 0
        for participant_median, count in enumerate(histogram):
            cumulative += count
            if cumulative > target:
                break
    else:
        participant_min = participant_median = participant_max = 0

    distinct_hashes = len(expected_hash_counts)
    del gate_index, gate_uids, gate_participants, expected_hash_counts
    gc.collect()
    return {
        "schedules": schedules,
        "edge_path": edge_path,
        "gate_order_path": gate_order_path,
        "gate_count": gate_count,
        "participant_min": participant_min,
        "participant_median": participant_median,
        "participant_max": participant_max,
        "instructions": n_instr,
        "seconds": time.perf_counter() - t0,
        "distinct_hashes": distinct_hashes,
        "regular_count": regular_count,
    }


def _iter_gate_edges(path, chunk_bytes=8 * 1024 * 1024):
    """Yield fixed-width gate edges from disk without Python tuple retention."""
    with open(path, "rb") as fh:
        remainder = b""
        while True:
            data = remainder + fh.read(chunk_bytes)
            if not data:
                break
            complete = len(data) - len(data) % _EDGE.size
            for edge in struct.iter_unpack("=II", data[:complete]):
                yield edge
            remainder = data[complete:]
        if remainder:
            sys.exit(f"ERROR: corrupt temporary gate-edge file {path}")


def _validate_gate_graph(edge_path, gate_count):
    """Compact Kahn check for the only cross-core cycle source: gates.

    All non-gate dependencies are checked as backward per-core references while
    streaming.  Therefore any possible cycle must also appear in the union of
    each core's consecutive-gate edges.
    """
    t0 = time.perf_counter()
    indegree = array("I", [0]) * gate_count
    outdegree = array("I", [0]) * gate_count
    edge_count = 0
    for source, destination in _iter_gate_edges(edge_path):
        if source >= gate_count or destination >= gate_count:
            sys.exit("ERROR: corrupt temporary gate edge")
        if indegree[destination] == 2 ** 32 - 1 or outdegree[source] == 2 ** 32 - 1:
            sys.exit("ERROR: too many dependencies on one barrier gate")
        indegree[destination] += 1
        outdegree[source] += 1
        edge_count += 1

    offsets = array("Q", [0]) * (gate_count + 1)
    running = 0
    for gate in range(gate_count):
        offsets[gate] = running
        running += outdegree[gate]
    offsets[gate_count] = running
    successors = array("I", [0]) * edge_count
    cursors = array("Q", offsets)
    for source, destination in _iter_gate_edges(edge_path):
        position = cursors[source]
        successors[position] = destination
        cursors[source] += 1
    del cursors, outdegree

    ready = array("I", (gate for gate, degree in enumerate(indegree)
                         if degree == 0))
    seen = 0
    while ready:
        gate = ready.pop()
        seen += 1
        for position in range(offsets[gate], offsets[gate + 1]):
            successor = successors[position]
            indegree[successor] -= 1
            if indegree[successor] == 0:
                ready.append(successor)
    if seen != gate_count:
        sys.exit(f"ERROR: DAG has a cycle ({gate_count - seen} barrier gates trapped)")
    return time.perf_counter() - t0


def _read_contribution(fh):
    line = fh.readline()
    if not line:
        return None
    sequence, predecessors = line.rstrip("\n").split("\t", 1)
    return int(sequence), predecessors


def _merge_contribution_batch(inputs, output):
    """Merge already-sorted per-core gate-contribution files by gate sequence."""
    handles = [open(path, encoding="utf-8") for path in inputs]
    try:
        heap = []
        for index, handle in enumerate(handles):
            record = _read_contribution(handle)
            if record is not None:
                heapq.heappush(heap, (record[0], index, record[1]))
        with open(output, "w", encoding="utf-8", newline="\n") as merged:
            while heap:
                sequence, index, predecessors = heapq.heappop(heap)
                merged.write(f"{sequence}\t{predecessors}\n")
                record = _read_contribution(handles[index])
                if record is not None:
                    heapq.heappush(heap, (record[0], index, record[1]))
    finally:
        for handle in handles:
            handle.close()


def _merge_contribution_runs(paths, temp_dir, max_open=64):
    """External merge with a bounded number of open files."""
    paths = list(paths)
    if not paths:
        empty = temp_dir / "gate_contributions_empty.tsv"
        empty.touch()
        return empty
    generation = 0
    while len(paths) > 1:
        merged_paths = []
        for batch_index, start in enumerate(range(0, len(paths), max_open)):
            batch = paths[start:start + max_open]
            output = temp_dir / f"gate_merge_{generation}_{batch_index}.tsv"
            _merge_contribution_batch(batch, output)
            merged_paths.append(output)
            for path in batch:
                path.unlink()
        paths = merged_paths
        generation += 1
    return paths[0]


def _materialize_gate_spools(merged_path, gate_order_path, gate_count,
                             gate_ops_path, gate_deps_path, numeric_base=None):
    """Reduce sorted per-core contributions one gate at a time."""
    n_dep_lines = 0
    n_edges = 0
    expected_sequence = 0
    current_sequence = None
    predecessors = set()

    with open(gate_order_path, encoding="utf-8") as gate_order, \
            open(gate_ops_path, "w", encoding="utf-8", newline="\n") as gate_ops, \
            open(gate_deps_path, "w", encoding="utf-8", newline="\n") as gate_deps:

        def flush_gate(sequence):
            nonlocal expected_sequence, n_dep_lines, n_edges, predecessors
            if sequence != expected_sequence:
                sys.exit(f"ERROR: internal gate merge expected sequence "
                         f"{expected_sequence}, found {sequence}")
            uid = gate_order.readline().rstrip("\n")
            if not uid:
                sys.exit("ERROR: internal gate order ended early")
            gate_ops.write(f"OP {uid} BARRIER\n")
            if predecessors:
                ordered = sorted(predecessors, key=(
                    (lambda token: token.rsplit(":", 1)[0])
                    if numeric_base is not None else None))
                if numeric_base is None:
                    gate_deps.write(f"DEP {uid} {' '.join(ordered)}\n")
                else:
                    # Tokens retain the original UID as their sort key. IDs
                    # were resolved while each contributing core was resident.
                    ids = [token.rsplit(":", 1)[1] for token in ordered]
                    gate_deps.write(f"DEPID {numeric_base + sequence} {' '.join(ids)}\n")
                n_dep_lines += 1
                n_edges += len(ordered)
            predecessors = set()
            expected_sequence += 1

        with open(merged_path, encoding="utf-8") as contributions:
            for line in contributions:
                sequence_text, predecessor_text = line.rstrip("\n").split("\t", 1)
                sequence = int(sequence_text)
                if current_sequence is None:
                    current_sequence = sequence
                elif sequence != current_sequence:
                    flush_gate(current_sequence)
                    current_sequence = sequence
                if predecessor_text:
                    predecessors.update(predecessor_text.split())
            if current_sequence is not None:
                flush_gate(current_sequence)

        if expected_sequence != gate_count:
            sys.exit(f"ERROR: internal gate merge produced {expected_sequence} of "
                     f"{gate_count} gates")
        if gate_order.readline():
            sys.exit("ERROR: internal gate order has unexpected entries")
    return n_dep_lines, n_edges


def _copy_file(source, destination):
    with open(source, "r", encoding="utf-8") as fh:
        shutil.copyfileobj(fh, destination, length=1024 * 1024)


def write_dag_streaming(out_path, core_files, iteration, num_units,
                        cores_per_node, gemm_rate, elem_rate, trace_bytes,
                        numeric_ids=False):
    """Bounded-memory bpp=0 conversion, with optional numeric dependencies."""
    out_path = Path(out_path)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    overall_start = time.perf_counter()

    with tempfile.TemporaryDirectory(prefix=".trace_schedule_",
                                     dir=out_path.parent) as temp_name:
        temp_dir = Path(temp_name)
        metadata = _scan_streaming_metadata(core_files, temp_dir, numeric_ids)
        if numeric_ids and metadata["regular_count"] + metadata["gate_count"] >= 2 ** 31:
            sys.exit("ERROR: too many DAG operations for signed integer IDs")
        print(f"[traces] {len(core_files)} cores, {metadata['instructions']:,} "
              f"instructions ({iteration}; {len(core_files) // cores_per_node} nodes x "
              f"{cores_per_node} cores = {num_units} units; "
              f"stream scan {metadata['seconds']:.1f}s)", flush=True)
        print(f"[build] occurrence audit done: {metadata['distinct_hashes']:,} "
              f"distinct hashes ({metadata['seconds']:.1f}s)", flush=True)

        regular_ops_path = temp_dir / "regular_ops.txt"
        regular_deps_path = temp_dir / "regular_deps.txt"
        contribution_paths = []
        stats = defaultdict(int)
        stats["drop"] = defaultdict(int)
        stats["drop_zero"] = defaultdict(int)
        packets_per_src_node = defaultdict(int)
        max_segment = 0
        regular_ops = regular_dep_lines = regular_edges = 0
        n_comm = n_comp = 0
        build_start = time.perf_counter()

        with open(regular_ops_path, "w", encoding="utf-8", newline="\n") as ops_fh, \
                open(regular_deps_path, "w", encoding="utf-8", newline="\n") as deps_fh:

            def emit_dependency(uid, predecessor_set):
                nonlocal regular_dep_lines, regular_edges
                if predecessor_set:
                    ordered = sorted(predecessor_set)
                    if numeric_ids:
                        ids = [str(core_ids[pred]) for pred in ordered]
                        deps_fh.write(f"DEPID {core_ids[uid]} {' '.join(ids)}\n")
                    else:
                        deps_fh.write(f"DEP {uid} {' '.join(ordered)}\n")
                    regular_dep_lines += 1
                    regular_edges += len(ordered)

            for core, trace_path in core_files.items():
                if core % 256 == 0:
                    print(f"[build] core {core} "
                          f"({time.perf_counter() - build_start:.1f}s)", flush=True)
                emitted = []
                # Only this core's instruction mapping is live. No model-wide
                # regular-operation name dictionary is constructed.
                core_ids = {}
                pending_gate = None
                last_compute = None
                segment = set()
                occurrences = defaultdict(int)
                gate_contributions = []

                with open(metadata["schedules"][core], encoding="utf-8") as schedule_fh:
                    schedule_record = _read_contribution(schedule_fh)
                    for gid, op, args, dep_ids in iter_trace_file(trace_path):
                        if gid != len(emitted):
                            sys.exit(f"ERROR: core {core}: instruction ids are not "
                                     "contiguous from 0")
                        stats[op] += 1
                        if op not in KNOWN_OPS:
                            sys.exit(f"ERROR: core {core} instr {gid}: unknown opcode {op!r}")
                        base = set()
                        for dependency_gid in dep_ids:
                            if not (0 <= dependency_gid < len(emitted)):
                                sys.exit(f"ERROR: core {core} instr {gid}: dep on unknown "
                                         f"instruction {dependency_gid}")
                            base.update(emitted[dependency_gid])
                        if pending_gate:
                            base.add(pending_gate)

                        if op == "BARRIER":
                            if len(args) != 1:
                                sys.exit(f"ERROR: core {core} instr {gid}: BARRIER needs "
                                         f"hash, got {args}")
                            if schedule_record is None or schedule_record[0] != gid:
                                sys.exit("ERROR: internal barrier schedule mismatch")
                            sequence = int(schedule_record[1])
                            schedule_record = _read_contribution(schedule_fh)
                            barrier_hash = args[0]
                            occurrence = occurrences[barrier_hash]
                            occurrences[barrier_hash] += 1
                            guid = f"b_{barrier_hash}_{occurrence}"
                            if numeric_ids:
                                core_ids[guid] = metadata["regular_count"] + sequence
                            contribution = segment | ({pending_gate} if pending_gate else set())
                            gate_contributions.append((sequence, contribution))
                            max_segment = max(max_segment, len(segment))
                            emitted.append((guid,))
                            pending_gate = guid
                            segment = set()
                            last_compute = None
                        elif op in COMPUTE_OPS:
                            uid = f"c{core}_i{gid}"
                            if numeric_ids:
                                core_ids[uid] = regular_ops
                            cycles = compute_cycles(op, args, gemm_rate, elem_rate)
                            ops_fh.write(f"OP {uid} COMPUTE {cycles}\n")
                            predecessors = base | ({last_compute} if last_compute else set())
                            emit_dependency(uid, predecessors)
                            emitted.append((uid,))
                            segment.add(uid)
                            last_compute = uid
                            regular_ops += 1
                            n_comp += 1
                        else:
                            transfers, drop_reason = _transfers(core, op, args)
                            if not transfers:
                                stats["drop" if drop_reason == "self" else
                                      "drop_zero"][op] += 1
                                emitted.append(tuple(base))
                                segment.update(base)
                                continue
                            uids = set()
                            for source, destination, size in transfers:
                                if _n_packets(size, 0) != 1:
                                    sys.exit("ERROR: internal bpp=0 packet accounting failure")
                                uid = f"c{core}_i{gid}"
                                if op == "MULTICAST":
                                    uid += f"_d{destination}"
                                if uid in uids:
                                    sys.exit(f"ERROR: duplicate dag op {uid}")
                                if not (0 <= source < num_units and
                                        0 <= destination < num_units):
                                    sys.exit(f"ERROR: core {core} instr {gid}: endpoint out of "
                                             f"range ({source} -> {destination}, "
                                             f"num_units={num_units})")
                                uids.add(uid)
                                if numeric_ids:
                                    core_ids[uid] = regular_ops
                                ops_fh.write(
                                    f"OP {uid} COMM {source} {destination}\n")
                                emit_dependency(uid, base)
                                segment.add(uid)
                                stats["packets"] += 1
                                packets_per_src_node[source // cores_per_node] += 1
                                regular_ops += 1
                                n_comm += 1
                            emitted.append(tuple(uids))

                    if schedule_record is not None:
                        sys.exit("ERROR: internal barrier schedule has extra entries")

                if gate_contributions:
                    gate_contributions.sort(key=lambda item: item[0])
                    contribution_path = temp_dir / f"gate_contrib_{core}.tsv"
                    with open(contribution_path, "w", encoding="utf-8",
                              newline="\n") as contribution_fh:
                        for sequence, predecessor_set in gate_contributions:
                            if numeric_ids:
                                predecessor_set = {
                                    f"{uid}:{core_ids[uid]}" for uid in predecessor_set}
                            contribution_fh.write(
                                f"{sequence}\t{' '.join(sorted(predecessor_set))}\n")
                    contribution_paths.append(contribution_path)
                core_ids.clear()

        stats["gates"] = metadata["gate_count"]
        if numeric_ids and regular_ops != metadata["regular_count"]:
            sys.exit("ERROR: regular operation count changed between trace passes")
        stats["max_segment"] = max_segment
        stats["packets_per_src_node"] = packets_per_src_node
        print(f"[build] done: {regular_ops + metadata['gate_count']:,} ops "
              f"({time.perf_counter() - build_start:.1f}s)", flush=True)

        validation_seconds = _validate_gate_graph(
            metadata["edge_path"], metadata["gate_count"])
        print(f"[validate] streaming references + gate acyclicity done "
              f"({validation_seconds:.1f}s)", flush=True)

        merged_contributions = _merge_contribution_runs(
            contribution_paths, temp_dir)
        gate_ops_path = temp_dir / "gate_ops.txt"
        gate_deps_path = temp_dir / "gate_deps.txt"
        gate_dep_lines, gate_edges = _materialize_gate_spools(
            merged_contributions, metadata["gate_order_path"],
            metadata["gate_count"], gate_ops_path, gate_deps_path,
            metadata["regular_count"] if numeric_ids else None)

        header = (f"# generated by trace_schedule.py - units={num_units} "
                  f"iter={iteration} bpp=0 gemm_rate={gemm_rate} "
                  f"elem_rate={elem_rate}")
        final_temp = temp_dir / "final.dag"
        write_start = time.perf_counter()
        with open(final_temp, "w", encoding="utf-8", newline="\n") as final:
            final.write(header + "\n")
            if numeric_ids:
                final.write("DAG_IDS 1\n")
            dependency_help = "DEPID <op_id> <pred_id...>" if numeric_ids else "DEP <uid> <pred...>"
            final.write("# OP <uid> COMM <src> <dst> | OP <uid> COMPUTE <cycles> | "
                        f"OP <uid> BARRIER ; {dependency_help}\n")
            _copy_file(regular_ops_path, final)
            _copy_file(gate_ops_path, final)
            _copy_file(regular_deps_path, final)
            _copy_file(gate_deps_path, final)
        os.replace(final_temp, out_path)

        n_bar = metadata["gate_count"]
        n_ops = regular_ops + n_bar
        n_dep_lines = regular_dep_lines + gate_dep_lines
        n_edges = regular_edges + gate_edges
        size_mb = out_path.stat().st_size / (1024 * 1024)
        _print_audit(stats, metadata["participant_min"],
                     metadata["participant_median"], metadata["participant_max"])
        print(f"[dag] {n_ops:,} ops (COMM={n_comm:,} COMPUTE={n_comp:,} "
              f"BARRIER={n_bar:,}), {n_dep_lines:,} DEP lines, {n_edges:,} edges, "
              f"{size_mb:,.1f} MB -> {out_path} "
              f"(written in {time.perf_counter() - write_start:.1f}s)")
        rss = _peak_rss_mb()
        if rss:
            print(f"[mem] adapter peak RSS {rss:,.0f} MB")
        print(f"[stream] bounded-memory bpp=0 conversion completed in "
              f"{time.perf_counter() - overall_start:.1f}s; "
              f"input {trace_bytes / 1024 ** 2:,.1f} MiB")


# ------------------------------------------------------------------ output


def _peak_rss_mb():
    """Peak RSS of this process in MB (best effort, Windows-first)."""
    try:
        if sys.platform == "win32":

            class PMC(ctypes.Structure):
                _fields_ = [("cb", ctypes.c_uint32), ("PageFaultCount", ctypes.c_uint32),
                            ("PeakWorkingSetSize", ctypes.c_size_t),
                            ("WorkingSetSize", ctypes.c_size_t),
                            ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                            ("QuotaPagedPoolUsage", ctypes.c_size_t),
                            ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                            ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                            ("PagefileUsage", ctypes.c_size_t),
                            ("PeakPagefileUsage", ctypes.c_size_t)]

            pmc = PMC()
            pmc.cb = ctypes.sizeof(PMC)
            handle = ctypes.windll.kernel32.GetCurrentProcess()
            if ctypes.windll.psapi.GetProcessMemoryInfo(handle, ctypes.byref(pmc), pmc.cb):
                return pmc.PeakWorkingSetSize / (1024 * 1024)
            return None
    except Exception:
        pass
    try:
        import resource
        return resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1024
    except Exception:
        return None


def write_dag(out_path, op_order, ops, deps, header):
    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)
    n_edges = sum(len(p) for p in deps.values())
    with open(out_path, "w", encoding="utf-8") as fh:
        fh.write(header + "\n")
        fh.write("# OP <uid> COMM <src> <dst> | OP <uid> COMPUTE <cycles> | "
                 "OP <uid> BARRIER ; DEP <uid> <pred...>\n")
        for uid in op_order:
            spec = ops[uid]
            if spec[0] == "COMM":
                fh.write(f"OP {uid} COMM {spec[1]} {spec[2]}\n")
            elif spec[0] == "COMPUTE":
                fh.write(f"OP {uid} COMPUTE {spec[1]}\n")
            else:
                fh.write(f"OP {uid} BARRIER\n")
        for uid in op_order:
            if deps[uid]:
                fh.write(f"DEP {uid} {' '.join(sorted(deps[uid]))}\n")
    return n_edges


def _print_audit(stats, participant_min, participant_median, participant_max):
    drop = dict(stats["drop"])
    print("[ops] " + " ".join(
        f"{key}={value:,}" for key, value in sorted(stats.items())
        if isinstance(value, int) and key in KNOWN_OPS))
    print("[drop] self-transfers dropped: " +
          (" ".join(f"{key}={value:,}" for key, value in sorted(drop.items()))
           if drop else "none"))
    drop_zero = dict(stats["drop_zero"])
    print("[drop] zero-byte transfers dropped: " +
          (" ".join(f"{key}={value:,}"
                    for key, value in sorted(drop_zero.items()))
           if drop_zero else "none"))
    print(f"[barriers] {stats['gates']:,} gates, participants min/median/max = "
          f"{participant_min}/{participant_median}/{participant_max}, "
          f"largest segment {stats['max_segment']:,} ops")
    packets_per_node = stats["packets_per_src_node"]
    if packets_per_node:
        values = sorted(packets_per_node.values())
        print(f"[packets] {stats['packets']:,} total, per src node min/median/max = "
              f"{values[0]:,}/{values[len(values) // 2]:,}/{values[-1]:,} "
              f"over {len(values)} nodes")
    if stats["packets"] > 100_000:
        print(f"[warn] {stats['packets']:,} packets -> the DAG file will be large; "
              "consider whether TraceProtocol memory fits this machine "
              "(plan section 7)")


# --------------------------------------------------------------------- main


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--traces_dir", default="../../wse-workload-generator/output/traces/decode")
    ap.add_argument("--iter", default="decode0")
    ap.add_argument("--system_config", default="../../wse-workload-generator/configs/system.json")
    ap.add_argument("--bytes_per_packet", type=int, default=0,
                    help="0 = one packet per instruction; else k = ceil(size/bpp) parallel packets")
    ap.add_argument("--gemm_rate", type=int, default=1024,
                    help="trivial model: MACs per cycle per core for GEMM COMPUTE ops")
    ap.add_argument("--elem_rate", type=int, default=64,
                    help="trivial model: elements per cycle for ADD COMPUTE ops")
    ap.add_argument("--max_trace_gib", type=float, default=1.0,
                    help="explicit safety gate on trace CSV bytes before adaptation")
    ap.add_argument("--out", default=None, help="default: dag/cores<units>_<iter>.dag")
    ap.add_argument("--numeric_ids", action="store_true",
                    help="bpp=0: write numeric dependency IDs, retaining OP names for output")
    args = ap.parse_args()

    if args.bytes_per_packet < 0:
        ap.error("--bytes_per_packet must be zero or positive")
    if args.numeric_ids and args.bytes_per_packet != 0:
        ap.error("--numeric_ids currently requires --bytes_per_packet=0")
    if args.gemm_rate <= 0:
        ap.error("--gemm_rate must be positive")
    if args.elem_rate <= 0:
        ap.error("--elem_rate must be positive")
    if not math.isfinite(args.max_trace_gib) or args.max_trace_gib <= 0:
        ap.error("--max_trace_gib must be positive")

    phase = "decode" if args.iter.startswith("decode") else "prefill"
    cfg = Path(args.system_config).read_text(encoding="utf-8")
    import json
    cfg = json.loads(cfg)[phase]
    num_nodes = cfg["num_nodes"]
    core_rows, core_cols = cfg["core_grid"]
    cores_per_node = core_rows * core_cols
    num_units = num_nodes * cores_per_node

    core_files = discover_trace_files(
        args.traces_dir, args.iter, cores_per_node, num_nodes)
    trace_bytes = sum(path.stat().st_size for path in core_files.values())
    trace_limit = int(args.max_trace_gib * 1024 ** 3)
    if trace_bytes > trace_limit:
        sys.exit(f"ERROR: trace input is {trace_bytes / 1024 ** 3:,.2f} GiB, exceeding "
                 f"--max_trace_gib={args.max_trace_gib:g}; select fewer generated "
                 "layers or explicitly raise the cap on a machine sized for it")
    print(f"[preflight] {len(core_files):,} trace files, "
          f"{trace_bytes / 1024 ** 2:,.1f} MiB input "
          f"(limit {args.max_trace_gib:g} GiB)", flush=True)

    out = args.out or f"dag/cores{num_units}_{args.iter}.dag"
    if args.bytes_per_packet == 0:
        write_dag_streaming(out, core_files, args.iter, num_units,
                            cores_per_node, args.gemm_rate, args.elem_rate,
                            trace_bytes, numeric_ids=args.numeric_ids)
        return

    t0 = time.perf_counter()
    cores = {core: parse_trace_file(path)
             for core, path in core_files.items()}
    n_instr = sum(len(v) for v in cores.values())
    print(f"[traces] {len(cores)} cores, {n_instr:,} instructions "
          f"({args.iter}; {num_nodes} nodes x {cores_per_node} cores = {num_units} units; "
          f"parse {time.perf_counter() - t0:.1f}s)", flush=True)

    op_order, ops, deps, stats = build_dag(cores, num_units, cores_per_node,
                                           args.bytes_per_packet,
                                           args.gemm_rate, args.elem_rate)
    validate_dag(op_order, ops, deps, num_units)
    del cores                                # free the parsed traces (~1 GB)

    n_comm = sum(1 for u in op_order if ops[u][0] == "COMM")
    n_comp = sum(1 for u in op_order if ops[u][0] == "COMPUTE")
    n_bar = sum(1 for u in op_order if ops[u][0] == "BARRIER")
    assert n_comm == stats["packets"], "internal error: COMM op count != packet accounting"

    _print_audit(stats, stats["gate_participants_min"],
                 stats["gate_participants_median"],
                 stats["gate_participants_max"])

    header = (f"# generated by trace_schedule.py - units={num_units} iter={args.iter} "
              f"bpp={args.bytes_per_packet} gemm_rate={args.gemm_rate} elem_rate={args.elem_rate}")
    t_write = time.perf_counter()
    n_edges = write_dag(out, op_order, ops, deps, header)
    size_mb = os.path.getsize(out) / (1024 * 1024)
    print(f"[dag] {len(op_order):,} ops (COMM={n_comm:,} COMPUTE={n_comp:,} "
          f"BARRIER={n_bar:,}), {sum(1 for u in op_order if deps[u]):,} DEP lines, "
          f"{n_edges:,} edges, {size_mb:,.1f} MB -> {out} "
          f"(written in {time.perf_counter() - t_write:.1f}s)")
    rss = _peak_rss_mb()
    if rss:
        print(f"[mem] adapter peak RSS {rss:,.0f} MB")


if __name__ == "__main__":
    main()
