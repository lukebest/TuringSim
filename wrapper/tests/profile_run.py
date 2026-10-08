"""Run the real wrapper with durable Linux stage/memory instrumentation.

No production source edits: temporary in-process hooks mark stage boundaries.
GNU time records each child command's kernel RSS high-water mark, including
short-lived mapper commands. /proc sampling measures simultaneous process-tree
RSS/swap and machine headroom. These are different metrics, not additive peaks.
"""

import argparse
import csv
from datetime import datetime
import functools
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time


WRAPPER = Path(__file__).resolve().parents[1]
TIME = Path("/usr/bin/time")
TIME_FORMAT = "wall_s %e\nuser_s %U\nsystem_s %S\nmax_rss_kib %M\nexit_code %x"


def proc_tree(root):
    pending, seen, data = [root], set(), []
    while pending:
        pid = pending.pop()
        if pid in seen:
            continue
        seen.add(pid)
        try:
            values = {}
            for line in Path(f"/proc/{pid}/status").read_text().splitlines():
                key, _, value = line.partition(":")
                if key in {"VmRSS", "VmHWM", "VmSwap"}:
                    values[key] = int(value.split()[0])
            pending.extend(map(int, Path(f"/proc/{pid}/task/{pid}/children").read_text().split()))
            data.append({"pid": pid, "rss_kib": values.get("VmRSS", 0),
                         "hwm_kib": values.get("VmHWM", 0), "swap_kib": values.get("VmSwap", 0)})
        except (OSError, ValueError):
            continue  # A child can finish between reads.
    return data


def machine_memory():
    values = {}
    for line in Path("/proc/meminfo").read_text().splitlines():
        key, _, value = line.partition(":")
        if key in {"MemTotal", "MemAvailable", "SwapTotal", "SwapFree"}:
            values[key] = int(value.split()[0])
    return values


class Profiler:
    def __init__(self, folder, interval):
        folder.mkdir()  # Refuse to overwrite earlier profiling evidence.
        self.folder, self.interval = folder, interval
        self.started = time.monotonic()
        self.lock = threading.RLock()
        self.stop = threading.Event()
        self.stages, self.children, self.active, self.alerts = [], [], None, []
        self.initial_memory = machine_memory()
        self.csv_file = (folder / "samples.csv").open("x", newline="")
        self.csv = csv.writer(self.csv_file)
        self.csv.writerow(["timestamp", "elapsed_s", "stage", "tree_rss_kib", "tree_swap_kib",
                           "available_kib", "system_swap_used_kib", "processes_json"])
        self.thread = threading.Thread(target=self.sample_loop, daemon=True)
        self.thread.start()

    def save(self, exit_code=None):
        with self.lock:
            result = {"sample_interval_s": self.interval, "profiler_pid": os.getpid(),
                      "initial_machine_memory_kib": self.initial_memory,
                      "elapsed_s": time.monotonic() - self.started, "exit_code": exit_code,
                      "active_stage": self.active["name"] if self.active else None,
                      "stages": self.stages, "children": self.children, "alerts": self.alerts}
            temporary = self.folder / "stage_resources.json.tmp"
            temporary.write_text(json.dumps(result, indent=2) + "\n")
            temporary.replace(self.folder / "stage_resources.json")

    def sample(self):
        processes, memory = proc_tree(os.getpid()), machine_memory()
        rss = sum(p["rss_kib"] for p in processes)
        swap = sum(p["swap_kib"] for p in processes)
        with self.lock:
            stage = self.active
            if stage:
                stage["samples"] += 1
                stage["peak_tree_rss_kib"] = max(stage["peak_tree_rss_kib"], rss)
                stage["peak_tree_swap_kib"] = max(stage["peak_tree_swap_kib"], swap)
                stage["min_available_kib"] = min(stage["min_available_kib"], memory["MemAvailable"])
                stage["latest_tree_rss_kib"] = rss
                stage["latest_available_kib"] = memory["MemAvailable"]
            self.csv.writerow([datetime.now().astimezone().isoformat(timespec="milliseconds"),
                               round(time.monotonic() - self.started, 3),
                               stage["name"] if stage else "between_stages", rss, swap,
                               memory["MemAvailable"], memory["SwapTotal"] - memory["SwapFree"],
                               json.dumps(processes, separators=(",", ":"))])
            self.csv_file.flush()
            if memory["MemAvailable"] < 2 * 1024 ** 2 and not self.alerts:
                message = {"elapsed_s": time.monotonic() - self.started,
                           "available_kib": memory["MemAvailable"], "kind": "available_memory_below_2_gib"}
                self.alerts.append(message)
                print(f"[profile] WARNING: machine MemAvailable is {memory['MemAvailable']/1024**2:.2f} GiB", flush=True)

    def sample_loop(self):
        while not self.stop.wait(self.interval):
            try:
                self.sample()
                self.save()
            except Exception as exc:
                with self.lock:
                    self.alerts.append({"kind": "sampler_error", "message": repr(exc)})

    def begin(self, name):
        with self.lock:
            if self.active:
                raise RuntimeError(f"stage already active: {self.active['name']}")
            self.active = {"name": name, "start_elapsed_s": time.monotonic() - self.started,
                           "start_timestamp": datetime.now().astimezone().isoformat(),
                           "duration_s": None, "status": "running", "samples": 0,
                           "peak_tree_rss_kib": 0, "peak_tree_swap_kib": 0,
                           "min_available_kib": self.initial_memory["MemTotal"]}
            self.stages.append(self.active)
        self.sample()
        self.save()
        print(f"[profile] START {name}", flush=True)

    def end(self, status="complete"):
        self.sample()
        with self.lock:
            stage = self.active
            if stage is None:
                return
            stage["duration_s"] = time.monotonic() - self.started - stage["start_elapsed_s"]
            stage["status"] = status
            self.active = None
        self.save()
        print(f"[profile] END {stage['name']}: {stage['duration_s']:.3f}s, "
              f"sampled tree peak {stage['peak_tree_rss_kib']/1024**2:.3f} GiB", flush=True)

    def close(self, exit_code):
        self.stop.set()
        self.thread.join()
        if self.active:
            self.end("interrupted")
        self.save(exit_code)
        self.csv_file.close()


def timed_popen_class(profiler, original):
    class TimedPopen(original):
        def __init__(self, args, *positional, **kwargs):
            if isinstance(args, (str, bytes)) or kwargs.get("shell"):
                raise ValueError("profiling requires list-form, shell=False commands")
            with profiler.lock:
                ordinal = len(profiler.children)
                self.record = {"ordinal": ordinal, "stage": profiler.active["name"] if profiler.active else None,
                               "command": list(map(str, args)), "start_elapsed_s": time.monotonic() - profiler.started}
                profiler.children.append(self.record)
            self.resource_file = profiler.folder / f"child_{ordinal:02d}.time"
            self.recorded = False
            command = [str(TIME), "-f", TIME_FORMAT, "-o", str(self.resource_file), "--", *args]
            super().__init__(command, *positional, **kwargs)
            self.record["time_pid"] = self.pid

        def wait(self, *args, **kwargs):
            result = super().wait(*args, **kwargs)
            if not self.recorded:
                self.recorded = True
                with profiler.lock:
                    self.record["duration_s"] = time.monotonic() - profiler.started - self.record["start_elapsed_s"]
                    self.record["returncode"] = result
                    for line in self.resource_file.read_text().splitlines():
                        fields = line.split()
                        if len(fields) == 2 and fields[0] in {"wall_s", "user_s", "system_s", "max_rss_kib", "exit_code"}:
                            self.record[fields[0]] = float(fields[1]) if fields[0].endswith("_s") else int(fields[1])
                profiler.save()
            return result
    return TimedPopen


def install_hooks(wrapper, profiler):
    def instrument(attribute, label):
        original = getattr(wrapper, attribute)
        @functools.wraps(original)
        def measured(*args, **kwargs):
            profiler.begin(label)
            try:
                result = original(*args, **kwargs)
            except BaseException:
                profiler.end("failed")
                raise
            profiler.end()
            return result
        setattr(wrapper, attribute, measured)

    original_generation = wrapper.stage_generate
    original_traces = wrapper._run_stage2_traces
    def generation(plan):
        profiler.begin("wse_stage1")
        try:
            original_generation(plan)
        except BaseException:
            if profiler.active:
                profiler.end("failed")
            raise
        if profiler.active:
            profiler.end()
    def traces(plan):
        profiler.end()
        profiler.begin("wse_stage2")
        try:
            original_traces(plan)
        except BaseException:
            profiler.end("failed")
            raise
        profiler.end()
        profiler.begin("generation_postflight")
    wrapper.stage_generate, wrapper._run_stage2_traces = generation, traces
    for attribute, label in [("prepare_run_artifacts", "prepare"), ("stage_adapt", "adapter"),
                             ("stage_optimize", "mapping_opt"), ("stage_map", "topology_mapper"),
                             ("stage_noc", "noc"), ("stage_validate", "validation")]:
        instrument(attribute, label)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path)
    parser.add_argument("--sample-seconds", type=float, default=0.5)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.sample_seconds <= 0 or not TIME.is_file():
        parser.error("requires GNU time and a positive sampling interval")
    original_popen = subprocess.Popen
    if args.self_test:
        with tempfile.TemporaryDirectory(prefix="wrapper_profile_smoke_") as temporary:
            profiler = Profiler(Path(temporary) / "monitor", 0.02)
            try:
                subprocess.Popen = timed_popen_class(profiler, original_popen)
                profiler.begin("smoke")
                subprocess.run([sys.executable, "-c", "import time; x=bytearray(32*1024**2); time.sleep(.1)"], check=True)
                profiler.end()
                assert profiler.children[0]["max_rss_kib"] > 32 * 1024
                assert profiler.stages[0]["peak_tree_rss_kib"] > 32 * 1024
                print("Profiler smoke test PASS")
            finally:
                subprocess.Popen = original_popen
                profiler.close(0)
        return 0
    if not args.config:
        parser.error("--config is required")
    spec = importlib.util.spec_from_file_location("profiled_wrapper", WRAPPER / "run.py")
    wrapper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(wrapper)
    config = args.config.resolve()
    plan = wrapper.load_and_validate(config)
    if plan["skip_generation"] or plan["level"] != "core_level":
        parser.error("this profiler's generation split requires a fresh core-level run")
    plan["level_dir"].mkdir(parents=True, exist_ok=True)
    profiler = Profiler(plan["level_dir"] / "monitor", args.sample_seconds)
    result = 1
    try:
        install_hooks(wrapper, profiler)
        subprocess.Popen = timed_popen_class(profiler, original_popen)
        sys.argv = [str(WRAPPER / "run.py"), "--config", str(config)]
        result = wrapper.main()
        return result
    finally:
        subprocess.Popen = original_popen
        profiler.close(result)


if __name__ == "__main__":
    sys.exit(main())
