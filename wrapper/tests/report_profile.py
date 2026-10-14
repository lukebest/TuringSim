"""Write a durable per-stage summary of a monitored wrapper run.

The optional watcher observes an existing user service; it never starts,
stops, retries, or changes the workload. Only small profiling/log files are
read. Large DAGs and timing tables are intentionally not loaded.
"""

import argparse
from collections import Counter
import json
from pathlib import Path
import re
import subprocess
import time


LABELS = {
    "prepare": "Artifact preparation",
    "wse_stage1": "WSE Stage 1: node graphs/CSVs",
    "wse_stage2": "WSE Stage 2: core traces",
    "generation_postflight": "Generation postflight/provenance",
    "adapter": "Core adapter",
    "mapping_opt": "Mapping optimization",
    "topology_mapper": "Topology mapper",
    "noc": "NoC simulation (including DAG loading)",
    "validation": "Wrapper streaming validation",
}
WARNING = re.compile(r"\b(?:WARNING|WARN|ERROR|CANARY|Traceback|Unsupported)\b|not recognized", re.I)


def warning_summary(base):
    counts, examples = Counter(), []
    paths = [base / "wrapper.log", *sorted((base / "noc_sim/out/logs").glob("*.log"))]
    for path in paths:
        if not path.is_file():
            continue
        with path.open(errors="replace") as stream:
            for number, line in enumerate(stream, 1):
                if WARNING.search(line):
                    counts[str(path.relative_to(base))] += 1
                    if len(examples) < 12:
                        examples.append(f"{path.relative_to(base)}:{number}: {line.strip()}")
    return counts, examples


def render(data, counts, examples, service_state=None):
    successful = data.get("exit_code") == 0 and all(
        stage["status"] == "complete" for stage in data["stages"])
    status = "Wrapper completed successfully" if successful else "Wrapper incomplete or failed"
    lines = ["# Fresh full-model resource summary", "", status + ".", "",
             f"Wrapper exit code: `{data.get('exit_code')}`. "
             f"Profiler elapsed wall time: **{data['elapsed_s']:.1f} s**.", ""]
    if service_state and not successful:
        lines += [f"Observed service state: `{service_state}`.", ""]
    lines += ["## Stage measurements", "",
              "| Stage | Wall time (s) | Peak process-tree RSS (GiB) | Peak child RSS (GiB) | Minimum machine available (GiB) | Peak tree swap (GiB) | Status |",
              "|---|---:|---:|---:|---:|---:|---|"]
    for stage in data["stages"]:
        children = [child["max_rss_kib"] for child in data["children"]
                    if child.get("stage") == stage["name"] and "max_rss_kib" in child]
        duration = stage.get("duration_s")
        duration_text = f"{duration:.3f}" if duration is not None else "not completed"
        child_text = f"{max(children)/1024**2:.4f}" if children else "not recorded"
        lines.append(f"| {LABELS.get(stage['name'], stage['name'])} | {duration_text} | "
                     f"{stage['peak_tree_rss_kib']/1024**2:.4f} | {child_text} | "
                     f"{stage['min_available_kib']/1024**2:.3f} | "
                     f"{stage['peak_tree_swap_kib']/1024**2:.4f} | {stage['status']} |")
    measured = [stage for stage in data["stages"] if stage.get("duration_s") is not None]
    if measured:
        slowest = max(measured, key=lambda stage: stage["duration_s"])
        largest = max(data["stages"], key=lambda stage: stage["peak_tree_rss_kib"])
        lines += ["", f"Longest measured stage: **{LABELS.get(slowest['name'], slowest['name'])}** "
                  f"({slowest['duration_s']:.1f} s).",
                  f"Largest measured RSS: **{LABELS.get(largest['name'], largest['name'])}** "
                  f"({largest['peak_tree_rss_kib']/1024**2:.3f} GiB)."]
    initial = data["initial_machine_memory_kib"]
    lines += ["", "## Interpretation", "",
              f"Machine RAM: {initial['MemTotal']/1024**2:.2f} GiB; initial available RAM: "
              f"{initial['MemAvailable']/1024**2:.2f} GiB.", "",
              f"Tree RSS is sampled every {data['sample_interval_s']} seconds and includes the wrapper, "
              "profiler, and current descendants. Short spikes between samples can be missed. "
              "Child RSS is GNU time's kernel high-water mark, not the sum of simultaneous children. "
              "These peaks must not be added together. Shared pages may be counted more than once "
              "in process-tree RSS; file-cache usage is not included in RSS. Available RAM is "
              "machine-wide and can also change due to unrelated applications.", "",
              "Current Stage 2 streams rendered instructions; tensor state can still dominate RAM. "
              "The bpp=0 adapter spools DAG text to disk, retaining mainly barrier metadata. "
              "TraceProtocol retains the dependency graph, and simulation packet histories can "
              "grow over time. Wrapper validation streams the files. Core mapping now optimizes "
              "node blocks and internal core positions; older profiles may instead measure the "
              "identity placeholder. Interpret these measurements using the recorded source version.", "",
              "## Warnings and validation limits", "",
              f"Warning/error-like log lines: {sum(counts.values())}. Counts across different logs "
              "can include duplicate messages."]
    if counts:
        lines.append("")
    for path, count in counts.items():
        lines.append(f"- `{path}`: {count}")
    if examples:
        lines += ["", "First matching messages:", "", "```text", *examples, "```"]
    if data["alerts"]:
        lines += ["", "Profiler alerts:", "", "```json", json.dumps(data["alerts"], indent=2), "```"]
    lines += ["", "A wrapper PASS verifies the emitted DAG's timing, dependencies and packet "
              "accounting, not numerical model execution. SP AllReduce chunk-selection "
              "correctness requires separate content tests and semantic audits; a resource "
              "profiling PASS alone does not establish it.", "",
              "Raw evidence: `monitor/stage_resources.json`, `monitor/samples.csv`, "
              "`monitor/child_*.time`, `wrapper.log`, and `noc_sim/out/logs/`.", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run-dir", type=Path, required=True)
    parser.add_argument("--watch", action="store_true")
    parser.add_argument("--unit", help="existing user service; required for --watch")
    args = parser.parse_args()
    if args.watch and not args.unit:
        parser.error("--watch requires --unit")
    base = args.run_dir.resolve()
    source = base / "monitor/stage_resources.json"
    state = None
    while True:
        data = json.loads(source.read_text())
        if not args.watch or data.get("exit_code") is not None:
            break
        state = subprocess.check_output(
            ["systemctl", "--user", "show", args.unit, "--property=SubState", "--value"], text=True).strip()
        if state not in {"running", "start", "start-pre", "start-post"}:
            # Reread after the service became terminal, so a final profiler
            # write cannot race the previous snapshot.
            data = json.loads(source.read_text())
            break
        time.sleep(10)
    counts, examples = warning_summary(base)
    target = base / "resource_summary.md"
    with target.open("x") as stream:
        stream.write(render(data, counts, examples, state))
    print(f"Saved {target}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
