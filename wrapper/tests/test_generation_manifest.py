import json
from pathlib import Path
import sys

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run as wrapper_run  # noqa: E402
from run import (GENERATION_MANIFEST, StageError,  # noqa: E402
                 _generation_manifest_document, _validate_generation_manifest,
                 _write_generation_manifest, load_and_validate)

REF_CONFIG = Path(__file__).resolve().parents[1] / "examples" / "ref_core_small.toml"


def _plan(tmp_path: Path) -> dict:
    plan = load_and_validate(REF_CONFIG)
    plan["outdir"] = tmp_path / "out"
    plan["system_json"] = tmp_path / "in" / "system.json"
    plan["results_dir"] = tmp_path / "results"
    return plan


def test_matching_manifest_allows_reuse(tmp_path):
    plan = _plan(tmp_path)
    path = _write_generation_manifest(plan)

    assert path == plan["outdir"] / GENERATION_MANIFEST
    _validate_generation_manifest(plan)


def test_missing_manifest_rejects_unverifiable_reuse(tmp_path):
    plan = _plan(tmp_path)

    with pytest.raises(StageError, match="provenance manifest .* is missing"):
        _validate_generation_manifest(plan)


def test_corrupt_manifest_is_rejected(tmp_path):
    plan = _plan(tmp_path)
    path = plan["outdir"] / GENERATION_MANIFEST
    path.parent.mkdir(parents=True)
    path.write_text("not JSON")

    with pytest.raises(StageError, match="provenance manifest .* is invalid"):
        _validate_generation_manifest(plan)


def test_batch_size_mismatch_is_reported(tmp_path):
    generated = _plan(tmp_path)
    _write_generation_manifest(generated)
    requested = dict(generated)
    requested["bsz"] = generated["bsz"] + 1

    with pytest.raises(StageError, match=r"stage1\.arguments\.bsz"):
        _validate_generation_manifest(requested)


def test_core_trace_layer_mismatch_is_reported(tmp_path):
    generated = _plan(tmp_path)
    _write_generation_manifest(generated)
    requested = dict(generated)
    requested["core_trace_layers"] = "decode11"

    with pytest.raises(StageError, match=r"stage2\.arguments\.layers"):
        _validate_generation_manifest(requested)


def test_downstream_knobs_do_not_invalidate_generation_artifacts(tmp_path):
    plan = _plan(tmp_path)
    changed = dict(plan)
    changed.update({
        "bpp": 65536,
        "core_gemm_rate": plan["core_gemm_rate"] * 2,
        "core_elem_rate": plan["core_elem_rate"] * 2,
        "core_max_trace_gib": plan["core_max_trace_gib"] * 2,
        "routing": ["BestEffortXYRouting"],
        "arbiters": ["DirectionalArbiter ESWN"],
    })

    assert _generation_manifest_document(changed) == _generation_manifest_document(plan)


def test_manifest_records_generator_and_config_fingerprints(tmp_path):
    manifest = _generation_manifest_document(_plan(tmp_path))

    assert manifest["schema_version"] == 1
    assert len(manifest["stage1"]["source_sha256"]) == 64
    assert len(manifest["stage1"]["model_config"]["sha256"]) == 64
    assert len(manifest["stage2"]["source_sha256"]) == 64
    assert len(manifest["stage2"]["tiling_config_sha256"]) == 64
    json.dumps(manifest)


def test_completed_generation_is_certified_before_trace_size_rejection(
        tmp_path, monkeypatch):
    plan = _plan(tmp_path)
    plan["skip_generation"] = False
    plan["core_max_trace_gib"] = 4 / 1024 ** 3
    trace = (plan["outdir"] / "traces" / "decode" / "node_0" /
             plan["iter_file"] / "core_0.csv")

    class CompletedProcess:
        stdout = ()

        @staticmethod
        def wait():
            return 0

    popen_calls = 0

    def complete_generation(*_args, **_kwargs):
        nonlocal popen_calls
        popen_calls += 1
        if popen_calls == 2:  # Stage 2 has now produced the trace tree.
            trace.parent.mkdir(parents=True)
            trace.write_bytes(b"12345678")
        return CompletedProcess()

    monkeypatch.setattr(wrapper_run, "WRAPPER", tmp_path)
    monkeypatch.setattr(wrapper_run, "write_system_json", lambda _plan: None)
    monkeypatch.setattr(wrapper_run.subprocess, "Popen", complete_generation)
    monkeypatch.setattr(
        wrapper_run, "_csv_counts",
        lambda current: (current["num_nodes"], current["num_nodes"]))
    monkeypatch.setattr(
        wrapper_run, "_validate_core_trace_outputs",
        lambda current: current["num_nodes"] * wrapper_run.CORES_PER_NODE)

    with pytest.raises(StageError, match=r"exceeding core_level\.max_trace_gib"):
        wrapper_run.stage_generate(plan)

    manifest_path = plan["outdir"] / GENERATION_MANIFEST
    assert manifest_path.is_file()
    _validate_generation_manifest(plan)


def test_failed_stage2_preserves_old_traces_but_not_certificate(tmp_path, monkeypatch):
    plan = _plan(tmp_path)
    plan['skip_generation'] = False
    trace = plan['outdir'] / 'traces/decode/node_0/decode0/core_0.csv'
    trace.parent.mkdir(parents=True)
    trace.write_bytes(b'previous completed trace\n')
    manifest = _write_generation_manifest(plan)
    calls = []

    class Process:
        stdout = ()

        def wait(self):
            return 1 if len(calls) == 2 else 0

    def generate(command, **kwargs):
        calls.append(command)
        return Process()

    monkeypatch.setattr(wrapper_run, 'WRAPPER', tmp_path)
    monkeypatch.setattr(wrapper_run, 'write_system_json', lambda _plan: None)
    monkeypatch.setattr(wrapper_run.subprocess, 'Popen', generate)
    monkeypatch.setattr(wrapper_run, '_csv_counts',
                        lambda current: (current['num_nodes'], current['num_nodes']))
    with pytest.raises(StageError, match='generate_traces failed'):
        wrapper_run.stage_generate(plan)

    assert not manifest.exists()
    assert trace.read_bytes() == b'previous completed trace\n'
    assert calls[1][calls[1].index('--trace_storage') + 1] == 'stream'
