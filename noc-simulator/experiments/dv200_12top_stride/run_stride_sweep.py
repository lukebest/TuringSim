#!/usr/bin/env python3
"""Sweep read-only Hit/Miss bandwidth vs stride with Auto CS.

Stride 256 B .. 20 KiB step 256 B. Core spacing instr_offset = 512 * stride
(Auto CS for 64 KiB tile / 128 B req). Bandwidth = bytesRead / simulatedNs.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import csv
import os
import subprocess
import sys
import threading
from pathlib import Path

EXP = Path(__file__).resolve().parent
NOC = EXP.parent.parent
REPO = NOC.parent
DATA = NOC / "data" / "dv200_12top"
MEM = REPO / "memory-simulator" / "data"
CORE = REPO / "core-simulator" / "data"
SIM = NOC / "build" / "simulator"
SYSTEM = DATA / "system.cfg"

HIT_PA = "0x932ee5e2d6"
MISS_PA = "0x932ee5e2c0"
REQ = 128
RD_TILE = 65536
RD = 65536
CORES = 120
EXPECTED_READS = 61440
EXPECTED_BYTES = 7864320  # 120 * 65536

STRIDE_MIN = 256
STRIDE_MAX = 20 * 1024  # 20480
STRIDE_STEP = 256

SUMMARY_FIELDS = [
    "mode",
    "stride",
    "instr_offset",
    "status",
    "GBps",
    "simulatedNs",
    "warmupNs",
    "drained",
    "readsCompleted",
    "bytesRead",
    "bytesWritten",
    "haTagHit",
    "haTagMiss",
    "haHbmRdBytes",
    "haL2RdBytes",
    "skipped",
]


def strides() -> list[int]:
    return list(range(STRIDE_MIN, STRIDE_MAX + 1, STRIDE_STEP))


def case_name(mode: str, stride: int) -> str:
    return f"{mode}_{stride}"


def write_workload(path: Path, mode: str, stride: int) -> int:
    instr_offset = (RD_TILE // REQ) * stride  # Auto CS = 512 * stride
    base = HIT_PA if mode == "hit" else MISS_PA
    common = (
        f"kernel=aic_access a={base} req={REQ} stride={stride} "
        f"rd_tile={RD_TILE} rd={RD} wr=0 instr_offset={instr_offset} "
        f"loop=1 block_dim={CORES} block_offset=0 out=write"
    )
    if mode == "hit":
        text = (
            f"microbench id=0 warmup=1 {common}\n"
            f"microbench id=1 warmup=0 {common}\n"
        )
    else:
        text = f"microbench id=0 warmup=0 {common}\n"
    path.write_text(text)
    return instr_offset


def write_config(case_dir: Path, mode: str, workload: Path) -> None:
    tokens = [
        f"workload={workload}",
        f"corecfg={CORE / 'dv200_12top_aicore.cfg'}",
        f"cores={CORES}",
        "mem=ha",
        "haExclude=0x254,0x255",
        "haProxy=off",
        f"hacfg={MEM / 'dv200_12top_hha.cfg'}",
        f"l2cfg={MEM / 'dv200_12top_l2buffer.cfg'}",
        f"hbmcfg={MEM / 'dv200_12top_hbm.cfg'}",
        "coc=on",
        f"coccfg={MEM / 'dv200_12top_coc.cfg'}",
        "intlv=daw",
        f"dawcfg={MEM / 'dv200_12top_daw.cfg'}",
        "bwSampleNs=512",
        "maxNs=50000",
    ]
    if mode == "miss":
        tokens.append("ha.l2_alloc_on_read_miss=0")
    (case_dir / "config.txt").write_text(
        f"numRepeats 1\nMultiRing {SYSTEM}\nCoreProtocol {' '.join(tokens)}\n"
    )


def parse_stats(path: Path) -> dict[str, float]:
    out: dict[str, float] = {}
    for line in path.read_text().splitlines():
        parts = line.split()
        if len(parts) >= 2:
            try:
                out[parts[0]] = float(parts[1])
            except ValueError:
                pass
    return out


def accept(mode: str, st: dict[str, float]) -> tuple[bool, str]:
    if st.get("drained", 0) != 1:
        return False, "not drained"
    if st.get("bytesWritten", -1) != 0:
        return False, "bytesWritten != 0"
    if st.get("readsCompleted", 0) != EXPECTED_READS:
        return False, f"readsCompleted={st.get('readsCompleted')}"
    if st.get("bytesRead", 0) != EXPECTED_BYTES:
        return False, f"bytesRead={st.get('bytesRead')}"
    if mode == "hit":
        if st.get("haTagMiss", -1) != 0:
            return False, f"hit haTagMiss={st.get('haTagMiss')}"
        if st.get("haHbmRdBytes", -1) != 0:
            return False, f"hit haHbmRdBytes={st.get('haHbmRdBytes')}"
    else:
        if st.get("haTagHit", -1) != 0:
            return False, f"miss haTagHit={st.get('haTagHit')}"
        if st.get("haHbmRdBytes", 0) != EXPECTED_BYTES:
            return False, f"miss haHbmRdBytes={st.get('haHbmRdBytes')}"
    return True, "ok"


def row_from_stats(
    mode: str, stride: int, instr_offset: int, st: dict[str, float], skipped: bool, status: str
) -> dict:
    ns = st.get("simulatedNs", 0.0)
    b = st.get("bytesRead", 0.0)
    return {
        "mode": mode,
        "stride": stride,
        "instr_offset": instr_offset,
        "status": status,
        "GBps": (b / ns) if ns else 0.0,
        "simulatedNs": ns,
        "warmupNs": st.get("warmupNs", 0.0),
        "drained": int(st.get("drained", 0)),
        "readsCompleted": int(st.get("readsCompleted", 0)),
        "bytesRead": int(st.get("bytesRead", 0)),
        "bytesWritten": int(st.get("bytesWritten", 0)),
        "haTagHit": int(st.get("haTagHit", 0)),
        "haTagMiss": int(st.get("haTagMiss", 0)),
        "haHbmRdBytes": int(st.get("haHbmRdBytes", 0)),
        "haL2RdBytes": int(st.get("haL2RdBytes", 0)),
        "skipped": int(skipped),
    }


def try_load_existing(case_dir: Path, mode: str, stride: int, instr_offset: int) -> dict | None:
    results = case_dir / "results"
    stats_files = sorted(results.glob("statistics_*")) if results.exists() else []
    if not stats_files:
        return None
    st = parse_stats(stats_files[-1])
    ok, reason = accept(mode, st)
    if not ok:
        return None
    return row_from_stats(mode, stride, instr_offset, st, skipped=True, status=reason)


def run_one(mode: str, stride: int, out_root: Path, resume: bool) -> dict:
    name = case_name(mode, stride)
    case_dir = out_root / name
    case_dir.mkdir(parents=True, exist_ok=True)
    results = case_dir / "results"
    results.mkdir(parents=True, exist_ok=True)

    workload = case_dir / "workload.cfg"
    instr_offset = write_workload(workload, mode, stride)
    write_config(case_dir, mode, workload)

    if resume:
        existing = try_load_existing(case_dir, mode, stride, instr_offset)
        if existing is not None:
            return existing

    env = {**os.environ, "OMP_NUM_THREADS": "1"}
    proc = subprocess.run(
        [
            str(SIM),
            "--config",
            str(case_dir / "config.txt"),
            "--data",
            str(NOC / "data"),
            "--results-dir",
            str(results),
        ],
        cwd=str(case_dir),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        env=env,
    )
    (case_dir / "console.log").write_text(proc.stdout or "")
    stats_files = sorted(results.glob("statistics_*"))
    if proc.returncode != 0 or not stats_files:
        tail = (proc.stdout or "").strip().splitlines()
        msg = tail[-1] if tail else f"rc={proc.returncode}"
        return row_from_stats(
            mode,
            stride,
            instr_offset,
            {},
            skipped=False,
            status=f"FAIL {msg}",
        )

    st = parse_stats(stats_files[-1])
    ok, reason = accept(mode, st)
    status = "ok" if ok else f"ACCEPT_FAIL {reason}"
    return row_from_stats(mode, stride, instr_offset, st, skipped=False, status=status)


def write_summary(path: Path, rows: list[dict]) -> None:
    rows_sorted = sorted(rows, key=lambda r: (r["mode"], int(r["stride"])))
    with path.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=SUMMARY_FIELDS)
        w.writeheader()
        for row in rows_sorted:
            w.writerow(row)


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--jobs", type=int, default=2)
    p.add_argument("--out", type=Path, default=EXP / "out" / "sweep_auto_cs")
    p.add_argument("--modes", nargs="*", choices=("hit", "miss"), default=["hit", "miss"])
    p.add_argument("--stride-min", type=int, default=STRIDE_MIN)
    p.add_argument("--stride-max", type=int, default=STRIDE_MAX)
    p.add_argument("--stride-step", type=int, default=STRIDE_STEP)
    p.add_argument("--no-resume", action="store_true", help="Re-run even if prior stats pass")
    p.add_argument(
        "--strides",
        type=int,
        nargs="*",
        help="Optional explicit stride list (overrides min/max/step)",
    )
    args = p.parse_args()

    if not SIM.exists():
        print(f"missing {SIM}", file=sys.stderr)
        return 1

    stride_list = args.strides if args.strides else list(
        range(args.stride_min, args.stride_max + 1, args.stride_step)
    )
    specs = [(mode, s) for mode in args.modes for s in stride_list]
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    resume = not args.no_resume

    print(
        f"cases={len(specs)} jobs={args.jobs} out={out} resume={resume}",
        flush=True,
    )

    rows: list[dict] = []
    lock = threading.Lock()
    summary_path = out / "summary.csv"

    def handle(row: dict) -> None:
        with lock:
            rows.append(row)
            write_summary(summary_path, rows)
        flag = "SKIP" if row["skipped"] else ("OK" if row["status"] == "ok" else "FAIL")
        print(
            f"[{flag}] {row['mode']:4} stride={row['stride']:5} "
            f"{row['GBps']:8.2f} GB/s  ns={row['simulatedNs']:.1f}  {row['status']}",
            flush=True,
        )

    if args.jobs <= 1:
        for mode, stride in specs:
            handle(run_one(mode, stride, out, resume))
    else:
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
            futs = [
                ex.submit(run_one, mode, stride, out, resume) for mode, stride in specs
            ]
            for fut in concurrent.futures.as_completed(futs):
                handle(fut.result())

    write_summary(summary_path, rows)
    n_fail = sum(1 for r in rows if r["status"] != "ok")
    print(f"done summary={summary_path} fail={n_fail}/{len(rows)}", flush=True)
    return 0 if n_fail == 0 else 2


if __name__ == "__main__":
    raise SystemExit(main())
