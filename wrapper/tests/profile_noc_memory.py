"""Replay an existing NoC config without generation, adaptation, or mapping.

Linux-only: sample /proc RSS/PSS and DAG-read position; GNU time records peak
RSS independently. Outputs go to a new directory, never over old results.
"""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import time


def proc_values(path):
    values = {}
    for line in path.read_text().splitlines():
        key, separator, value = line.partition(":")
        if separator and value.strip().split() and value.strip().split()[0].isdigit():
            values[key] = int(value.strip().split()[0])
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--simulator", type=Path, required=True)
    parser.add_argument("--config", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--sample-seconds", type=float, default=0.5)
    args = parser.parse_args()
    if args.sample_seconds <= 0:
        parser.error("--sample-seconds must be positive")
    config = args.config.resolve().read_bytes()
    entries = config.decode().splitlines()
    dag = Path(next(line.split(maxsplit=1)[1] for line in entries
                    if line.startswith("TraceProtocol "))).resolve()
    if not dag.is_file():
        parser.error(f"missing DAG: {dag}")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    (output / "results").mkdir()
    (output / "config.txt").write_bytes(config)
    simulator = args.simulator.resolve()
    (output / "metadata.json").write_text(json.dumps({
        "simulator": str(simulator), "simulator_sha256": hashlib.sha256(simulator.read_bytes()).hexdigest(),
        "source_config": str(args.config.resolve()), "dag": str(dag), "dag_bytes": dag.stat().st_size,
        "sample_seconds": args.sample_seconds, "OMP_NUM_THREADS": "1",
    }, indent=2) + "\n")
    started = time.monotonic()
    fields = ["seconds", "pid", "stage", "dag_pass", "dag_position", "rss_kib", "hwm_kib",
              "swap_kib", "pss_kib", "private_dirty_kib", "anonymous_kib", "available_kib"]
    rows = []
    simulator_pid = None
    dag_pass, previous_position, previous_stage = 0, None, None
    with (output / "noc.log").open("w") as log, (output / "samples.csv").open("w") as samples:
        writer = csv.DictWriter(samples, fieldnames=fields)
        writer.writeheader()
        process = subprocess.Popen([
            "/usr/bin/time", "-v", "-o", str(output / "simulator.time"),
            str(simulator), "--config", str(output / "config.txt"), "--data", str(args.config.resolve().parent), "--results-dir", str(output / "results")],
            cwd=output, stdout=log, stderr=subprocess.STDOUT,
            env=dict(os.environ, OMP_NUM_THREADS="1"), start_new_session=True)
        try:
            while process.poll() is None:
                try:
                    if simulator_pid is None:
                        children = Path(f"/proc/{process.pid}/task/{process.pid}/children").read_text().split()
                        if children:
                            simulator_pid = int(children[0])
                    if simulator_pid is not None:
                        proc = Path(f"/proc/{simulator_pid}")
                        status = proc_values(proc / "status")
                        smaps = proc_values(proc / "smaps_rollup")
                        text = (output / "noc.log").read_text(errors="replace")
                        stage = ("export" if ">>> Created file" in text else
                                 "execution" if ">>> RUNNING" in text else "loading")
                        position = None
                        if stage == "loading":
                            for fd in (proc / "fd").iterdir():
                                try:
                                    if fd.resolve() == dag:
                                        position = proc_values(proc / "fdinfo" / fd.name)["pos"]
                                        break
                                except FileNotFoundError:
                                    continue
                            if position is not None:
                                if previous_position is None or position < previous_position:
                                    dag_pass += 1
                                previous_position = position
                        memory = proc_values(Path("/proc/meminfo"))
                        row = dict(zip(fields, [round(time.monotonic() - started, 3), simulator_pid,
                            stage, dag_pass, position, status.get("VmRSS", 0), status.get("VmHWM", 0),
                            status.get("VmSwap", 0), smaps.get("Pss", 0), smaps.get("Private_Dirty", 0),
                            smaps.get("Anonymous", 0), memory["MemAvailable"]]))
                        writer.writerow(row)
                        samples.flush()
                        rows.append(row)
                        if (stage, dag_pass) != previous_stage:
                            print(f"[memory] {stage}, DAG pass {dag_pass}: {row['seconds']}s, "
                                  f"RSS {row['rss_kib'] / 2**20:.3f} GiB", flush=True)
                            previous_stage = (stage, dag_pass)
                except (FileNotFoundError, ProcessLookupError):
                    pass
                time.sleep(args.sample_seconds)
        finally:
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGTERM)
                process.wait()
    summary = {"exit_code": process.returncode, "wall_seconds": time.monotonic() - started,
               "max_sampled_swap_kib": max((row["swap_kib"] for row in rows), default=0), "stages": {}}
    for stage in ("loading", "execution", "export"):
        group = [row for row in rows if row["stage"] == stage]
        if group:
            summary["stages"][stage] = {
                "first_sample_seconds": group[0]["seconds"], "last_sample_seconds": group[-1]["seconds"],
                "peak_rss_kib": max(row["rss_kib"] for row in group),
                "peak_pss_kib": max(row["pss_kib"] for row in group),
            }
    (output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary, indent=2), flush=True)
    return process.returncode


if __name__ == "__main__":
    raise SystemExit(main())
