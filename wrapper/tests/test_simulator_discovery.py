from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run  # noqa: E402
from run import _find_simulator_executable, _simulator_candidates  # noqa: E402


def test_linux_single_config_simulator_is_found(tmp_path):
    simulator = tmp_path / "build" / "simulator"
    simulator.parent.mkdir()
    simulator.touch()

    assert _find_simulator_executable(tmp_path, "linux") == simulator


def test_windows_release_simulator_is_found(tmp_path):
    simulator = tmp_path / "build" / "Release" / "simulator.exe"
    simulator.parent.mkdir(parents=True)
    simulator.touch()

    assert _find_simulator_executable(tmp_path, "win32") == simulator


def test_platform_preferred_location_wins(tmp_path):
    single = tmp_path / "build" / "simulator"
    release = tmp_path / "build" / "Release" / "simulator"
    release.parent.mkdir(parents=True)
    single.touch()
    release.touch()

    assert _find_simulator_executable(tmp_path, "linux") == single


def test_missing_simulator_reports_platform_specific_candidates(tmp_path):
    assert _find_simulator_executable(tmp_path, "linux") is None
    assert _simulator_candidates(tmp_path, "linux") == (
        tmp_path / "build" / "simulator",
        tmp_path / "build" / "Release" / "simulator",
    )


def test_existing_linux_simulator_is_returned_without_build(tmp_path, monkeypatch):
    noc = tmp_path / "noc-simulator"
    simulator = noc / "build" / "simulator"
    simulator.parent.mkdir(parents=True)
    (noc / "src").mkdir()
    (noc / "include").mkdir()
    (noc / "CMakeLists.txt").write_text("")
    simulator.touch()
    monkeypatch.setattr(run, "NOC", noc)
    monkeypatch.setattr(run.sys, "platform", "linux")

    assert run.ensure_simulator_built({"results_dir": tmp_path / "results"}) == simulator
