"""Configuration isolation must hold before any destructive stage runs."""
from pathlib import Path
import sys

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run as wrapper_run  # noqa: E402

REFERENCE = Path(__file__).parent / "fixtures" / "ref_node_small.toml"


def _config(tmp_path, level="node_level", extra=""):
    text = REFERENCE.read_text().replace('level = "node_level"', f'level = "{level}"')
    path = tmp_path / "config.toml"
    path.write_text(text.replace("[run]\n", "[run]\n" + extra))
    return path


@pytest.mark.parametrize("level", wrapper_run.LEVELS)
def test_all_default_output_paths_belong_to_selected_level(tmp_path, monkeypatch, level):
    monkeypatch.setattr(wrapper_run, "RUNS", tmp_path / "runs")
    plan = wrapper_run.load_and_validate(_config(tmp_path, level))
    expected = tmp_path / "runs" / "deepseekv3_decode0_alltoall_bpp0" / level
    assert plan["level_dir"] == expected
    for key in ("outdir", "system_json", "dag_path", "mapping_path", "mapping_csv",
                "noc_in_dir", "results_dir"):
        assert plan[key].is_relative_to(expected), key
    mesh = {"node_level": "Mesh 8 7", "core_level": "Mesh 48 42"}[level]  # grid [7, 8]
    assert plan["graph_line"] == mesh and plan["graph_name"] == mesh.replace(" ", "", 1).replace(" ", "x")


def test_missing_level_defaults_to_node_level(tmp_path, monkeypatch):
    monkeypatch.setattr(wrapper_run, "RUNS", tmp_path / "runs")
    config = _config(tmp_path)
    config.write_text(config.read_text().replace('level = "node_level"\n', ''))
    plan = wrapper_run.load_and_validate(config)
    assert plan["level"] == "node_level"
    assert plan["outdir"].is_relative_to(plan["run_dir"] / "node_level")


@pytest.mark.parametrize("level", wrapper_run.LEVELS)
@pytest.mark.parametrize("target", [
    "case/{other}/wse_wg/out", "case/{other}", "case", ".", "..",
    "another/{level}/wse_wg/out", "case/{level}",
    "case/{level}/../{other}/wse_wg/out",
])
def test_overrides_cannot_write_other_level_or_shared_parent(
        tmp_path, monkeypatch, level, target):
    runs = tmp_path / "runs"
    monkeypatch.setattr(wrapper_run, "RUNS", runs)
    other = next(value for value in wrapper_run.LEVELS if value != level)
    outdir = runs / target.format(level=level, other=other)
    config = _config(tmp_path, level, f'name = "case"\noutdir = "{outdir}"\n')
    with pytest.raises(wrapper_run.ConfigError, match="refusing cross-run/level writes"):
        wrapper_run.load_and_validate(config)
    assert not runs.exists()  # Validation has not started cleanup or generation.


@pytest.mark.parametrize("external", [False, True])
def test_safe_output_override_remains_supported(tmp_path, monkeypatch, external):
    runs = tmp_path / "runs"
    monkeypatch.setattr(wrapper_run, "RUNS", runs)
    outdir = tmp_path / "external" if external else runs / "case/node_level/custom"
    config = _config(tmp_path, extra=f'name = "case"\noutdir = "{outdir}"\n')
    assert wrapper_run.load_and_validate(config)["outdir"] == outdir


def test_relative_output_override_cannot_write_core_level(tmp_path, monkeypatch):
    monkeypatch.setattr(wrapper_run, "WRAPPER", tmp_path)
    monkeypatch.setattr(wrapper_run, "RUNS", tmp_path / "runs")
    config = _config(tmp_path, extra='name = "case"\noutdir = "runs/case/core_level/wse_wg/out"\n')
    with pytest.raises(wrapper_run.ConfigError, match="refusing cross-run/level writes"):
        wrapper_run.load_and_validate(config)


@pytest.mark.parametrize("alias_level", [False, True])
def test_symlink_cannot_redirect_node_outputs_into_core(tmp_path, monkeypatch, alias_level):
    runs = tmp_path / "runs"
    monkeypatch.setattr(wrapper_run, "RUNS", runs)
    core = runs / "case/core_level"
    core.mkdir(parents=True)
    (core / "keep").write_text("core evidence")
    alias = runs / "case/node_level" if alias_level else tmp_path / "external_alias"
    try:
        alias.symlink_to(core, target_is_directory=True)
    except OSError:
        pytest.skip("directory symlinks unavailable")
    extra = 'name = "case"\n' + ("" if alias_level else f'outdir = "{alias}/wse_wg/out"\n')
    with pytest.raises(wrapper_run.ConfigError, match="alias|refusing cross-run/level writes"):
        wrapper_run.load_and_validate(_config(tmp_path, extra=extra))
    assert (core / "keep").read_text() == "core evidence"


@pytest.mark.parametrize("stage_alias", [False, True])
def test_default_paths_reject_run_or_generation_symlink_into_core(
        tmp_path, monkeypatch, stage_alias):
    runs = tmp_path / "runs"
    monkeypatch.setattr(wrapper_run, "RUNS", runs)
    core = runs / "existing/core_level"
    core.mkdir(parents=True)
    (core / "keep").write_text("core evidence")
    alias = runs / "case/node_level/wse_wg" if stage_alias else runs / "case"
    alias.parent.mkdir(parents=True, exist_ok=True)
    try:
        alias.symlink_to(core, target_is_directory=True)
    except OSError:
        pytest.skip("directory symlinks unavailable")
    with pytest.raises(wrapper_run.ConfigError, match="alias|refusing cross-run/level writes"):
        wrapper_run.load_and_validate(_config(tmp_path, extra='name = "case"\n'))
    assert (core / "keep").read_text() == "core evidence"


@pytest.mark.parametrize("name", ['"../core_level"', '"/tmp/case"', '".."',
                                  '"."', '"nested\\\\case"', '123'])
def test_run_name_is_not_a_path(tmp_path, name):
    with pytest.raises(wrapper_run.ConfigError, match="single folder name"):
        wrapper_run.load_and_validate(_config(tmp_path, extra=f"name = {name}\n"))
