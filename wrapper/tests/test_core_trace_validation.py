from pathlib import Path
import re
import sys

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from run import (CORES_PER_NODE, ConfigError, StageError,
                 _enforce_core_trace_size, _validate_core_trace_outputs,
                 load_and_validate)  # noqa: E402

REF_CONFIG = Path(__file__).resolve().parents[1] / "examples" / "ref_core_small.toml"
DEFAULT_CONFIG = Path(__file__).resolve().parents[1] / "config.toml"


def _plan(tmp_path: Path, num_nodes: int = 2) -> dict:
    return {
        "outdir": tmp_path / "out",
        "results_dir": tmp_path / "results",
        "iter_file": "decode0",
        "num_nodes": num_nodes,
        "core_max_trace_gib": 1.0,
    }


def _write_complete_tree(plan: dict) -> None:
    for node in range(plan["num_nodes"]):
        idir = plan["outdir"] / "traces" / "decode" / f"node_{node}" / plan["iter_file"]
        idir.mkdir(parents=True)
        for core in range(CORES_PER_NODE):
            (idir / f"core_{core}.csv").write_text("")
    log = plan["results_dir"] / "logs" / "traces.log"
    log.parent.mkdir(parents=True)
    log.write_text("Exported traces for node 0.\n")


def test_complete_clean_core_trace_tree_is_accepted(tmp_path):
    plan = _plan(tmp_path)
    _write_complete_tree(plan)
    assert _validate_core_trace_outputs(plan) == 2 * CORES_PER_NODE


def test_missing_core_file_is_rejected(tmp_path):
    plan = _plan(tmp_path)
    _write_complete_tree(plan)
    (plan["outdir"] / "traces" / "decode" / "node_1" / "decode0" / "core_35.csv").unlink()
    with pytest.raises(StageError, match=r"missing core ids \[35\]"):
        _validate_core_trace_outputs(plan)


def test_unexpected_core_and_node_are_rejected(tmp_path):
    plan = _plan(tmp_path)
    _write_complete_tree(plan)
    node0 = plan["outdir"] / "traces" / "decode" / "node_0" / "decode0"
    (node0 / f"core_{CORES_PER_NODE}.csv").write_text("")
    (plan["outdir"] / "traces" / "decode" / "node_9").mkdir()
    with pytest.raises(StageError, match="unexpected core ids"):
        _validate_core_trace_outputs(plan)


def test_canary_log_is_rejected(tmp_path):
    plan = _plan(tmp_path)
    _write_complete_tree(plan)
    log = plan["results_dir"] / "logs" / "traces.log"
    log.write_text("CANARY: tensor 0:x re-created after being dropped\n")
    with pytest.raises(StageError, match="tensor-lifetime CANARY"):
        _validate_core_trace_outputs(plan)


def test_missing_stage2_log_is_rejected(tmp_path):
    plan = _plan(tmp_path)
    _write_complete_tree(plan)
    (plan["results_dir"] / "logs" / "traces.log").unlink()
    with pytest.raises(StageError, match="missing stage-2 log"):
        _validate_core_trace_outputs(plan)


def test_core_trace_size_cap_uses_actual_file_bytes(tmp_path):
    plan = _plan(tmp_path, num_nodes=1)
    _write_complete_tree(plan)
    trace = (plan["outdir"] / "traces" / "decode" / "node_0" /
             "decode0" / "core_0.csv")
    trace.write_bytes(b"12345678")
    plan["core_max_trace_gib"] = 4 / 1024 ** 3
    with pytest.raises(StageError, match=r"exceeding core_level\.max_trace_gib"):
        _enforce_core_trace_size(plan)


def test_core_trace_size_is_returned_when_below_cap(tmp_path):
    plan = _plan(tmp_path, num_nodes=1)
    _write_complete_tree(plan)
    trace = (plan["outdir"] / "traces" / "decode" / "node_0" /
             "decode0" / "core_0.csv")
    trace.write_bytes(b"12345678")
    assert _enforce_core_trace_size(plan) == 8


def test_default_config_selects_bounded_single_layer_trace():
    plan = load_and_validate(DEFAULT_CONFIG)
    assert plan["core_trace_layers"] == "decode10"
    assert plan["core_max_trace_gib"] == 1.0


@pytest.mark.parametrize(
    ("old", "new", "message"),
    [
        ('trace_layers = "decode10"', 'trace_layers = "all,decode10"',
         "core_level.trace_layers"),
        ("max_trace_gib = 1.0", "max_trace_gib = 0.0",
         "core_level.max_trace_gib"),
        ("max_trace_gib = 1.0", "max_trace_gib = nan",
         "core_level.max_trace_gib"),
    ],
)
def test_invalid_core_trace_scale_config_is_rejected(tmp_path, old, new, message):
    cfg = tmp_path / "bad.toml"
    text = REF_CONFIG.read_text()
    if old.startswith("trace_layers"):
        text = re.sub(r"(?m)^trace_layers\s*=.*$", new, text)
    elif old.startswith("max_trace_gib"):
        text = re.sub(r"(?m)^max_trace_gib\s*=.*$", new, text)
    else:
        assert old in text
        text = text.replace(old, new)
    cfg.write_text(text)
    with pytest.raises(ConfigError, match=message):
        load_and_validate(cfg)
