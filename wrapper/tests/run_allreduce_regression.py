"""One-shot, fail-fast validation pipeline for the 2026-10-06 AllReduce fix.

Observe the already-started small alltoall service, then run its audits, fresh
small multicast and audits, and a fresh full alltoall regression and coverage
audit. All outputs are isolated from older validation runs. No retries.
"""

import json
import os
from pathlib import Path
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parents[2]
WRAPPER = ROOT / "wrapper"
STATE = WRAPPER / "run/allreduce_validation_20261006.json"
STEPS = []


def save(status):
    temporary = STATE.with_suffix(".json.tmp")
    temporary.write_text(json.dumps({"status": status, "steps": STEPS}, indent=2) + "\n")
    temporary.replace(STATE)


def command(label, args, base):
    log = base / f"{label}.log"
    resources = base / f"{label}.time"
    record = {"name": label, "status": "running", "command": list(map(str, args)),
              "log": str(log), "resources": str(resources)}
    STEPS.append(record)
    save("running")
    print(f"START {label}: {base.name} ({base.parent.name})", flush=True)
    started = time.monotonic()
    with log.open("x") as stream:
        result = subprocess.run(["/usr/bin/time", "-v", "-o", str(resources),
                                 "--", *map(str, args)], cwd=ROOT,
                                stdout=stream, stderr=subprocess.STDOUT)
    record.update(duration_s=time.monotonic() - started, exit_code=result.returncode,
                  status="PASS" if result.returncode == 0 else "FAIL")
    save("running" if result.returncode == 0 else "FAIL")
    print(f"END {label}: {record['status']} ({record['duration_s']:.1f}s)", flush=True)
    if result.returncode:
        raise RuntimeError(f"{label} failed; see {log}")


def base_for(kind):
    return WRAPPER / f"run/validation_allreduce_{kind}_20261006/core_level"


def profile(kind):
    base = base_for(kind)
    base.mkdir(parents=True, exist_ok=True)
    command(f"profile_{kind}", [sys.executable, WRAPPER / "tests/profile_run.py",
            "--config", WRAPPER / f"examples/validation_allreduce_{kind}.toml"], base)
    data = json.loads((base / "monitor/stage_resources.json").read_text())
    if data["exit_code"] != 0 or any(s["status"] != "complete" for s in data["stages"]):
        raise RuntimeError(f"incomplete profiled wrapper run: {base}")


def audits(kind, replay):
    base = base_for(kind)
    command(f"coverage_{kind}", [sys.executable, WRAPPER / "tests/audit_stage2_coverage.py",
            "--run-dir", base, "--out", base / "coverage_audit.json"], base)
    if replay:
        command(f"semantics_{kind}", [sys.executable, WRAPPER / "tests/replay_stage2_coverage.py",
                "--run-dir", base, "--out-dir", base / "coverage_replay"], base)
    command(f"report_{kind}", [sys.executable, WRAPPER / "tests/report_profile.py",
            "--run-dir", base], base)


def main():
    if STATE.exists():
        raise SystemExit(f"refusing to overwrite validation state: {STATE}")
    os.environ["OMP_NUM_THREADS"] = "1"
    os.environ["PYTHONUNBUFFERED"] = "1"
    save("waiting_for_small_alltoall")
    unit = "wrapper-allreduce-small-alltoall-20261006.service"
    while True:
        state = subprocess.check_output(["systemctl", "--user", "show", unit,
                                         "--property=SubState", "--value"], text=True).strip()
        if state not in {"running", "start", "start-pre", "start-post"}:
            break
        time.sleep(2)
    data = json.loads((base_for("small_alltoall") / "monitor/stage_resources.json").read_text())
    if data["exit_code"] != 0 or any(s["status"] != "complete" for s in data["stages"]):
        raise RuntimeError("small alltoall wrapper run did not complete successfully")
    audits("small_alltoall", replay=True)
    profile("small_multicast")
    audits("small_multicast", replay=True)
    # Do not pay for another full instrumented generation. Small replays
    # verify actual ring roles; full coverage checks fresh traces and timings.
    profile("full_alltoall")
    audits("full_alltoall", replay=False)
    save("PASS")
    print("ALLREDUCE REGRESSION PIPELINE PASS", flush=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        save("FAIL")
        print(f"VALIDATION FAILED: {exc}", file=sys.stderr, flush=True)
        raise
