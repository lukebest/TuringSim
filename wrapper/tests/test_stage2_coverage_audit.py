"""Mutation guards for the independent, read-only coverage auditor."""

import csv
import hashlib
import json
from pathlib import Path
import sys
from types import SimpleNamespace

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from audit_stage2_coverage import audit, expected_work, match_owner
from replay_stage2_coverage import ring_role_findings


NODE_HEADER = ["uid", "operation", "memory_footprint (B)", "num_ops (MAC)",
               "hbm_reads (B)", "network_data (B)", "comm. group", "Dimensions"]
GRAPH_HEADER = ["uid", "Op Type", "Inputs", "Outputs", "Attributes"]


def write_csv(path, header, rows):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter=";")
        writer.writerow(header)
        writer.writerows(rows)


def fixture(tmp_path):
    output = tmp_path / "wse_wg/out"
    output.mkdir(parents=True)
    (output / ".wrapper_generation_manifest.json").write_text(json.dumps({
        "stage2": {"arguments": {"iteration": "decode0", "layers": "decode0", "dtype": "fp16"}},
    }))
    (tmp_path / "wse_wg/in").mkdir()
    (tmp_path / "wse_wg/in/system.json").write_text(json.dumps({
        "decode": {"node_grid": [1, 1], "core_grid": [1, 2]},
    }))
    node = output / "nodes/decode/node_0/decode0.csv"
    write_csv(node, NODE_HEADER, [
        ["decode0_first", "Linear", 0, 4, 0, 0, "N/A", "[1, 2] x [2, 2] -> [1, 2]"],
        ["decode0_first_view", "View", 0, 0, 0, 0, "N/A", "[1, 2] -> [1, 1, 2]"],
        ["decode0_add", "Add", 0, 0, 0, 0, "N/A", "[1, 1, 2]"],
        ["decode0_gate", "Barrier", 0, 0, 0, 0, "[0]", "N/A"],
    ])
    graph = output / "graph/node_0/decode0.csv"
    write_csv(graph, GRAPH_HEADER, [
        ["decode0_first", "Linear", "['0:queries']", "['0:x']", ""],
        ["decode0_first_view", "View", "['0:x']", "['0:v']", ""],
        ["decode0_add", "Add", "['0:v', '0:v']", "['0:y']", ""],
    ])
    cross = hashlib.md5(b"cross_layer_00_1").hexdigest()[:16]
    gate = hashlib.md5(b"decode0_gate0_1").hexdigest()[:16]
    core0 = output / "traces/decode/node_0/decode0/core_0.csv"
    core0.parent.mkdir(parents=True)
    core0.write_text(
        "0 READ 0 4 ;decode0_first_gemm\n"
        "1 READ 0 8 ;decode0_first_gemm\n"
        "2 GEMM 1 2 2 [0 1] ;decode0_first_gemm\n"
        "3 WRITE 0 4 [2] ;decode0_first_gemm\n"
        f"4 BARRIER {cross} ;cross_layer_0\n"
        "5 READ 0 4 ;decode0_add_add_0\n"
        "6 READ 0 4 ;decode0_add_add_0\n"
        "7 ADD 1 1 2 [5 6] ;decode0_add_add_0\n"
        "8 WRITE 0 4 [7] ;decode0_add_add_0\n"
        f"9 BARRIER {gate} ;decode0_gate\n"
    )
    core1 = core0.with_name("core_1.csv")
    core1.write_text(f"0 BARRIER {cross} ;cross_layer_0\n1 BARRIER {gate} ;decode0_gate\n")
    results = tmp_path / "noc_sim/out"
    results.mkdir(parents=True)
    timing = results / "trace_timing_fixture"
    timing.write_text(
        "uid type src dst fireCycle endCycle\n"
        "c0_i2 COMPUTE -1 -1 0 1\n"
        "c0_i7 COMPUTE -1 -1 1 2\n"
        f"b_{cross}_0 BARRIER -1 -1 1 1\n"
        f"b_{gate}_0 BARRIER -1 -1 2 2\n"
    )
    return output, core0, core1, graph, node, timing


def issue_kinds(tmp_path):
    result = audit(tmp_path)
    assert result["status"] == "FAIL"
    return {issue["kind"] for issue in result["issues"]}


def network_fixture(tmp_path):
    output, core, core1, graph, node, timing = fixture(tmp_path)
    (tmp_path / "wse_wg/in/system.json").write_text(json.dumps({
        "decode": {"node_grid": [1, 2], "core_grid": [1, 1]},
    }))
    node.write_text(node.read_text().replace("decode0_add;Add;0;0;0;0;N/A;",
                                            "decode0_add;Unicast;0;0;0;0;1;")
                    .replace(";[0];N/A", ";[0, 1];N/A"))
    graph.write_text(graph.read_text().replace("decode0_add;Add;", "decode0_add;Unicast;")
                     .replace("['0:v', '0:v']", "['0:v']").replace("['0:y']", "['1:y']"))
    write_csv(output / "nodes/decode/node_1/decode0.csv", NODE_HEADER,
              [["decode0_gate", "Barrier", 0, 0, 0, 0, "[0, 1]", "N/A"]])
    write_csv(output / "graph/node_1/decode0.csv", GRAPH_HEADER, [])
    cross = hashlib.md5(b"cross_layer_00").hexdigest()[:16]
    gate = hashlib.md5(b"decode0_gate0_1").hexdigest()[:16]
    core.write_text(
        "0 READ 0 4 ;decode0_first_gemm\n"
        "1 READ 0 8 ;decode0_first_gemm\n"
        "2 GEMM 1 2 2 [0 1] ;decode0_first_gemm\n"
        "3 WRITE 0 4 [2] ;decode0_first_gemm\n"
        f"4 BARRIER {cross} ;cross_layer_0\n"
        "5 COPY 0 1 4 ;decode0_add_unicast_0\n"
        f"6 BARRIER {gate} ;decode0_gate\n"
    )
    remote = output / "traces/decode/node_1/decode0/core_0.csv"
    remote.parent.mkdir(parents=True)
    remote.write_text(f"0 BARRIER {gate} ;decode0_gate\n")
    core1.unlink()  # Only this synthetic fixture file; the layout is now two nodes.
    timing.write_text(
        "uid type src dst fireCycle endCycle\n"
        "c0_i2 COMPUTE -1 -1 0 1\n"
        "c0_i5 COMM 0 1 1 3\n"
        f"b_{cross}_0 BARRIER -1 -1 1 1\n"
        f"b_{gate}_0 BARRIER -1 -1 3 3\n"
    )
    return core


def test_small_complete_coverage_and_metadata_chain_pass(tmp_path):
    fixture(tmp_path)
    result = audit(tmp_path)
    assert result["status"] == "PASS"
    assert result["selected_rows"] == 4
    assert result["source_dependency_checks"] == 1
    assert result["expected_macs"] == result["actual_macs"] == 4


def test_missing_compute_is_detected(tmp_path):
    _, core, *_ = fixture(tmp_path)
    core.write_text(core.read_text().replace("GEMM 1 2 2 [0 1]", "READ 0 4"))
    assert "work_total_mismatch" in issue_kinds(tmp_path)


def test_wrong_add_bytes_are_detected(tmp_path):
    _, core, *_ = fixture(tmp_path)
    core.write_text(core.read_text().replace("5 READ 0 4", "5 READ 0 3"))
    assert "work_total_mismatch" in issue_kinds(tmp_path)


def test_missing_metadata_graph_row_is_detected(tmp_path):
    _, _, _, graph, *_ = fixture(tmp_path)
    graph.write_text("\n".join(line for line in graph.read_text().splitlines()
                               if not line.startswith("decode0_first_view;")) + "\n")
    assert "graph_row_missing_or_wrong_type" in issue_kinds(tmp_path)


def test_missing_barrier_participant_is_detected(tmp_path):
    _, _, core1, *_ = fixture(tmp_path)
    core1.write_text(core1.read_text().splitlines()[0] + "\n")
    assert "stage1_barrier_wrong_members" in issue_kinds(tmp_path)


def test_early_consumer_through_metadata_is_detected(tmp_path):
    *_, timing = fixture(tmp_path)
    timing.write_text(timing.read_text().replace("c0_i7 COMPUTE -1 -1 1 2", "c0_i7 COMPUTE -1 -1 0 1"))
    assert "source_dependency_timing" in issue_kinds(tmp_path)


def test_unknown_instruction_comment_is_detected(tmp_path):
    _, core, *_ = fixture(tmp_path)
    core.write_text(core.read_text().replace(";decode0_add_add_0", ";orphan"))
    with pytest.raises(ValueError, match="no Stage-1 owner"):
        audit(tmp_path)


def test_uid_matching_uses_longest_boundary_prefix():
    rows = {"decode0_first": {}, "decode0_first_view": {}}
    assert match_owner("decode0_first_view_tile_0", rows) == "decode0_first_view"
    assert match_owner("decode0_firstly", rows) is None


def test_small_communication_fixture_passes(tmp_path):
    network_fixture(tmp_path)
    result = audit(tmp_path)
    assert result["status"] == "PASS"
    assert result["expected_remote_bytes"] == result["actual_remote_bytes"] == 4


@pytest.mark.parametrize("replacement", ["COPY 0 1 3", "COPY 0 0 4", "READ 0 4"])
def test_missing_wrong_volume_or_wrong_peer_communication_is_detected(tmp_path, replacement):
    core = network_fixture(tmp_path)
    core.write_text(core.read_text().replace("COPY 0 1 4", replacement))
    assert "communication_byte_mismatch" in issue_kinds(tmp_path)


@pytest.mark.parametrize(("kind", "dims", "group", "expected"), [
    ("AlltoAll", "[3, 1, 8] -> [1, 2] -> [1, 2]", "[0, 1]", {1: 32}),
    ("AlltoAll", "[0, 1, 8] -> [0, 0] -> [0, 0]", "[0, 1]", {}),
    ("AllReduce", "[2, 8]", "[0, 1]", {1: 32}),
    ("Multicast", "[1, 1, 8]", "[0, 1, 2]", {1: 16, 2: 16}),
    ("Unicast", "[1, 1, 8]", "1", {1: 16}),
])
def test_collective_byte_oracles(kind, dims, group, expected):
    _, pairs = expected_work({"operation": kind, "Dimensions": dims,
                              "comm. group": group}, 0, 2)
    assert pairs == expected


def test_attention_oracle_counts_pe_and_both_gemms():
    counts, _ = expected_work({"operation": "MLAAbsorbAttention", "Dimensions":
        "Q: [2, 1, 4, 8], KV: [2, 3, 8], PE: [2, 3, 2] -> [2, 1, 4, 8]"}, 0, 2)
    assert counts["macs"] == 2 * 4 * 3 * (8 + 2 + 8)


def test_sum_oracle_uses_n_minus_one_additions():
    counts, _ = expected_work({"operation": "Sum", "Dimensions":
        "[3, 1, 8] -> 0 -> [1, 1, 8]"}, 0, 2)
    assert counts == {"vector_elements": 16, "read_bytes": 48, "write_bytes": 16}


def test_unsupported_operation_has_no_silent_audit_exemption():
    with pytest.raises(ValueError, match="no audit oracle"):
        expected_work({"operation": "FutureCompute", "Dimensions": "[2]"}, 0, 2)


@pytest.mark.parametrize(("node", "group", "use_global_id", "mismatches"), [
    (0, [0, 4], True, 0),
    (4, [0, 4], True, 3),
    (4, [0, 4], False, 0),
    (1, [1, 5], True, 3),
    (5, [1, 5], False, 0),
    (5, [4, 5, 6, 7], True, 0),
])
def test_ring_role_oracle_detects_strided_global_id_bug(node, group, use_global_id, mismatches):
    count = len(group)
    chunk_rank = node if use_global_id else group.index(node)
    tiles = {index: SimpleNamespace(indices=[(index * 4, (index + 1) * 4)])
             for index in range(count)}
    layer = SimpleNamespace(
        uid="decode0_allreduce", comm_group=group, send_tiles=tiles,
        stage1_ops={step: SimpleNamespace(send0_tile=tiles[(chunk_rank - step) % count])
                    for step in range(count - 1)},
        reduce_ops={step: SimpleNamespace(in_tiles=[tiles[(chunk_rank - step - 1) % count]])
                    for step in range(count - 1)},
        stage2_ops={step: SimpleNamespace(send_tile=tiles[(chunk_rank - step + 1) % count])
                    for step in range(count - 1)},
    )
    checks, findings = ring_role_findings(layer, node)
    assert checks == 3 * (count - 1)
    assert len(findings) == mismatches
