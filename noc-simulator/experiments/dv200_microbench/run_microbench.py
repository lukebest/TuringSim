#!/usr/bin/env python3
"""Batch runner and summary reporter for all 17 DV200 microbench cases (docs/external_impl/tc_spec.md)."""

import argparse
import concurrent.futures
import csv
import glob
import os
import subprocess
import sys
import time
from pathlib import Path

EXP_DIR = Path(__file__).resolve().parent
NOC_DIR = EXP_DIR.parent.parent
REPO_DIR = NOC_DIR.parent
WORKLOAD_DIR = REPO_DIR / "core-simulator" / "data" / "workloads" / "microbench"
MEM_DATA_DIR = REPO_DIR / "memory-simulator" / "data"
CORE_DATA_DIR = REPO_DIR / "core-simulator" / "data"
DEFAULT_CONFIG_DIR = NOC_DIR / "data" / "dv200_12top"
SYSTEM_CFG = DEFAULT_CONFIG_DIR / "system.cfg"
DEFAULT_SIM = NOC_DIR / "build" / "simulator"

CASES = [
    ("af01", "nz", False),
    ("af02", "nz", False),
    ("af03", "nz", False),
    ("g01", "nz", False),
    ("g02", "nz", False),
    ("bl00", "aic_access", True),
    ("bl01", "aic_access", True),
    ("bl04", "aic_access", True),
    ("b02", "aic_access", False),
    ("b03", "aic_access", False),
    ("o05", "ndnz_v3", False),
    ("m11", "nz_v2", False),
    ("ll17", "nz_v2", False),
    ("d07", "aic_access", False),
    ("d08", "aic_access", False),
    ("e06", "aic_access", False),
    ("e07", "aic_access", False),
]

# Rough per-case wall time on a 12-core host (from runs/off_maxinj_12top); longest first keeps workers busy.
EST_WALL_S = {
    "af01": 1000, "af02": 2175, "af03": 2773, "g01": 3865, "g02": 4259,
    "bl00": 335, "bl01": 319, "bl04": 651, "b02": 1865, "b03": 2508,
    "o05": 3200, "m11": 2480, "ll17": 2226, "d07": 1443, "d08": 1239,
    "e06": 1839, "e07": 1319,
}


def parse_stats_file(path: Path) -> dict[str, float]:
    out: dict[str, float] = {}
    with path.open() as f:
        for line in f:
            parts = line.strip().split()
            if len(parts) >= 2:
                try:
                    out[parts[0]] = float(parts[1])
                except ValueError:
                    pass
    return out


SUMMARY_COLS = [
    "case", "family", "l15_hit", "status", "sim_ns", "warmup_ns",
    "rd_MB", "wr_MB", "rd_GBs", "wr_GBs", "tot_GBs",
    "rd_lat_ns", "wr_lat_ns",
    "coc_tag_hit", "l2_hit_pct", "dirty_wb", "hbm_rd_MB", "hbm_wr_MB", "ha_cv",
    "cbusy_stalls", "cbusy_updates", "flowctrl_blocks", "dio_cbusy_marks",
    "sllc_txns", "sllc_pld_util",
    "dfw_mark_flips", "dfw_l15_timeouts", "dfw_mispredict", "dfw_l15_issues",
    "dfw_rd_borrow", "dfw_wr_borrow", "dfw_pool_mismatch", "dfw_txn_residual",
    "dfw_residual", "dfw_owed_end", "dfw_owed_max",
    "dfw_lv0", "dfw_lv1", "dfw_lv2", "dfw_lv3",
    "dfw_closed_cyc", "dfw_wq_max", "dfw_first_busy_ns", "dfw_l15_marked",
    "wall_s",
]


def summarize_stats(case_name: str, family: str, l15_hit: bool, stats_path: Path, wall_s: float) -> dict[str, object]:
    st = parse_stats_file(stats_path)
    sim_ns = st.get("simulatedNs", 0.0)
    warmup_ns = st.get("warmupNs", 0.0)
    rd_b = st.get("bytesRead", 0.0)
    wr_b = st.get("bytesWritten", 0.0)
    rd_gbs = rd_b / sim_ns if sim_ns > 0 else 0.0
    wr_gbs = wr_b / sim_ns if sim_ns > 0 else 0.0
    tot_gbs = (rd_b + wr_b) / sim_ns if sim_ns > 0 else 0.0
    ha_hit = st.get("haTagHit", 0.0)
    ha_miss = st.get("haTagMiss", 0.0)
    ha_tot = ha_hit + ha_miss
    l2_hit_pct = (100.0 * ha_hit / ha_tot) if ha_tot > 0 else 0.0
    fc_blocks = sum(
        int(v) for k, v in st.items() if k.startswith("die") and k.endswith("_FlowCtrlBlocks")
    )
    has_dfw = "dfwPoolMismatch" in st

    row: dict[str, object] = {
        "case": case_name,
        "family": family,
        "l15_hit": int(l15_hit),
        "status": "OK" if st.get("drained", 0.0) == 1.0 else "TIMEOUT",
        "sim_ns": round(sim_ns, 1),
        "warmup_ns": round(warmup_ns, 1),
        "rd_MB": round(rd_b / (1024 * 1024), 2),
        "wr_MB": round(wr_b / (1024 * 1024), 2),
        "rd_GBs": round(rd_gbs, 1),
        "wr_GBs": round(wr_gbs, 1),
        "tot_GBs": round(tot_gbs, 1),
        "rd_lat_ns": round(st.get("averageCoreReadLatencyNs", 0.0), 2),
        "wr_lat_ns": round(st.get("averageCoreWriteLatencyNs", 0.0), 2),
        "coc_tag_hit": int(st.get("cocTagHit", 0.0)),
        "l2_hit_pct": round(l2_hit_pct, 2),
        "dirty_wb": int(st.get("haDirtyWritebacks", 0.0)),
        "hbm_rd_MB": round(st.get("haHbmRdBytes", 0.0) / (1024 * 1024), 2),
        "hbm_wr_MB": round(st.get("haHbmWrBytes", 0.0) / (1024 * 1024), 2),
        "ha_cv": round(st.get("intlvHaIdCv", 0.0), 4),
        "cbusy_stalls": int(st.get("throttleStalls", 0.0)),
        "cbusy_updates": int(st.get("cbusyWindowUpdates", 0.0)),
        "flowctrl_blocks": fc_blocks,
        "dio_cbusy_marks": int(st.get("dio3dCbusyMarks", 0.0)),
        "wall_s": round(wall_s, 2),
    }
    if "sllcTransactions" in st:
        row["sllc_txns"] = int(st.get("sllcTransactions", 0.0))
        row["sllc_pld_util"] = round(st.get("sllcPldUtil", 0.0), 4)
    if has_dfw:
        row.update({
            "dfw_mark_flips": int(st.get("dfwMarkFlips", 0.0)),
            "dfw_l15_timeouts": int(st.get("dfwL15Timeouts", 0.0)),
            "dfw_mispredict": int(st.get("dfwMispredict", 0.0)),
            "dfw_l15_issues": int(st.get("dfwL15Issues", 0.0)),
            "dfw_rd_borrow": int(st.get("dfwRdBorrowIssues", 0.0)),
            "dfw_wr_borrow": int(st.get("dfwWrBorrowIssues", 0.0)),
            "dfw_pool_mismatch": int(st.get("dfwPoolMismatch", 0.0)),
            "dfw_txn_residual": int(st.get("dfwTxnResidual", 0.0)),
            "dfw_residual": int(st.get("dfwResidual", 0.0)),
            "dfw_owed_end": int(st.get("dfwOwedBeatsEnd", 0.0)),
            "dfw_owed_max": int(st.get("dfwOwedBeatsMax", 0.0)),
            "dfw_lv0": int(st.get("dfwLvHist0", 0.0)),
            "dfw_lv1": int(st.get("dfwLvHist1", 0.0)),
            "dfw_lv2": int(st.get("dfwLvHist2", 0.0)),
            "dfw_lv3": int(st.get("dfwLvHist3", 0.0)),
            "dfw_closed_cyc": int(st.get("dfwClosedLinkCycles", 0.0)),
            "dfw_wq_max": int(st.get("dfwWqMax", 0.0)),
            "dfw_first_busy_ns": round(st.get("dfwFirstBusyNs", 0.0), 1),
            "dfw_l15_marked": int(st.get("dfwL15BeatsMarked", 0.0)),
        })
    return row


def daw_has_multi_window(dawcfg: Path) -> bool:
    for line in dawcfg.read_text().splitlines():
        s = line.split("#")[0].strip()
        if s.startswith("msd_window_cnt") or s.startswith("msd_window_size"):
            return True
    return False


def is_12top_spec(system_cfg: Path) -> bool:
    return count_top_dies(system_cfg) >= 12


def run_one(case_name: str, family: str, l15_hit: bool, args: argparse.Namespace) -> dict[str, object]:
    out_root = Path(args.out).resolve() / args.tag if args.tag else Path(args.out).resolve()
    case_dir = out_root / case_name
    case_dir.mkdir(parents=True, exist_ok=True)
    results_dir = case_dir / "results"
    if getattr(args, "skip_existing", False):
        existing = sorted(glob.glob(str(results_dir / "statistics_*")))
        if existing:
            row = summarize_stats(case_name, family, l15_hit, Path(existing[-1]), 0.0)
            if row.get("status") == "OK":
                return row

    workload = WORKLOAD_DIR / f"{case_name}.cfg"
    system_cfg = args.system_cfg
    spec_12top = is_12top_spec(system_cfg)
    prefix = "dv200_12top" if spec_12top else "dv200"

    kv = [
        f"workload={workload}",
        f"corecfg={CORE_DATA_DIR / f'{prefix}_aicore.cfg'}",
        f"cores={args.cores}",
        "mem=ha",
    ]
    if spec_12top:
        kv.extend(["haExclude=0x254,0x255", "haProxy=off"])
    kv.extend([
        f"hacfg={MEM_DATA_DIR / f'{prefix}_hha.cfg'}",
        f"l2cfg={MEM_DATA_DIR / f'{prefix}_l2buffer.cfg'}",
        f"hbmcfg={MEM_DATA_DIR / f'{prefix}_hbm.cfg'}",
        "coc=on",
        f"coccfg={MEM_DATA_DIR / f'{prefix}_coc.cfg'}",
        "intlv=daw",
        f"dawcfg={args.dawcfg}",
    ])
    if not daw_has_multi_window(args.dawcfg):
        kv.append("daw.msd_window_base=0x8000000000")
    kv.append(f"maxNs={args.max_ns}")
    if l15_hit:
        kv.extend(["coc.p_tag_enable=1", "coc.p_tag_always_hit=1"])
        if spec_12top:
            kv.append("coc.p_cache_rd_lat=9")
    if args.max_inject:
        kv.extend([
            "core.issue_interval_cycles=0",
            "core.read_ostd_64b=8192",
            "core.rob_depth=16384",
            "core.stb_depth=8192",
            "core.task_ostd_num=4",
        ])
    if args.extra:
        kv.extend(args.extra)

    cfg_path = case_dir / "config.txt"
    cfg_path.write_text(f"numRepeats 1\nMultiRing {system_cfg}\nCoreProtocol {' '.join(kv)}\n")
    results_dir.mkdir(parents=True, exist_ok=True)
    for old_stat in glob.glob(str(results_dir / "statistics_*")):
        os.remove(old_stat)

    t0 = time.monotonic()
    # The simulator resolves relative config paths against --data. Case configs
    # use absolute paths, so the repo root is only the required base directory.
    proc = subprocess.run(
        [
            str(args.simulator),
            "--config", str(cfg_path),
            "--data", str(REPO_DIR),
            "--results-dir", str(results_dir),
        ],
        cwd=str(case_dir),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    wall_s = time.monotonic() - t0
    if proc.returncode != 0:
        err_msg = proc.stderr.strip().splitlines()[-1] if proc.stderr.strip() else ""
        print(f"[err] {case_name}: exit {proc.returncode}: {err_msg}", file=sys.stderr)
        return {
            "case": case_name,
            "family": family,
            "l15_hit": int(l15_hit),
            "status": f"ERR({proc.returncode})",
            "stderr": err_msg,
            "wall_s": round(wall_s, 2),
        }

    stats_files = sorted(glob.glob(str(results_dir / "statistics_*")))
    if not stats_files:
        return {"case": case_name, "family": family, "l15_hit": int(l15_hit), "status": "NO_STATS", "wall_s": round(wall_s, 2)}

    return summarize_stats(case_name, family, l15_hit, Path(stats_files[-1]), wall_s)


def count_top_dies(system_cfg: Path) -> int:
    n = 0
    for line in system_cfg.read_text().splitlines():
        toks = line.split("#")[0].split()
        if toks and toks[0] == "die" and "top" in toks[7:]:
            n += 1
    return n


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--simulator", type=Path, default=DEFAULT_SIM, help="Path to simulator binary")
    p.add_argument("--config-dir", type=Path, default=DEFAULT_CONFIG_DIR, help="DV200 system config dir containing system.cfg")
    p.add_argument("--system", type=Path, default=None, help="Path to system.cfg (overrides --config-dir)")
    p.add_argument("--dawcfg", type=Path, default=None, help="Path to DAW interleave cfg (auto-selected by topology if omitted)")
    p.add_argument("--out", type=Path, default=EXP_DIR / "out", help="Output directory")
    p.add_argument("--tag", default="", help="Optional subdirectory tag under --out")
    p.add_argument("--cases", nargs="*", help="Case names to run (default: all 17)")
    p.add_argument("--family", choices=["all", "nz", "aic_access", "nz_v2", "ndnz_v3", "bl"], default="all")
    p.add_argument("--cores", type=int, default=None, help="Number of active AI cores (default: 10 * top dies)")
    p.add_argument("--max-ns", default="5e7", help="Simulation time limit in ns (default: 5e7)")
    p.add_argument("--jobs", type=int, default=1, help="Parallel simulator processes (default: 1)")
    p.add_argument("--skip-existing", action="store_true", help="Reuse already drained statistics_* files")
    p.add_argument("--extra", nargs="*", default=[], help="Extra key=value overrides for CoreProtocol")
    p.add_argument("--max-inject", action="store_true",
                   help="Remove the core's own injection pacing (issue interval 0, 512 KiB read window, deep ROB/STB, 4 tasks)")
    args = p.parse_args()

    args.system_cfg = args.system.resolve() if args.system is not None else (args.config_dir.resolve() / "system.cfg")
    if not args.simulator.exists():
        print(f"ERROR: simulator binary not found at {args.simulator}", file=sys.stderr)
        return 1
    if not args.system_cfg.exists():
        print(f"ERROR: system.cfg not found at {args.system_cfg}", file=sys.stderr)
        return 1
    top_dies = count_top_dies(args.system_cfg)
    if args.cores is None:
        args.cores = top_dies * 10 if top_dies > 0 else 120
    if args.dawcfg is None:
        if top_dies >= 12:
            daw_name = "dv200_12top_daw.cfg"
        elif top_dies > 6:
            daw_name = "dv200_2bot_daw.cfg"
        else:
            daw_name = "dv200_daw.cfg"
        args.dawcfg = MEM_DATA_DIR / daw_name
    else:
        args.dawcfg = args.dawcfg.resolve()

    selected = []
    want = set(args.cases) if args.cases else None
    for name, fam, l15 in CASES:
        if want is not None and name not in want:
            continue
        if args.family == "bl" and not l15:
            continue
        if args.family not in ("all", "bl") and fam != args.family:
            continue
        selected.append((name, fam, l15))

    selected.sort(key=lambda x: -EST_WALL_S.get(x[0], 0))

    if not selected:
        print("ERROR: no matching cases selected", file=sys.stderr)
        return 1

    out_root = args.out.resolve() / args.tag if args.tag else args.out.resolve()
    out_root.mkdir(parents=True, exist_ok=True)
    results = []
    if args.jobs <= 1:
        for name, fam, l15 in selected:
            print(f"[run] {name} ({fam}, l15_hit={int(l15)}) ...", flush=True)
            results.append(run_one(name, fam, l15, args))
    else:
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
            futs = [ex.submit(run_one, name, fam, l15, args) for name, fam, l15 in selected]
            for fut in futs:
                results.append(fut.result())

    csv_path = out_root / "summary.csv"
    with csv_path.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=SUMMARY_COLS, extrasaction="ignore")
        w.writeheader()
        for r in results:
            w.writerow(r)

    header = f"{'case':6} {'fam':10} {'L1.5':4} {'stat':7} {'sim_ns':>10} {'warm_ns':>10} {'tot_GB/s':>9} {'L2_hit%':>8} {'dirtyWB':>8} {'hbmRdMB':>8} {'hbmWrMB':>8} {'wall_s':>6}"
    print("\n" + header)
    print("-" * len(header))
    for r in results:
        print(
            f"{str(r.get('case','')):6} {str(r.get('family','')):10} {str(r.get('l15_hit','')):4} "
            f"{str(r.get('status','')):7} {str(r.get('sim_ns','')):>10} {str(r.get('warmup_ns','')):>10} "
            f"{str(r.get('tot_GBs','')):>9} {str(r.get('l2_hit_pct','')):>8} {str(r.get('dirty_wb','')):>8} "
            f"{str(r.get('hbm_rd_MB','')):>8} {str(r.get('hbm_wr_MB','')):>8} {str(r.get('wall_s','')):>6}"
        )
    print(f"\nSummary saved to {csv_path}")
    return 0 if all(r.get("status") == "OK" for r in results) else 2


if __name__ == "__main__":
    raise SystemExit(main())
