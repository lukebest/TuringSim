"""Small tests for the independent phase-6 oracle, including forward edges."""
import importlib.util
from pathlib import Path

import pytest

SPEC = importlib.util.spec_from_file_location("mapping_comparison", Path(__file__).with_name("validate_core_mapping.py"))
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


@pytest.fixture
def inputs(tmp_path):
    dag, timing, graph = [tmp_path / name for name in ("test.dag", "timing", "graph")]
    # Operation order is not execution order. Compute 0 depends on forward op 2.
    dag.write_text("DAG_IDS 1\nOP 0 COMPUTE 4\nOP 1 BARRIER\nOP 2 COMM 0 1\n"
                   "DEPID 0 2\nDEPID 1 0\n")
    timing.write_text("uid type src dst fireCycle endCycle\n"
                      "0 COMPUTE -1 -1 2 6\n1 BARRIER -1 -1 6 6\n2 COMM 0 1 0 2\n")
    graph.write_text("HeadLine 2 1 0\nNodeLine 0 0 0 MeshCore\nNodeLine 1 1 0 MeshCore\n")
    return dag, timing, graph, {"totalCycles": "7", "totalPackets": "1", "deliveredPackets": "1"}


def test_oracle_forward_reference(inputs):
    audit = MODULE.independent_audit(*inputs)
    assert audit["status"] == "PASS"
    assert audit["ops"] == 3 and audit["edges"] == 2 and audit["roots"] == 1
    assert audit["packet_hops"] == 1 and audit["makespan"] == 7


def test_numeric_dependencies_retain_human_labels(inputs):
    for path in inputs[:2]:
        text = path.read_text()
        if path == inputs[0]:
            text = text.replace("OP 0 ", "OP c0_i2 ").replace("OP 1 ", "OP barrier_hash ").replace("OP 2 ", "OP c1_i4 ")
        else:
            text = text.replace("\n0 ", "\nc0_i2 ").replace("\n1 ", "\nbarrier_hash ").replace("\n2 ", "\nc1_i4 ")
        path.write_text(text)
    assert MODULE.independent_audit(*inputs)["edges"] == 2


@pytest.mark.parametrize("before,after", [
    ("0 COMPUTE -1 -1 2 6", "0 COMPUTE -1 -1 1 5"),
    ("0 COMPUTE -1 -1 2 6", "0 COMPUTE -1 -1 2 7"),
    ("1 BARRIER -1 -1 6 6", "1 BARRIER -1 -1 6 7"),
    ("2 COMM 0 1 0 2", "2 COMM 0 1 0 1"),
    ("2 COMM 0 1 0 2", "2 COMM 1 0 0 2"),
    ("2 COMM 0 1 0 2", "2 COMM 0 1 1 3"),
    ("2 COMM 0 1 0 2", "3 COMM 0 1 0 2"),
])
def test_oracle_detects_bad_timing(inputs, before, after):
    inputs[1].write_text(inputs[1].read_text().replace(before, after))
    with pytest.raises(ValueError):
        MODULE.independent_audit(*inputs)


def test_oracle_detects_missing_reference(inputs):
    inputs[0].write_text(inputs[0].read_text().replace("DEPID 0 2", "DEPID 0 3"))
    with pytest.raises(ValueError, match="dependency violated"):
        MODULE.independent_audit(*inputs)


def test_oracle_detects_extra_timing(inputs):
    with inputs[1].open("a") as stream:
        stream.write("3 BARRIER -1 -1 0 0\n")
    with pytest.raises(ValueError, match="extra timing"):
        MODULE.independent_audit(*inputs)


def test_oracle_detects_bad_statistics(inputs):
    inputs[3]["deliveredPackets"] = "0"
    with pytest.raises(ValueError, match="statistics mismatch"):
        MODULE.independent_audit(*inputs)


@pytest.mark.parametrize("mode", ["alltoall", "multicast"])
@pytest.mark.parametrize("variant", ["identity", "node_only", "hierarchical"])
def test_comparison_presets_are_valid_and_only_mapping_changes(tmp_path, mode, variant):
    cfg = tmp_path / "config.toml"
    cfg.write_text(MODULE.config_text("phase6_config_unit_test", mode, variant,
                                      MODULE.WRAPPER / "profiling/phase6_test_inputs"))
    plan = MODULE.wrapper_module().load_and_validate(cfg)
    assert plan["level"] == "core_level" and plan["core_trace_layers"] == "decode10"
    assert plan["skip_generation"] == (variant != "identity")
    assert plan["mapping_enabled"] == (variant != "identity")
    assert plan["mapping_params"]["core_rounds"] == (0 if variant == "node_only" else 10)
    assert plan["bpp"] == 0 and plan["phases"]["decode"]["moe_comm"] == mode


def test_comparison_refuses_unowned_existing_run(tmp_path, monkeypatch):
    from types import SimpleNamespace
    existing = tmp_path / "existing_run"
    existing.mkdir()
    sentinel = existing / "keep"
    sentinel.write_text("user data")
    monkeypatch.setattr(MODULE, "wrapper_module", lambda: SimpleNamespace(
        load_and_validate=lambda _: {"level_dir": existing}))
    with pytest.raises(ValueError, match="refusing to overwrite"):
        MODULE.run_wrapper(tmp_path / "config.toml", tmp_path / "evidence")
    assert sentinel.read_text() == "user data"
