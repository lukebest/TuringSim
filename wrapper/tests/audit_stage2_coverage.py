"""Read-only Stage-1 -> Stage-2 audit of a wrapper core-level output tree.

Uses dimension/collective contracts, not the generator or adapter, as its
oracle. Keeps per-operation counters and compressed ownership intervals;
never materializes all instructions or the DAG. JSON output is optional.
"""

import argparse
import ast
from bisect import bisect_right
from collections import Counter, defaultdict
import csv
import hashlib
import json
import math
from pathlib import Path
import re
import sys


METADATA = {"View", "Split", "Transpose", "Concat", "Slice"}
COMPUTE = {"Linear", "GroupedLinear", "MLAAbsorbAttention", "Add", "Sum"}
COMM = {"AllReduce", "AlltoAll", "Multicast", "Unicast"}
GRAPH_TYPES = {"AllReduce": "Allreduce", "AlltoAll": "AllToAllv"}


def expected_work(row, node, item_bytes):
    """Exact arithmetic and remote byte expectations from Stage-1 dimensions."""
    kind, text = row["operation"], row["Dimensions"]
    expected = Counter()
    pairs = Counter()
    if kind in {"Linear", "GroupedLinear"}:
        inputs, outputs = text.split(" -> ")
        dims = ast.literal_eval(inputs.split(" x ")[0])
        out = ast.literal_eval(outputs)
        expected["macs"] = math.prod(dims) * out[-1]
        expected["output_elements"] = math.prod(out)
    elif kind == "MLAAbsorbAttention":
        q, kv, pe, out = [ast.literal_eval(x) for x in re.findall(r"\[[^]]*\]", text)]
        b, sq, heads, dim = q
        expected["macs"] = b * sq * heads * kv[1] * (2 * dim + pe[-1])
        expected["output_elements"] = math.prod(out)
    elif kind == "Add":
        size = math.prod(ast.literal_eval(text))
        expected.update(vector_elements=size, read_bytes=2 * size * item_bytes,
                        write_bytes=size * item_bytes)
    elif kind == "Sum":
        dims, axis, out = [ast.literal_eval(x) for x in text.split(" -> ")]
        size = math.prod(out)
        expected.update(vector_elements=max(0, dims[axis] - 1) * size,
                        read_bytes=math.prod(dims) * item_bytes,
                        write_bytes=size * item_bytes)
    elif kind == "AllReduce":
        dims = ast.literal_eval(text)
        group = ast.literal_eval(row["comm. group"])
        size, ranks = math.prod(dims), len(group)
        rank = group.index(node)
        width, extra = divmod(dims[-1], ranks)
        chunks = [math.prod(dims[:-1]) * (width + (i < extra)) for i in range(ranks)]
        # Count the actual reduce/gather schedule, not average bytes per rank.
        vector = sum(chunks[(rank - step - 1) % ranks] for step in range(ranks - 1))
        sent = sum(chunks[(rank - step) % ranks] + chunks[(rank - step + 1) % ranks]
                   for step in range(ranks - 1))
        expected.update(vector_elements=vector, read_bytes=2 * vector * item_bytes,
                        write_bytes=vector * item_bytes,
                        collective_barriers=3 * (ranks - 1))
        peer = group[(group.index(node) + 1) % ranks]
        if node != peer and size:
            pairs[peer] = sent * item_bytes
    elif kind == "AlltoAll":
        dims, sends, receives = [ast.literal_eval(x) for x in text.split(" -> ")]
        group = ast.literal_eval(row["comm. group"])
        if len(sends) != len(group) or len(receives) != len(group):
            raise ValueError("AlltoAll split/group lengths disagree")
        unit_bytes = math.prod(dims[1:]) * item_bytes
        for peer, amount in zip(group, sends):
            if peer != node and amount:
                pairs[peer] += amount * unit_bytes
    elif kind in {"Multicast", "Unicast"}:
        size = math.prod(ast.literal_eval(text)) * item_bytes
        group = ast.literal_eval(row["comm. group"])
        if kind == "Unicast":
            group = [group]
        for peer in group:
            if peer != node and size:
                pairs[peer] += size
    elif kind not in METADATA | {"Barrier"}:
        raise ValueError(f"no audit oracle for {kind!r}")
    return expected, pairs


def match_owner(comment, rows):
    """Longest underscore-boundary prefix: metadata UIDs can extend compute UIDs."""
    candidate = comment
    while candidate:
        if candidate in rows:
            return candidate
        candidate, separator, _ = candidate.rpartition("_")
        if not separator:
            break
    return None


def audit(base):
    output = base / "wse_wg/out"
    manifest = json.loads((output / ".wrapper_generation_manifest.json").read_text())
    args = manifest["stage2"]["arguments"]
    iteration, layers = args["iteration"], args["layers"]
    phase = "decode" if iteration.startswith("decode") else "prefill"
    system = json.loads((base / "wse_wg/in/system.json").read_text())[phase]
    nodes, cores = math.prod(system["node_grid"]), math.prod(system["core_grid"])
    item_bytes = {"fp16": 2, "fp8": 1}[args["dtype"]]
    selected = None if layers == "all" else set(layers.split(","))
    records, per_node, issues, exempt = {}, {}, [], []
    graph_ops, producers = {}, defaultdict(set)
    barriers = defaultdict(set)
    for node in range(nodes):
        per_node[node] = {}
        occurrences = Counter()
        with (output / f"nodes/{phase}/node_{node}/{iteration}.csv").open() as stream:
            for row in csv.DictReader(stream, delimiter=";"):
                if selected is not None and row["uid"].split("_")[0] not in selected:
                    continue
                uid, kind = row["uid"], row["operation"]
                key = node, uid
                if key in records:
                    issues.append({"kind": "duplicate_stage1_uid", "node": node, "uid": uid})
                    continue
                expected, pairs = expected_work(row, node, item_bytes)
                record = {"row": row, "expected": expected, "pairs": pairs,
                          "actual": Counter(), "actual_pairs": Counter()}
                records[key] = per_node[node][uid] = record
                if kind == "Barrier":
                    group = tuple(sorted(ast.literal_eval(row["comm. group"])))
                    identity = uid, group
                    occurrence = occurrences[identity]
                    occurrences[identity] += 1
                    barriers[(uid, group, occurrence)].add(node)
        with (output / f"graph/node_{node}/{iteration}.csv").open() as stream:
            for row in csv.DictReader(stream, delimiter=";"):
                key = node, row["uid"]
                if key not in records:
                    if selected is None or row["uid"].split("_")[0] in selected:
                        issues.append({"kind": "graph_operation_missing_from_stage1_rows",
                                       "node": node, "uid": row["uid"]})
                    continue
                graph_ops[key] = {"type": row["Op Type"],
                                  "inputs": ast.literal_eval(row["Inputs"]),
                                  "outputs": ast.literal_eval(row["Outputs"])}
                for tensor in graph_ops[key]["outputs"]:
                    producers[tensor].add(key)
    for key, record in records.items():
        kind = record["row"]["operation"]
        if kind == "Barrier":
            if key in graph_ops:
                issues.append({"kind": "barrier_unexpected_in_tensor_graph", "node": key[0], "uid": key[1]})
        elif key not in graph_ops or graph_ops[key]["type"] != GRAPH_TYPES.get(kind, kind):
            issues.append({"kind": "graph_row_missing_or_wrong_type", "node": key[0], "uid": key[1]})

    expected_gates = {}
    for (uid, group, occurrence), participants in barriers.items():
        members = {node * cores + local for node in group for local in range(cores)}
        digest = hashlib.md5((uid + "_".join(map(str, sorted(members)))).encode()).hexdigest()[:16]
        expected_gates[digest, occurrence] = uid, members
        if participants != set(group):
            issues.append({"kind": "stage1_barrier_missing_member", "uid": uid})

    actual_gates = defaultdict(set)
    synthetic = Counter()
    ownership, starts = {}, {}
    trace_counts = Counter()
    unknown = Counter()
    for node in range(nodes):
        rows = per_node[node]
        for local in range(cores):
            core = node * cores + local
            intervals, previous_owner = [], object()
            occurrences = Counter()
            path = output / f"traces/{phase}/node_{node}/{iteration}/core_{local}.csv"
            with path.open() as stream:
                for expected_gid, line in enumerate(stream):
                    body, separator, comment = line.partition(";")
                    if not separator:
                        raise ValueError(f"trace instruction has no comment: {path}")
                    fields = body.split("[", 1)[0].split()
                    gid, opcode, values = int(fields[0]), fields[1], fields[2:]
                    if gid != expected_gid:
                        raise ValueError(f"non-contiguous trace instruction IDs: {path}")
                    if opcode not in {"READ", "WRITE", "COPY", "MULTICAST", "GEMM", "ADD", "BARRIER"}:
                        raise ValueError(f"unsupported trace opcode {opcode!r}: {path}")
                    comment = comment.strip()
                    trace_counts[opcode] += 1
                    gate_key = (values[0], occurrences[values[0]]) if opcode == "BARRIER" else None
                    if gate_key in expected_gates:
                        owner = expected_gates[gate_key][0]
                        permitted = {owner, owner.replace("barrier", "intrabarrier", 1)}
                        if comment not in permitted:
                            issues.append({"kind": "stage1_barrier_wrong_comment", "node": node,
                                           "uid": owner, "comment": comment})
                    elif comment.startswith("cross_layer_") and opcode == "BARRIER":
                        owner = None
                        synthetic[comment] += 1
                    else:
                        owner = match_owner(comment, rows)
                        if owner is None:
                            unknown[comment] += 1
                    key = (node, owner) if owner is not None else None
                    if key != previous_owner:
                        intervals.append((gid, key))
                        previous_owner = key
                    record = records[key] if key is not None else None
                    if opcode == "BARRIER":
                        digest, = values
                        gate_key = digest, occurrences[digest]
                        occurrences[digest] += 1
                        actual_gates[gate_key].add(core)
                        if record:
                            record["actual"]["barriers"] += 1
                        continue
                    if not record:
                        continue
                    actual = record["actual"]
                    actual["instructions"] += 1
                    actual[opcode] += 1
                    if opcode == "GEMM":
                        actual["macs"] += math.prod(map(int, values))
                    elif opcode == "ADD":
                        actual["vector_elements"] += math.prod(map(int, values))
                    elif opcode in {"READ", "WRITE"}:
                        actual["read_bytes" if opcode == "READ" else "write_bytes"] += int(values[-1])
                        if int(values[0]) // cores != node:
                            issues.append({"kind": "unexpected_remote_memory_access", "node": node,
                                           "uid": owner, "opcode": opcode})
                    elif opcode in {"COPY", "MULTICAST"}:
                        src, size = int(values[0]), int(values[-1])
                        destinations = [int(x) for x in values[1:-1]]
                        if src // cores != node:
                            issues.append({"kind": "transfer_owned_by_wrong_node", "node": node, "uid": owner})
                        for dst in destinations:
                            if dst // cores != src // cores:
                                record["actual_pairs"][dst // cores] += size
            ownership[core] = intervals
            starts[core] = [gid for gid, _ in intervals]
        if (node + 1) % 8 == 0:
            print(f"[coverage] scanned {node + 1}/{nodes} nodes", file=sys.stderr, flush=True)

    for comment, count in unknown.items():
        issues.append({"kind": "unattributed_instructions", "comment": comment, "count": count})
    for gate_key, (uid, members) in expected_gates.items():
        if actual_gates[gate_key] != members:
            issues.append({"kind": "stage1_barrier_wrong_members", "uid": uid,
                           "expected": len(members), "actual": len(actual_gates[gate_key])})
    types = defaultdict(Counter)
    for key, record in records.items():
        row, actual, expected = record["row"], record["actual"], record["expected"]
        kind = row["operation"]
        types[kind]["rows"] += 1
        types[kind]["trace_instructions"] += actual["instructions"] + actual["barriers"]
        if kind in METADATA:
            types[kind]["metadata_rows"] += 1
            if actual:
                issues.append({"kind": "metadata_unexpected_instructions", "node": key[0], "uid": key[1]})
            continue
        if kind == "Barrier":
            continue
        needs_work = expected["macs"] > 0 or expected["vector_elements"] > 0 or sum(record["pairs"].values()) > 0
        if needs_work and actual["instructions"] == 0:
            issues.append({"kind": "work_operation_missing", "node": key[0], "uid": key[1]})
        elif actual["instructions"] == 0:
            types[kind]["no_work_rows"] += 1
            exempt.append({"node": key[0], "uid": key[1], "type": kind,
                           "reason": "zero arithmetic and no remote payload"})
        else:
            types[kind]["represented_rows"] += 1
        if kind in {"Linear", "GroupedLinear", "MLAAbsorbAttention"}:
            if int(row["num_ops (MAC)"]) != expected["macs"]:
                issues.append({"kind": "stage1_stats_dimension_mismatch", "node": key[0],
                               "uid": key[1]})
        for metric, value in expected.items():
            if metric in {"output_elements", "collective_barriers"}:
                continue
            if actual[metric] != value:
                issues.append({"kind": "work_total_mismatch", "node": key[0], "uid": key[1],
                               "metric": metric, "expected": value, "actual": actual[metric]})
        if kind in COMM and record["pairs"] != record["actual_pairs"]:
            issues.append({"kind": "communication_byte_mismatch", "node": key[0], "uid": key[1],
                           "expected": dict(record["pairs"]), "actual": dict(record["actual_pairs"])})
        elif kind in COMPUTE and record["actual_pairs"]:
            issues.append({"kind": "unexpected_remote_transfer", "node": key[0], "uid": key[1]})
        if kind == "AllReduce" and actual["barriers"] != expected["collective_barriers"]:
            issues.append({"kind": "collective_barrier_count", "node": key[0], "uid": key[1]})

    # Aggregate observed runtime intervals by source operation, without a per-op DAG.
    timing_files = list((base / "noc_sim/out").glob("trace_timing_*"))
    if len(timing_files) != 1:
        raise ValueError("audit currently requires exactly one simulator combination")
    with timing_files[0].open() as stream:
        stream.readline()
        for line in stream:
            fields = line.split()
            if fields[0].startswith("b_"):
                continue
            core_text, gid_text = fields[0][1:].split("_i", 1)
            # Packetized READ/WRITE/COPY labels end in #<packet>; multicast
            # labels may additionally have _d<destination> before that suffix.
            core, gid = int(core_text), int(gid_text.split("_", 1)[0].split("#", 1)[0])
            index = bisect_right(starts[core], gid) - 1
            key = ownership[core][index][1]
            if key is None:
                raise ValueError(f"runtime operation has no Stage-1 owner: {fields[0]}")
            record = records[key]
            fire, end = map(int, fields[-2:])
            record["min_fire"] = min(record.get("min_fire", fire), fire)
            record["max_end"] = max(record.get("max_end", end), end)

    # Contract intentionally instruction-free graph nodes to their work ancestors.
    memo, active = {}, set()
    boundary_inputs = set()

    def work_ancestors(key):
        if key in memo:
            return memo[key]
        if key in active:
            raise ValueError(f"selected Stage-1 tensor graph is cyclic near {key}")
        if key not in graph_ops:
            return set()  # Missing graph row already reported above.
        active.add(key)
        result = set()
        for tensor in graph_ops[key]["inputs"]:
            parents = producers.get(tensor, set())
            if not parents:
                boundary_inputs.add(tensor)
            for parent in parents:
                if "max_end" in records[parent]:
                    result.add(parent)
                else:
                    result.update(work_ancestors(parent))
        active.remove(key)
        memo[key] = result
        return result

    dependency_checks = 0
    for key, record in records.items():
        if "min_fire" not in record:
            continue
        for parent in work_ancestors(key):
            dependency_checks += 1
            if records[parent]["max_end"] > record["min_fire"]:
                issues.append({"kind": "source_dependency_timing", "producer_node": parent[0],
                               "producer": parent[1], "consumer_node": key[0], "consumer": key[1],
                               "producer_end": records[parent]["max_end"], "consumer_fire": record["min_fire"]})
    return {
        "status": "PASS" if not issues else "FAIL", "run_dir": str(base),
        "iteration": iteration, "layers": layers, "dtype": args["dtype"],
        "selected_rows": len(records), "selected_graph_operations": len(graph_ops),
        "types": {kind: dict(data) for kind, data in sorted(types.items())},
        "trace_opcodes": dict(trace_counts), "synthetic_cross_layer_gates": len(synthetic),
        "stage1_shared_gates": len(expected_gates), "unattributed_instructions": sum(unknown.values()),
        "expected_macs": sum(x["expected"]["macs"] for x in records.values()),
        "actual_macs": sum(x["actual"]["macs"] for x in records.values()),
        "expected_remote_bytes": sum(sum(x["pairs"].values()) for x in records.values()),
        "actual_remote_bytes": sum(sum(x["actual_pairs"].values()) for x in records.values()),
        "source_dependency_checks": dependency_checks,
        "selection_boundary_inputs": sorted(boundary_inputs),
        "no_work_rows": exempt, "issues": issues,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run-dir", type=Path, required=True, help="wrapper run's core_level folder")
    parser.add_argument("--out", type=Path, help="optional JSON audit artifact")
    args = parser.parse_args()
    result = audit(args.run_dir.resolve())
    encoded = json.dumps(result, indent=2) + "\n"
    if args.out:
        args.out.write_text(encoded)
    if args.out:
        summary = {key: value for key, value in result.items()
                   if key not in {"no_work_rows", "selection_boundary_inputs"}}
        summary["no_work_row_count"] = len(result["no_work_rows"])
        summary["selection_boundary_input_count"] = len(result["selection_boundary_inputs"])
        print(json.dumps(summary, indent=2))
    else:
        print(encoded, end="")
    return 0 if result["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
