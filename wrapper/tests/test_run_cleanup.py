import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run as wrapper_run  # noqa: E402

prepare_run_artifacts = wrapper_run.prepare_run_artifacts


STAGE_DIRS = ("wse_wg", "adapter", "map_opt", "mapper", "noc_sim")


def _plan(level_dir: Path, **overrides) -> dict:
    plan = {
        "level": level_dir.name,
        "level_dir": level_dir,
        "skip_generation": False,
        "skip_mapping": False,
        "skip_mapper": False,
        "mapping_enabled": True,
    }
    plan.update(overrides)
    return plan


def _populate(level_dir: Path) -> None:
    for name in STAGE_DIRS:
        path = level_dir / name
        path.mkdir(parents=True)
        (path / "old-artifact").write_text(name)
    logs = level_dir / "noc_sim" / "out" / "logs"
    logs.mkdir(parents=True)
    (logs / "generation.log").write_text("generation evidence")
    (logs / "traces.log").write_text("trace evidence")
    (logs / "noc.log").write_text("old simulation")
    (level_dir / "noc_sim" / "out" / "statistics_old").write_text("old result")
    (level_dir / "noc_sim" / "in").mkdir()
    (level_dir / "noc_sim" / "in" / "config.txt").write_text("old config")
    (level_dir / "wrapper.log").write_text("previous session\n")


@pytest.mark.parametrize("level,other", [
    ("core_level", "node_level"), ("node_level", "core_level"),
])
def test_fresh_run_clears_all_stage_artifacts_but_preserves_log_and_other_level(
        tmp_path, level, other):
    level_dir = tmp_path / "run" / "case" / level
    sibling = level_dir.parent / other
    _populate(level_dir)
    (sibling / "adapter").mkdir(parents=True)
    (sibling / "adapter" / "keep").write_text("sibling")

    prepare_run_artifacts(_plan(level_dir))

    assert all(not (level_dir / name).exists() for name in STAGE_DIRS)
    assert (level_dir / "wrapper.log").read_text() == "previous session\n"
    assert (sibling / "adapter" / "keep").read_text() == "sibling"


def test_skip_flags_preserve_only_the_explicitly_reused_artifacts(tmp_path):
    level_dir = tmp_path / "run" / "case" / "node_level"
    _populate(level_dir)

    prepare_run_artifacts(_plan(
        level_dir,
        skip_generation=True,
        skip_mapping=True,
        skip_mapper=True,
    ))

    assert (level_dir / "wse_wg" / "old-artifact").is_file()
    assert (level_dir / "map_opt" / "old-artifact").is_file()
    assert (level_dir / "mapper" / "old-artifact").is_file()
    assert not (level_dir / "adapter").exists()
    assert not (level_dir / "noc_sim" / "old-artifact").exists()
    assert not (level_dir / "noc_sim" / "in").exists()
    assert not (level_dir / "noc_sim" / "out" / "statistics_old").exists()
    assert not (level_dir / "noc_sim" / "out" / "logs" / "noc.log").exists()
    assert (level_dir / "noc_sim" / "out" / "logs" / "generation.log").is_file()
    assert (level_dir / "noc_sim" / "out" / "logs" / "traces.log").is_file()


def test_disabled_mapping_clears_an_old_mapping_even_when_skip_mapping_is_set(tmp_path):
    level_dir = tmp_path / "run" / "case" / "core_level"
    _populate(level_dir)

    prepare_run_artifacts(_plan(
        level_dir,
        skip_generation=True,
        skip_mapping=True,
        skip_mapper=True,
        mapping_enabled=False,
    ))

    assert not (level_dir / "map_opt").exists()
    assert (level_dir / "wse_wg").is_dir()
    assert (level_dir / "mapper").is_dir()


def test_dry_run_does_not_clear_stage_artifacts(tmp_path, monkeypatch):
    level_dir = tmp_path / "run" / "case" / "core_level"
    _populate(level_dir)
    plan = _plan(level_dir)

    monkeypatch.setattr(wrapper_run, "WRAPPER", tmp_path)
    monkeypatch.setattr(wrapper_run, "load_and_validate", lambda _path: plan)
    monkeypatch.setattr(wrapper_run, "print_plan", lambda _plan: None)
    monkeypatch.setattr(
        sys, "argv", ["run.py", "--config", "unused.toml", "--dry-run"])

    assert wrapper_run.main() == 0
    assert all((level_dir / name / "old-artifact").is_file()
               for name in STAGE_DIRS)
