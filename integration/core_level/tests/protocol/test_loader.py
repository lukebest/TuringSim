"""Regression guards for TraceProtocol's compact dependency loader.

Use --simulator and --named-only to check a pre-numeric-format binary.
Fixtures use data/Mesh4x4 with the mapper's small core placement and never touch
the wrapper's saved run artifacts.
"""
import argparse
import glob
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
CORE = HERE.parents[1]
sys.path.insert(0, str(HERE))
import sim_runner  # noqa: E402
from timing_rows import parse_timing  # noqa: E402


OPS = ("OP fwd#0 COMM 0 5\n"
       "OP fwd#1 COMM 0 3\n"
       "OP comp COMPUTE 8\n"
       "OP wb COMM 5 0\n")
DEPS = "DEP comp fwd#0 fwd#1\nDEP wb comp\n"
TIMES = {"fwd#0": (0, 4), "fwd#1": (0, 3),
         "comp": (4, 12), "wb": (12, 16)}
LONG_NAMES = {uid: "shared_long_uid_prefix_" + "x" * 100 + "_" + uid
              for uid in TIMES}


def renamed(text):
    for uid, name in LONG_NAMES.items():
        text = text.replace(uid, name)
    return text


def numeric_dag(text):
    """Tiny-test conversion only; production must never build this global map."""
    records = [line.split() for line in text.splitlines()]
    ids = {fields[1]: index for index, fields in enumerate(
        fields for fields in records if fields and fields[0] == "OP")}
    lines = ["DAG_IDS 1"]
    for line in text.splitlines():
        fields = line.split()
        if fields and fields[0] == "DEP":
            lines.append("DEPID " + " ".join(str(ids[uid]) for uid in fields[1:]))
        else:
            lines.append(line)
    return "\n".join(lines) + "\n"


def pool_growth_case():
    # Exercise many reallocations before forming views, offsets above 64 KiB,
    # and a single UID much larger than small-string storage. Earlier names
    # must remain distinct and intact after later names grow the byte buffer.
    names = [f"shared_prefix_{'x' * (1024 + (i % 17) * 31)}_{i}"
             for i in range(128)]
    names.append("huge_" + "h" * 70000 + "_tail")
    definitions = ("OP root COMPUTE 2\n" +
                   "".join(f"OP {name} BARRIER\n" for name in names) +
                   "OP sink COMM 0 5\n")
    dependencies = ("".join(f"DEP {name} root\n" for name in reversed(names)) +
                    "DEP sink " + " ".join(names) + "\n")
    expected = {"root": (0, 2), "sink": (2, 6),
                **{name: (2, 2) for name in names}}
    return "packed_pool_growth", dependencies + definitions, expected


PREFIX_NAMES = ["a", "aa", "aaa", "b", "ba", "a" * 15, "a" * 16]
BYTE_NAMES = ["é_层_🚀", "é_层_🚀_tail", "nul\0middle", "nul\0middle_tail"]


SUCCESS_CASES = [
    ("deps_before_ops", DEPS + OPS, TIMES),
    ("interleaved_forward_refs",
     "DEP wb comp\nOP wb COMM 5 0\nDEP comp fwd#0 fwd#1\n"
     "OP comp COMPUTE 8\nOP fwd#0 COMM 0 5\nOP fwd#1 COMM 0 3\n", TIMES),
    ("split_dep_lines", OPS + "DEP comp fwd#0\nDEP wb comp\nDEP comp fwd#1\n", TIMES),
    ("duplicate_predecessor", OPS + "DEP comp fwd#0 fwd#0 fwd#1\nDEP wb comp\n", TIMES),
    ("empty_predecessor_list", "DEP fwd#0\n" + OPS + DEPS, TIMES),
    ("crlf_no_final_newline",
     ("  # comment\n\n" + DEPS + " \t\n" + OPS).rstrip("\n").replace("\n", "\r\n"),
     TIMES),
    ("long_names", renamed(DEPS + OPS),
     {LONG_NAMES[uid]: t for uid, t in TIMES.items()}),
    # A corner injects two packets/cycle. DEP order, not OP order, selects
    # which pair goes first; sorting successors would change these timings.
    ("successor_insertion_order",
     "OP root COMPUTE 1\nOP p0 COMM 0 15\nOP p1 COMM 0 15\n"
     "OP p2 COMM 0 15\nOP p3 COMM 0 15\n"
     "DEP p2 root\nDEP p0 root\nDEP p3 root\nDEP p1 root\n",
     {"root": (0, 1), "p0": (1, 8), "p1": (1, 9),
      "p2": (1, 8), "p3": (1, 9)}),
    ("empty_graph", "# No operations or dependencies\n\n", {}),
    ("no_edges_mixed_payloads",
     "OP packet COMM 0 15\nOP timer COMPUTE 9\n"
     "OP gate BARRIER\nOP zero COMPUTE 0\n",
     {"packet": (0, 7), "timer": (0, 9), "gate": (0, 0), "zero": (0, 0)}),
    # Empty CSR sections, a sink first in OP order, and edges from the last
    # operation exercise both ends of the offset array and duplicate edges.
    ("last_predecessor_first_sink",
     "DEP sink last first first\nOP sink BARRIER\nOP isolated COMPUTE 3\n"
     "OP first COMPUTE 2\nOP last COMPUTE 5\nDEP first last\n",
     {"sink": (7, 7), "isolated": (0, 3), "first": (5, 7), "last": (0, 5)}),
    ("wide_fan_in_split_duplicates",
     "OP sink BARRIER\nOP gate BARRIER\n" +
     "".join(f"OP root{i} COMPUTE {i + 1}\n" for i in range(8)) +
     "OP packet COMM 15 0\nDEP gate root7 root1 root3 root1\n"
     "DEP sink packet root0 root0\nDEP packet gate\n"
     "DEP gate root0 root6 root4 root2 root5\n",
     {"sink": (15, 15), "gate": (8, 8), "packet": (8, 15),
      **{f"root{i}": (0, i + 1) for i in range(8)}}),
    ("wide_fan_out_nested_barriers",
     "OP root COMPUTE 2\n" +
     "".join(f"OP gate{i} BARRIER\n" for i in range(32)) +
     "OP sink COMPUTE 3\n" +
     "".join(f"DEP gate{i} root\n" for i in reversed(range(32))) +
     "DEP sink " + " ".join(f"gate{i}" for i in range(32)) + "\n",
     {"root": (0, 2), "sink": (2, 5),
      **{f"gate{i}": (2, 2) for i in range(32)}}),
    ("adjacent_prefix_names",
     "".join(f"OP {name} COMPUTE {i + 1}\n" for i, name in enumerate(PREFIX_NAMES)) +
     "OP sink COMM 0 5\nDEP sink " + " ".join(PREFIX_NAMES) + "\n",
     {**{name: (0, i + 1) for i, name in enumerate(PREFIX_NAMES)}, "sink": (7, 11)}),
    pool_growth_case(),
    # Packed names are byte sequences with explicit lengths, not C strings.
    ("utf8_and_embedded_nul_names",
     "".join(f"OP {name} COMPUTE {i + 1}\n" for i, name in enumerate(BYTE_NAMES)) +
     "OP sink COMM 0 5\nDEP sink " + " ".join(BYTE_NAMES) + "\n",
     {**{name: (0, i + 1) for i, name in enumerate(BYTE_NAMES)}, "sink": (4, 8)}),
]

ERROR_CASES = [
    ("numeric_without_header", "OP a BARRIER\nDEPID 0\n", "construct"),
    ("numeric_mixed_named_deps", "DAG_IDS 1\nOP a BARRIER\nDEP a\n", "construct"),
    ("numeric_bad_version", "DAG_IDS 2\n", "construct"),
    ("numeric_header_extra", "DAG_IDS 1 extra\n", "construct"),
    ("numeric_late_header", "OP a BARRIER\nDAG_IDS 1\n", "construct"),
    ("numeric_duplicate_header", "DAG_IDS 1\nDAG_IDS 1\n", "construct"),
    ("numeric_missing_target", "DAG_IDS 1\nDEPID\n", "construct"),
    ("numeric_target_out_of_range", "DAG_IDS 1\nOP a BARRIER\nDEPID 1\n", "construct"),
    ("numeric_pred_out_of_range", "DAG_IDS 1\nOP a BARRIER\nDEPID 0 1\n", "construct"),
    ("numeric_negative", "DAG_IDS 1\nOP a BARRIER\nDEPID -1\n", "construct"),
    ("numeric_partial_integer", "DAG_IDS 1\nOP a BARRIER\nDEPID 0x\n", "construct"),
    ("numeric_overflow", "DAG_IDS 1\nOP a BARRIER\nDEPID 99999999999999999999\n", "construct"),
    ("numeric_cycle", "DAG_IDS 1\nDEPID 0 1\nDEPID 1 0\n"
     "OP a BARRIER\nOP b BARRIER\n", "run"),
    ("unknown_target_before_ops", "DEP ghost a\nOP a COMM 0 1\n", "construct"),
    ("unknown_predecessor_before_ops", "DEP a ghost\nOP a COMM 0 1\n", "construct"),
    ("unknown_target_without_predecessors", "DEP ghost\nOP a COMM 0 1\n", "construct"),
    ("missing_dep_target", "DEP\nOP a COMM 0 1\n", "construct"),
    ("cycle_with_forward_refs", "DEP a b\nOP a COMM 0 1\nDEP b a\nOP b COMM 1 2\n", "run"),
    ("duplicate_after_pool_growth",
     "OP early COMPUTE 1\nOP " + "x" * 70000 + " COMPUTE 2\n"
     "OP early COMPUTE 3\n", "construct"),
    ("unknown_uid_is_long_prefix",
     "OP " + "x" * 1000 + "a COMM 0 1\nDEP " + "x" * 1000 + "\n", "construct"),
]


def table(result, prefix):
    paths = glob.glob(os.path.join(result, prefix + "*"))
    assert len(paths) == 1, f"expected one {prefix} file, got {paths}"
    with open(paths[0]) as f:
        return dict(line.split() for line in f)


def check_success(dag, result, expected):
    timing = glob.glob(os.path.join(result, "trace_timing_*"))
    assert len(timing) == 1
    rows = parse_timing(timing[0])
    records = [line.split() for line in dag.splitlines()]
    definitions = [t for t in records if t and t[0] == "OP"]
    assert list(rows) == [t[1] for t in definitions], "OP/timing row order changed"
    assert set(rows) == set(expected), "operation set changed"
    for t in definitions:
        row = rows[t[1]]
        endpoints = tuple(map(int, t[3:5])) if t[2] == "COMM" else (-1, -1)
        assert row[:3] == (t[2], *endpoints), f"wrong type/endpoints for {t[1]}"
    for uid, times in expected.items():
        assert rows[uid][3:] == times, f"{uid}: {rows[uid][3:]} != {times}"

    edges = sum(len(t) - 2 for t in records if t and t[0] in ("DEP", "DEPID"))
    packets = sum(t[2] == "COMM" for t in definitions)
    makespan = max((end for _, end in expected.values()), default=-1) + 1
    audit = table(result, "trace_validation_")
    assert audit["status"] == "PASS", audit
    assert int(audit["opCount"]) == len(expected)
    assert int(audit["dependencyEdges"]) == edges, "dependency multiplicity changed"
    assert int(audit["commOps"]) == packets
    assert int(audit["makespan"]) == makespan
    for key, value in audit.items():
        if key.endswith("Violations"):
            assert int(value) == 0, (key, value)
    stats = table(result, "statistics_")
    assert int(stats["totalCycles"]) == makespan
    assert int(stats["totalPackets"]) == packets
    assert int(stats["deliveredPackets"]) == packets


def run_cases(graph, mapping, workdir, numeric_enabled=True):
    failures = []
    for name, dag, expected in SUCCESS_CASES:
        path = workdir / (name + ".dag")
        path.write_bytes(dag.encode())
        rc, output, result = sim_runner.run_sim(str(path), str(graph), timeout=60,
                                                mapping=str(mapping))
        try:
            assert rc == 0, f"simulator exit {rc}: {output[-2000:]}"
            check_success(dag, result, expected)
            # Same basename, exact OP names/order, and byte-identical results.
            if numeric_enabled:
                numeric = numeric_dag(dag)
                path.write_bytes(numeric.encode())
                nrc, noutput, nresult = sim_runner.run_sim(str(path), str(graph), timeout=60,
                                                           mapping=str(mapping))
                assert nrc == 0, noutput[-2000:]
                check_success(numeric, nresult, expected)
                originals = {p.name: p.read_bytes() for p in Path(result).iterdir() if p.is_file()}
                converted = {p.name: p.read_bytes() for p in Path(nresult).iterdir() if p.is_file()}
                assert originals == converted, "numeric dependencies changed output bytes"
                shutil.rmtree(nresult)
        except (AssertionError, KeyError, ValueError) as exc:
            failures.append(name)
            print(f"[FAIL] {name}: {exc} (results: {result})")
        else:
            shutil.rmtree(result)
            print(f"[PASS] {name}")

    errors = [case for case in ERROR_CASES if numeric_enabled or not case[0].startswith("numeric_")]
    for name, dag, stage in errors:
        path = workdir / (name + ".dag")
        path.write_bytes(dag.encode())
        rc, output, result = sim_runner.run_sim(str(path), str(graph), timeout=60,
                                                mapping=str(mapping))
        try:
            assert rc != 0, "unexpectedly succeeded"
            assert not glob.glob(os.path.join(result, "statistics_*"))
            if stage == "construct":
                assert ">>> RUNNING" not in output and ("TraceProtocol:" in output or "file not found:" in output)
            else:
                assert ">>> RUNNING" in output
        except AssertionError as exc:
            failures.append(name)
            print(f"[FAIL] {name}: {exc} (results: {result})")
        else:
            shutil.rmtree(result)
            print(f"[PASS] {name}")
    count = len(SUCCESS_CASES) + len(errors)
    print(f"\n{count - len(failures)}/{count} loader cases passed")
    return bool(failures)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--simulator", type=Path)
    parser.add_argument("--named-only", action="store_true")
    args = parser.parse_args()
    if args.simulator:
        binary = str(args.simulator.resolve())
        assert os.path.isfile(binary), binary
    else:
        binary, candidates = sim_runner._find_simulator()
        assert binary, f"simulator not built: {candidates}"
    with tempfile.TemporaryDirectory(prefix="trace_loader_") as tmp:
        workdir = Path(tmp)
        system = workdir / "system.json"
        system.write_text(json.dumps({"decode": {"num_nodes": 4,
                                                 "node_grid": [2, 2], "core_grid": [2, 2]}}))
        graph = CORE.parents[1] / "noc-simulator" / "data" / "Mesh4x4"
        mapping = workdir / "Cores16.csv"
        subprocess.run([sys.executable, str(CORE / "topology_mapper.py"),
                        "--system_config", str(system), "--out", str(mapping)],
                       check=True, capture_output=True)
        with patch.object(sim_runner, "_find_simulator", return_value=(binary, (binary,))):
            return run_cases(graph, mapping, workdir, numeric_enabled=not args.named_only)


if __name__ == "__main__":
    sys.exit(main())
