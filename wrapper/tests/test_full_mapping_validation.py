"""Unit checks only; the opt-in full-model validator is never started by pytest."""
import importlib.util
from pathlib import Path

SPEC = importlib.util.spec_from_file_location("full_mapping_validation", Path(__file__).with_name("validate_core_mapping_full.py"))
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def test_full_preset_is_fresh_hierarchical_and_level_isolated(tmp_path):
    path = tmp_path / "config.toml"
    path.write_text(MODULE.full_config("phase7_config_unit_test"))
    plan = MODULE.wrapper_module().load_and_validate(path)
    assert plan["level"] == "core_level"
    assert plan["core_trace_layers"] == "all"
    assert plan["bpp"] == 0 and plan["bsz"] == 8
    assert plan["iter_file"] == "decode0"
    assert not plan["skip_generation"] and not plan["skip_mapping"] and not plan["skip_mapper"]
    assert plan["mapping_enabled"] and plan["mapping_params"]["core_rounds"] == 10
    assert plan["outdir"] == plan["level_dir"] / "wse_wg/out"
    assert plan["phases"]["decode"]["moe_comm"] == "alltoall"
    assert plan["core_max_trace_gib"] == 15


def test_checkpoint_publication(tmp_path):
    path = tmp_path / "summary.json"
    MODULE.save(path, {"status": "RUNNING"})
    MODULE.save(path, {"status": "PASS"})
    import json
    assert json.loads(path.read_text())["status"] == "PASS"
    assert not path.with_suffix(".json.tmp").exists()
