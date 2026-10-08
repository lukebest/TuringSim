"""Instrument an isolated Stage-2 replay without editing WG source code.

Records successful layer construction and validates declared tensor maps.
Original node/graph CSVs are read through symlinks; all traces and logs go
to a new replay directory. Requires the WG Python environment.
"""

import argparse
import ast
from collections import Counter
import csv
import functools
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import sys
from types import SimpleNamespace


WSE = Path(__file__).resolve().parents[2] / "wse-workload-generator"
CLASS_NAMES = {
    "Linear": "LinearLayer", "GroupedLinear": "GroupedLinearLayer",
    "MLAAbsorbAttention": "MLALayer", "Add": "AddLayer", "Sum": "Sum",
    "AllReduce": "AllreduceLayer", "AlltoAll": "AlltoAllv",
    "Multicast": "MulticastLayer", "Unicast": "UnicastLayer",
    "View": "View", "Split": "Split", "Transpose": "Transpose",
    "Concat": "Concat", "Slice": "Slice",
}


def ring_role_findings(layer, node):
    """Compare constructed ring tiles against communication-group-local rank."""
    findings = []
    group = layer.comm_group
    rank, count = group.index(node), len(group)
    for step in range(count - 1):
        checks = [
            ("reduce_send", layer.stage1_ops[step].send0_tile, (rank - step) % count),
            ("reduce_receive", layer.reduce_ops[step].in_tiles[0], (rank - step - 1) % count),
            ("gather_send", layer.stage2_ops[step].send_tile, (rank - step + 1) % count),
        ]
        for role, actual, expected_chunk in checks:
            actual_chunk = next(index for index, tile in layer.send_tiles.items() if tile is actual)
            if actual_chunk != expected_chunk:
                findings.append({
                    "kind": "allreduce_ring_chunk_role", "node": node, "uid": layer.uid,
                    "group": list(group), "step": step, "role": role,
                    "expected_chunk": expected_chunk, "actual_chunk": actual_chunk,
                    "actual_tensor_range": list(actual.indices),
                    "expected_tensor_range": list(layer.send_tiles[expected_chunk].indices),
                })
    return 3 * (count - 1), findings


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run-dir", type=Path, required=True)
    parser.add_argument("--out-dir", type=Path, required=True,
                        help="new directory; never overwrite an existing one")
    args = parser.parse_args()
    base, replay = args.run_dir.resolve(), args.out_dir.resolve()
    output = base / "wse_wg/out"
    manifest = json.loads((output / ".wrapper_generation_manifest.json").read_text())
    stage2 = manifest["stage2"]["arguments"]
    iteration, layers = stage2["iteration"], stage2["layers"]
    selected = None if layers == "all" else set(layers.split(","))
    system = base / "wse_wg/in/system.json"
    cfg = json.loads(system.read_text())["decode"]
    nodes, cores = math.prod(cfg["node_grid"]), math.prod(cfg["core_grid"])
    expected, graph_ops = {}, {}
    for node in range(nodes):
        with (output / f"nodes/decode/node_{node}/{iteration}.csv").open() as stream:
            for row in csv.DictReader(stream, delimiter=";"):
                if (selected is None or row["uid"].split("_")[0] in selected) and row["operation"] != "Barrier":
                    expected[node, row["uid"]] = row["operation"]
        with (output / f"graph/node_{node}/{iteration}.csv").open() as stream:
            for row in csv.DictReader(stream, delimiter=";"):
                key = node, row["uid"]
                if key in expected:
                    graph_ops[key] = {
                        "inputs": ast.literal_eval(row["Inputs"]),
                        "outputs": ast.literal_eval(row["Outputs"]),
                    }
    replay.mkdir()  # Fail if present: never clean or overwrite prior artifacts.
    (replay / "configs").mkdir()
    shutil.copyfile(WSE / "configs/tiling.json", replay / "configs/tiling.json")
    (replay / "logs/core_level").mkdir(parents=True)
    replay_output = replay / "output"
    replay_output.mkdir()
    for name in ("nodes", "graph"):
        (replay_output / name).symlink_to(output / name, target_is_directory=True)
    sys.path.insert(0, str(WSE))
    os.chdir(replay)
    from src import generate_traces as generator
    from src.core_level.common.tensor import TensorRegistry

    events, issues, semantic_findings, remaps = {}, [], [], []
    ring_role_checks = 0

    def tensor_snapshot(uid, check_map=False):
        tensor = TensorRegistry.get(uid)
        if tensor is None:
            return {"uid": uid, "exists": False}
        elements = math.prod(tensor.dims)
        result = {"uid": uid, "exists": True, "dims": list(tensor.dims),
                  "elements": elements, "mapped": tensor.memory_map is not None}
        if not check_map or elements == 0:
            return result
        if tensor.memory_map is None:
            issues.append({"kind": "nonempty_output_unmapped", "tensor": uid})
            return result
        mapped_elements, leaves = 0, 0
        stack = [tensor.memory_map]
        while stack:
            entry = stack.pop()
            if "range" not in entry:
                stack.extend(entry.values())
                continue
            ranges = entry["range"]
            if len(ranges) != len(tensor.dims) or any(
                    not 0 <= start < end <= dim
                    for (start, end), dim in zip(ranges, tensor.dims)):
                issues.append({"kind": "invalid_output_map_range", "tensor": uid})
            mapped_elements += math.prod(end - start for start, end in ranges)
            leaves += 1
        result.update(mapped_elements=mapped_elements, mapped_tiles=leaves)
        if mapped_elements != elements:
            issues.append({"kind": "output_map_element_mismatch", "tensor": uid,
                           "expected": elements, "actual": mapped_elements})
        return result

    def instrument(cls, kind):
        original = cls.__init__

        @functools.wraps(original)
        def wrapped(self, *positional, **kwargs):
            nonlocal ring_role_checks
            node = kwargs.get("node_id", kwargs.get("src"))
            key = node, kwargs["uid"]
            operation = graph_ops[key]
            inputs = [tensor_snapshot(uid) for uid in operation["inputs"]]
            original(self, *positional, **kwargs)
            outputs = [tensor_snapshot(uid, check_map=True) for uid in operation["outputs"]]
            if key in events:
                issues.append({"kind": "duplicate_layer_construction", "node": node, "uid": key[1]})
            events[key] = {"node": node, "uid": key[1], "type": kind,
                           "inputs_before": inputs, "outputs_after": outputs}
            if kind == "AllReduce" and not self.input_tensor.is_empty():
                checks, findings = ring_role_findings(self, node)
                ring_role_checks += checks
                semantic_findings.extend(findings)
            for result in outputs:
                if not result["exists"]:
                    issues.append({"kind": "declared_output_missing", "node": node,
                                   "uid": key[1], "tensor": result["uid"]})
            if len(events) % 500 == 0:
                print(f"[construction] verified {len(events)}/{len(expected)} layers", flush=True)

        cls.__init__ = wrapped

    for kind, name in CLASS_NAMES.items():
        instrument(getattr(generator, name), kind)

    # Metadata may invoke Remap internally. Check whether its bookkeeping-only
    # bank reassignment would require actual COPY instructions.
    from src.core_level.layers.remap import Remap
    original_remap = Remap.__init__

    @functools.wraps(original_remap)
    def inspect_remap(self, *positional, **kwargs):
        original_remap(self, *positional, **kwargs)
        moved_bytes, wrong_bank_tiles, tiles = 0, 0, 0
        stack = [self.output_tensor.memory_map]
        while stack:
            entry = stack.pop()
            if "range" not in entry:
                stack.extend(entry.values())
                continue
            physical = self.input_tensor.get_physical_address(entry["range"])
            chosen = entry["bank"]
            moved_bytes += sum(size for bank, size in physical.items()
                               if bank.bank_id != chosen.bank_id)
            largest = max(physical, key=physical.get)
            wrong_bank_tiles += int(physical[chosen] < physical[largest])
            tiles += 1
        event = {"node": self.node_id, "uid": self.uid,
                 "input_tensor": self.input_tensor.uid, "new_tile_size": list(self.new_tile_size),
                 "tiles": tiles, "required_copy_bytes": moved_bytes,
                 "non_maximal_bank_tiles": wrong_bank_tiles}
        remaps.append(event)
        if moved_bytes:
            semantic_findings.append({"kind": "unmodeled_remap_data_movement", **event})
        if wrong_bank_tiles:
            semantic_findings.append({"kind": "remap_non_maximal_bank_selection", **event})

    Remap.__init__ = inspect_remap
    generator.generate_traces(SimpleNamespace(
        system_config=str(system), layers=layers, iter=iteration,
        dtype=stage2["dtype"], log="info", outdir=str(replay_output),
    ))
    for key in set(expected) - set(events):
        issues.append({"kind": "layer_not_constructed", "node": key[0], "uid": key[1]})
    for key in set(events) - set(expected):
        issues.append({"kind": "unexpected_layer_constructed", "node": key[0], "uid": key[1]})
    matched = 0
    for node in range(nodes):
        for core in range(cores):
            relative = f"traces/decode/node_{node}/{iteration}/core_{core}.csv"
            new, old = replay_output / relative, output / relative
            if not new.is_file() or digest(new) != digest(old):
                issues.append({"kind": "replay_trace_differs", "node": node, "core": core})
            else:
                matched += 1
    result = {
        "status": "PASS" if not issues and not semantic_findings else "FAIL",
        "coverage_status": "PASS" if not issues else "FAIL", "run_dir": str(base),
        "expected_constructions": len(expected), "actual_constructions": len(events),
        "constructed_types": dict(Counter(event["type"] for event in events.values())),
        "byte_identical_core_files": matched, "issues": issues,
        "ring_role_checks": ring_role_checks, "semantic_findings": semantic_findings,
        "remaps": remaps,
        "events": list(events.values()),
    }
    (replay / "construction_audit.json").write_text(json.dumps(result, indent=2) + "\n")
    summary = {key: value for key, value in result.items()
               if key not in {"events", "semantic_findings", "remaps"}}
    summary["semantic_finding_counts"] = dict(Counter(item["kind"] for item in semantic_findings))
    summary["remap_count"] = len(remaps)
    summary["required_remap_copy_bytes"] = sum(item["required_copy_bytes"] for item in remaps)
    print(json.dumps(summary, indent=2))
    return 0 if result["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
