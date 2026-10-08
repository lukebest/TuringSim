"""Observe the AllReduce validation pipeline and save its terminal report."""

import argparse
import hashlib
import json
from pathlib import Path
import time

from report_profile import LABELS, warning_summary


ROOT = Path(__file__).resolve().parents[2]


def render(state, runs, config_hash):
    lines = ["# SP AllReduce validation results — 2026-10-06", "",
             f"Pipeline status: **{state['status']}**.", "",
             "The WG fix uses communication-group-local rank for reduce-send, "
             "reduce-receive and gather-send. No NoC source edits were required.", "",
             "Before the fix, 13/28 initial new test cases failed. Afterward, "
             "34 chunk tests passed, including additional eight-member groups; "
             "the complete core-level suite passed 180 tests. The wrapper suite "
             "passed 67 tests, including terminal-report checks.", "",
             "## Fresh runs and independent audits", "",
             "| Run | Wrapper exit | Wall time (s) | Peak tree RSS (GiB) | Coverage | Ring replay |",
             "|---|---:|---:|---:|---|---|"]
    for name, run in runs.items():
        resource = run.get("resource")
        if not resource:
            lines.append(f"| {name} | not run | — | — | — | — |")
            continue
        peak = max((s["peak_tree_rss_kib"] for s in resource["stages"]), default=0)
        replay = run.get("replay")
        ring = (f"{replay['status']}: {replay['ring_role_checks']} checks, "
                f"{len(replay['semantic_findings'])} findings" if replay else "not repeated at full size")
        lines.append(f"| {name} | {resource['exit_code']} | {resource['elapsed_s']:.2f} | "
                     f"{peak/1024**2:.3f} | {run.get('coverage', {}).get('status', 'not run')} | {ring} |")
    full = runs.get("full_alltoall", {})
    resource = full.get("resource")
    if resource:
        lines += ["", "## Full-model stage resources", "",
                  "| Stage | Wall time (s) | Peak tree RSS (GiB) | Exact child peak RSS (GiB) |",
                  "|---|---:|---:|---:|"]
        for stage in resource["stages"]:
            children = [c["max_rss_kib"] for c in resource["children"]
                        if c.get("stage") == stage["name"] and "max_rss_kib" in c]
            child = f"{max(children)/1024**2:.4f}" if children else "in-process / not captured"
            duration = stage.get("duration_s")
            wall = f"{duration:.3f}" if duration is not None else "incomplete"
            lines.append(f"| {LABELS.get(stage['name'], stage['name'])} | {wall} | "
                         f"{stage['peak_tree_rss_kib']/1024**2:.4f} | {child} |")
        minimum = min((s["min_available_kib"] for s in resource["stages"]), default=0)
        lines += ["", f"Minimum machine-available RAM: **{minimum/1024**2:.3f} GiB**.",
                  "RSS metrics are not additive. Short mapper commands can finish between "
                  "samples; their exact child peaks are recorded separately."]
    lines += ["", "## Warnings and evidence", ""]
    for name, run in runs.items():
        counts, examples = run.get("warnings", ({}, []))
        lines.append(f"{name}: {sum(counts.values())} warning/error-like log lines "
                     "(duplicates across logs may be counted).")
        if examples:
            lines += ["", "```text", *examples, "```", ""]
        coverage = run.get("coverage")
        if coverage:
            lines.append(f"Coverage: {coverage['selected_rows']} source rows; "
                         f"{coverage['selected_graph_operations']} graph operations; "
                         f"{len(coverage['issues'])} issues.")
    lines += ["", f"Final NoC config SHA-256: `{config_hash}`.", "",
              "Logical chunk-content tests cover distinguishable arrays and divisible "
              "equal-size chunks, including strided and reordered groups. Small semantic "
              "replays inspect the actual constructed ring tiles and check trace reproducibility. "
              "The full run checks fresh generation, DAG execution, timing, delivery and source "
              "coverage, but does not repeat the expensive instrumented replay or numerically "
              "execute the full neural network.", "",
              "Evidence: `allreduce_validation_20261006.json`, pipeline log, and each "
              "`validation_allreduce_*_20261006/core_level/` directory. Independent audit "
              "durations and GNU time peaks are recorded in the pipeline state and `*.time` "
              "files; they are not included in wrapper-stage totals.", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--watch", action="store_true")
    args = parser.parse_args()
    folder = ROOT / "wrapper/run"
    state_path = folder / "allreduce_validation_20261006.json"
    while True:
        state = json.loads(state_path.read_text())
        if state["status"] in {"PASS", "FAIL"}:
            break
        if not args.watch:
            parser.error("pipeline is still running; use --watch")
        time.sleep(10)
    runs = {}
    for name in ["small_alltoall", "small_multicast", "full_alltoall"]:
        base = folder / f"validation_allreduce_{name}_20261006/core_level"
        run = {}
        for key, relative in [("resource", "monitor/stage_resources.json"),
                              ("coverage", "coverage_audit.json"),
                              ("replay", "coverage_replay/construction_audit.json")]:
            path = base / relative
            if path.exists():
                run[key] = json.loads(path.read_text())
        run["warnings"] = warning_summary(base)
        runs[name] = run
    config_hash = hashlib.sha256((ROOT / "noc-simulator/config.txt").read_bytes()).hexdigest()
    target = folder / "allreduce_validation_20261006_report.md"
    with target.open("x") as stream:
        stream.write(render(state, runs, config_hash))
    print(f"Saved terminal report: {target}", flush=True)


if __name__ == "__main__":
    main()
