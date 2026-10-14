"""Phase 7: fresh all-layer core e2e, then same-DAG identity NoC comparison.

Explicit long-run opt-in. Serial profiling covers the real wrapper, identity
replay and independent post-run audits. Creates unique owned run/evidence
directories, never modifies model/simulator source, and never runs NoC suites
in parallel. See the durable summary.json for completion status.
"""
import argparse
from datetime import datetime
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from profile_run import Profiler, install_hooks, machine_memory, timed_popen_class
from report_profile import warning_summary
from validate_core_mapping import (config_text, key_values, one_file, sha256,
                                    verify_geometry, wrapper_module)

HERE = Path(__file__).resolve().parent
WRAPPER = HERE.parent
REPO = WRAPPER.parent


def save(path, document):
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(document, indent=2) + "\n")
    temporary.replace(path)


def full_config(name):
    outdir = WRAPPER / "run" / name / "core_level/wse_wg/out"
    return (config_text(name, "alltoall", "hierarchical", outdir)
            .replace("skip_generation = true", "skip_generation = false")
            .replace('trace_layers = "decode10"', 'trace_layers = "all"')
            .replace("max_trace_gib = 1.0", "max_trace_gib = 15.0"))


def execute(stage, profiler, callback):
    profiler.begin(stage)
    try:
        result = callback()
    except BaseException:
        profiler.end("failed")
        raise
    profiler.end()
    return result


def command(cmd, log):
    with log.open("w") as stream:
        process = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   text=True, bufsize=1, cwd=REPO)
        for line in process.stdout:
            stream.write(line)
            stream.flush()
            print(line, end="", flush=True)
        code = process.wait()
    if code:
        raise RuntimeError(f"validation command failed (exit {code}); see {log}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-root", type=Path, help="new directory under wrapper/profiling")
    args = parser.parse_args()
    folder = WRAPPER / "profiling"
    folder.mkdir(exist_ok=True)
    if args.output_root:
        root = args.output_root.resolve()
        if not root.is_relative_to(folder.resolve()):
            parser.error("--output-root must be a new directory under wrapper/profiling")
        root.mkdir(parents=True, exist_ok=False)
    else:
        root = Path(tempfile.mkdtemp(prefix="core_mapping_phase7_" +
                    datetime.now().strftime("%Y%m%d_%H%M%S") + "_", dir=folder))
    if shutil.disk_usage(REPO).free < 60 * 1024 ** 3:
        raise RuntimeError("fresh full run needs at least 60 GiB free disk for outputs/spools/replay")
    if machine_memory()["MemAvailable"] < 20 * 1024 ** 2:
        raise RuntimeError("less than 20 GiB available RAM; defer this measured full-size configuration")
    config = root / "config.toml"
    config.write_text(full_config(root.name))
    module = wrapper_module()
    plan = module.load_and_validate(config)
    if plan["level_dir"].exists():
        raise RuntimeError(f"refusing to overwrite an existing run: {plan['level_dir']}")
    initial_config = (REPO / "noc-simulator/config.txt").read_bytes()
    (root / "original_noc_config.txt").write_bytes(initial_config)
    document = {"status": "RUNNING", "phase": "fresh_wrapper", "config": str(config),
                "run_dir": str(plan["level_dir"]), "evidence_dir": str(root),
                "started": datetime.now().astimezone().isoformat(),
                "original_noc_config_sha256": sha256(root / "original_noc_config.txt"),
                "source_sha256": {str(path.relative_to(REPO)): sha256(path) for path in (
                    WRAPPER / "run.py", HERE / "validate_core_mapping_full.py",
                    REPO / "integration/core_level/mapping_optimizer.py",
                    REPO / "wse-workload-generator/src/generate_traces.py",
                    REPO / "noc-simulator/build/simulator")}}
    summary = root / "summary.json"
    save(summary, document)
    print(f"[phase7] run: {plan['level_dir']}\n[phase7] evidence: {root}", flush=True)
    previous_popen, previous_argv = subprocess.Popen, sys.argv
    profiler = None
    status = 1
    try:
        plan["level_dir"].mkdir(parents=True)
        profiler = Profiler(plan["level_dir"] / "monitor", 1.0)
        install_hooks(module, profiler)
        subprocess.Popen = timed_popen_class(profiler, previous_popen)
        sys.argv = [str(WRAPPER / "run.py"), "--config", str(config)]
        status = module.main()
        profiler.close(status)
        profiler = None
        subprocess.Popen = previous_popen
        sys.argv = previous_argv
        if status:
            raise RuntimeError(f"full wrapper failed (exit {status}); see {plan['level_dir'] / 'wrapper.log'}")
        verify_geometry(plan)
        document["optimized_statistics"] = key_values(one_file(plan["results_dir"], "statistics_*"))
        mapping = json.loads(plan["mapping_path"].read_text())
        document["mapping_costs"] = {key: mapping["search"][key] for key in (
            "cost_identity", "cost_node_only", "cost_final")}
        document["dag_sha256"] = sha256(plan["dag_path"])
        document["phase"] = "identity_replay_and_independent_audits"
        save(summary, document)

        post = wrapper_module()  # No hooks from the earlier wrapper run.
        profiler = Profiler(root / "post_monitor", 1.0)
        subprocess.Popen = timed_popen_class(profiler, previous_popen)
        baseline = {**plan, "mapping_enabled": False, "skip_mapper": False,
                    "graph_path": root / "identity/mapper/Cores2016",
                    "results_dir": root / "identity/noc_sim/out",
                    "noc_in_dir": root / "identity/noc_sim/in"}
        with post._tee_console(root / "post_validation.log"):
            execute("identity_topology", profiler, lambda: post.stage_map(baseline))
            verify_geometry(baseline)
            execute("identity_noc", profiler, lambda: post.stage_noc(baseline))
            execute("identity_wrapper_validation", profiler, lambda: post.stage_validate(baseline))
            document["identity_statistics"] = key_values(one_file(baseline["results_dir"], "statistics_*"))
            save(summary, document)
            for label, current in (("optimized", plan), ("identity", baseline)):
                target = root / f"{label}_independent_audit.json"
                execute(label + "_independent_audit", profiler, lambda current=current, target=target, label=label:
                    command([sys.executable, str(HERE / "audit_core_mapping_run.py"),
                             "--dag", str(current["dag_path"]), "--graph", str(current["graph_path"]),
                             "--results-dir", str(current["results_dir"]), "--out", str(target)],
                            root / f"{label}_independent_audit.log"))
                result = json.loads(target.read_text())
                expected = document["mapping_costs"]["cost_final" if label == "optimized" else "cost_identity"]
                if result["packet_hops"] != expected:
                    raise RuntimeError(f"{label} independent hop count differs from optimizer cost")
                document[label + "_independent_audit"] = result
                save(summary, document)
            execute("stage2_source_coverage", profiler, lambda: command([
                sys.executable, str(HERE / "audit_stage2_coverage.py"),
                "--run-dir", str(plan["level_dir"]), "--out", str(root / "stage2_coverage.json")],
                root / "stage2_coverage.log"))
            coverage = json.loads((root / "stage2_coverage.json").read_text())
            document["stage2_coverage"] = {key: value for key, value in coverage.items()
                if key not in {"no_work_rows", "selection_boundary_inputs"}}
            if document["dag_sha256"] != sha256(plan["dag_path"]):
                raise RuntimeError("DAG changed during mapping comparison")
        profiler.close(0)
        profiler = None
        counts, examples = warning_summary(plan["level_dir"])
        document["warning_lines"] = dict(counts)
        document["warning_examples"] = examples
        document["status"] = "PASS"
        document["phase"] = "complete"
        document["finished"] = datetime.now().astimezone().isoformat()
        save(summary, document)
        print(f"[phase7] FULL VALIDATION PASSED: {summary}", flush=True)
    except BaseException as exc:
        document.update(status="FAIL", error=str(exc), finished=datetime.now().astimezone().isoformat())
        save(summary, document)
        raise
    finally:
        subprocess.Popen = previous_popen
        sys.argv = previous_argv
        if profiler is not None:
            profiler.close(status if status else 1)
        if (REPO / "noc-simulator/config.txt").read_bytes() != initial_config:
            document.update(status="FAIL", error="NoC config not restored byte-identically")
            save(summary, document)
            raise RuntimeError("NoC config restore verification failed; original copy saved in evidence")


if __name__ == "__main__":
    main()
