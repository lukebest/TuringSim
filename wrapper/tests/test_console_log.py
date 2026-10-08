import importlib.util
import io
import sys
from pathlib import Path


WRAPPER_DIR = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("wrapper_run_console_log", WRAPPER_DIR / "run.py")
run = importlib.util.module_from_spec(spec)
spec.loader.exec_module(run)


def test_tee_console_mirrors_stdout_and_stderr_and_appends(tmp_path, monkeypatch):
    stdout = io.StringIO()
    stderr = io.StringIO()
    monkeypatch.setattr(sys, "stdout", stdout)
    monkeypatch.setattr(sys, "stderr", stderr)
    log = tmp_path / "a" / "wrapper.log"

    with run._tee_console(log):
        print("first stdout")
        print("first stderr", file=sys.stderr)
    with run._tee_console(log):
        print("second session")

    assert stdout.getvalue() == "first stdout\nsecond session\n"
    assert stderr.getvalue() == "first stderr\n"
    assert log.read_text(encoding="utf-8") == (
        "first stdout\nfirst stderr\nsecond session\n"
    )
