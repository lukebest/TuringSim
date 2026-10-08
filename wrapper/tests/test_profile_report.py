import importlib.util
from pathlib import Path


spec = importlib.util.spec_from_file_location("profile_report", Path(__file__).with_name("report_profile.py"))
report = importlib.util.module_from_spec(spec)
spec.loader.exec_module(report)


def snapshot(status="complete", exit_code=0):
    return {
        "elapsed_s": 12.5, "exit_code": exit_code, "sample_interval_s": 0.5,
        "initial_machine_memory_kib": {"MemTotal": 64 * 1024**2, "MemAvailable": 60 * 1024**2},
        "stages": [{"name": "adapter", "status": status,
                    "duration_s": 12.0 if status == "complete" else None,
                    "peak_tree_rss_kib": 1024**2, "min_available_kib": 59 * 1024**2,
                    "peak_tree_swap_kib": 0}],
        "children": [{"stage": "adapter", "max_rss_kib": 900000}], "alerts": [],
    }


def test_completed_report_distinguishes_memory_metrics():
    text = report.render(snapshot(), {}, [], "running")
    assert "completed successfully" in text
    assert "12.000 | 1.0000 | 0.8583" in text
    assert "must not be added together" in text
    assert "Observed service state" not in text


def test_interrupted_report_does_not_claim_success():
    text = report.render(snapshot("running", None), {}, [], "failed")
    assert "incomplete or failed" in text
    assert "not completed" in text
    assert "Wrapper exit code: `None`" in text


def test_warning_scan_is_streamed_and_bounded(tmp_path):
    logs = tmp_path / "noc_sim/out/logs"
    logs.mkdir(parents=True)
    (tmp_path / "wrapper.log").write_text("normal progress\nWARNING: example\n")
    (logs / "traces.log").write_text("Operation Add not recognized.\n" * 20)
    counts, examples = report.warning_summary(tmp_path)
    assert sum(counts.values()) == 21
    assert len(examples) == 12
    assert examples[0] == "wrapper.log:2: WARNING: example"


def test_render_keeps_semantic_limitation_visible():
    text = report.render(snapshot(), {"wrapper.log": 1}, ["warning example"])
    assert "SP AllReduce chunk-selection" in text
    assert "separate content tests and semantic audits" in text
    assert "is not fixed" not in text
    assert "Warning/error-like log lines: 1" in text
