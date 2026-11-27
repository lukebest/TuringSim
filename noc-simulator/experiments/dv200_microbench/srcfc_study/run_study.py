#!/usr/bin/env python3
"""Run the 5-config x 17-case DV200 microbench source-side flow control study."""

from __future__ import annotations

import argparse
import concurrent.futures
import csv
import filecmp
import glob
import json
import os
import re
import shutil
import sys
import time
from pathlib import Path

STUDY_DIR = Path(__file__).resolve().parent
EXP_DIR = STUDY_DIR.parent
sys.path.insert(0, str(EXP_DIR))

import run_microbench as mb  # noqa: E402

# AIC UP cross-stations from parameter_AI_top/ring_cfg/manyring.csv:
# {0, 2, 4, 6, 8, 11, 13, 15, 17, 19} => bitmask 0xAA955 (UP slot 0, DN slot 0).
AIC_REQ_CS_MASK = "0xAA955"
AIC_REQ_STATIONS = (0, 2, 4, 6, 8, 11, 13, 15, 17, 19)
assert sum(1 << s for s in AIC_REQ_STATIONS) == int(AIC_REQ_CS_MASK, 16)

# Heuristic wall-time order (heaviest first) for LPT scheduling across parallel workers.
HEAVY_ORDER = {
    "af03": 0, "g02": 1, "e06": 2, "g01": 3, "o05": 4, "af02": 5, "e07": 6,
    "d08": 7, "d07": 8, "bl04": 9, "b02": 10, "ll17": 11, "b03": 12,
    "m11": 13, "bl00": 14, "bl01": 15, "af01": 16,
}

CONFIG_SPECS = [
    ("off", "off", False, []),
    ("cbusy", "cbusy", False, ["core.cbusy_en=1"]),
    ("srcfc", "srcfc", True, []),
    ("cbusy_srcfc", "cbusy+srcfc", True, ["core.cbusy_en=1"]),
    ("dfw_v3", "dfw_v3", False, ["dfw=on"]),
]


def prepare_srcfc_config_dir(src_dir: Path, dst_dir: Path) -> Path:
    """Create a dv200 variant directory enabling REQ NI static token bucket on AIC stations."""
    marker = dst_dir / ".srcfc_mask_AA955_ok"
    if marker.exists() and (dst_dir / "system.cfg").exists():
        return dst_dir
    tmp_dir = dst_dir.parent / f".{dst_dir.name}.tmp.{os.getpid()}"
    if tmp_dir.exists():
        shutil.rmtree(tmp_dir)
    shutil.copytree(src_dir, tmp_dir)

    ring_cfg_dir = tmp_dir / "parameter_AI_top" / "ring_cfg"
    for idx in (0, 1):
        p = ring_cfg_dir / f"Network_parameter{idx}.csv_Req"
        text = p.read_text()
        text, n_en = re.subn(r"^flowCtrl_En\s+\S+", "flowCtrl_En true", text, flags=re.M)
        text, n_cs = re.subn(
            r"^flowCtrl_Static_CS\s+\S+\s+\S+",
            f"flowCtrl_Static_CS {AIC_REQ_CS_MASK} 0",
            text,
            flags=re.M,
        )
        if n_en != 1 or n_cs != 1:
            raise RuntimeError(f"Unexpected flowCtrl fields in {p}: n_en={n_en}, n_cs={n_cs}")
        assert re.search(r"^flowCtrl_Static_Rate\s+72\b", text, flags=re.M), f"rate != 72 in {p}"
        assert re.search(r"^flowCtrl_Credit\s+4\b", text, flags=re.M), f"credit != 4 in {p}"
        p.write_text(text)
    marker_tmp = tmp_dir / ".srcfc_mask_AA955_ok"
    marker_tmp.write_text(f"flowCtrl_Static_CS={AIC_REQ_CS_MASK} 0\n")
    if dst_dir.exists():
        shutil.rmtree(dst_dir)
    tmp_dir.rename(dst_dir)
    return dst_dir


def verify_off_against_baseline(off_dir: Path, baseline_dir: Path, cases: list[str]) -> tuple[bool, list[str]]:
    """Bit-for-bit check of every statistics_* file in off_dir against baseline_dir."""
    issues: list[str] = []
    for c in cases:
        b_files = sorted(glob.glob(str(baseline_dir / c / "results" / "statistics_*")))
        n_files = sorted(glob.glob(str(off_dir / c / "results" / "statistics_*")))
        if not b_files:
            issues.append(f"{c}: missing baseline stats under {baseline_dir / c}")
            continue
        if not n_files:
            issues.append(f"{c}: missing new off stats under {off_dir / c}")
            continue
        bf, nf = Path(b_files[-1]), Path(n_files[-1])
        if bf.name != nf.name:
            issues.append(f"{c}: filename mismatch ({bf.name} vs {nf.name})")
        if not filecmp.cmp(bf, nf, shallow=False):
            b_lines = bf.read_text().splitlines()
            n_lines = nf.read_text().splitlines()
            first_diff = ""
            for i, (bl, nl) in enumerate(zip(b_lines, n_lines), start=1):
                if bl != nl:
                    first_diff = f"line {i}: '{bl}' vs '{nl}'"
                    break
            if not first_diff:
                first_diff = f"line count {len(b_lines)} vs {len(n_lines)}"
            issues.append(f"{c}: stats differ ({first_diff})")
    return (len(issues) == 0), issues


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--simulator", type=Path, default=mb.DEFAULT_SIM)
    p.add_argument("--out", type=Path, default=STUDY_DIR / "runs", help="Study output root")
    p.add_argument("--baseline-dir", type=Path, default=STUDY_DIR / "baseline_off", help="Baseline off dir for bit-for-bit diff")
    p.add_argument("--configs", nargs="*", choices=[c[0] for c in CONFIG_SPECS], help="Subset of configs to run")
    p.add_argument("--cases", nargs="*", help="Subset of cases to run")
    p.add_argument("--cores", type=int, default=60)
    p.add_argument("--max-ns", default="5e7")
    p.add_argument("--jobs", type=int, default=12)
    p.add_argument("--skip-existing", action="store_true", help="Reuse already drained statistics_* files")
    p.add_argument("--prepare-only", action="store_true", help="Only create dv200_srcfc config dir and exit")
    args = p.parse_args()

    out_root = args.out.resolve()
    out_root.mkdir(parents=True, exist_ok=True)
    srcfc_cfg_dir = prepare_srcfc_config_dir(mb.DEFAULT_CONFIG_DIR, out_root / "dv200_srcfc")
    print(f"[prep] Prepared srcfc variant config dir: {srcfc_cfg_dir}", flush=True)
    if args.prepare_only:
        return 0

    if not args.simulator.exists():
        print(f"ERROR: simulator not found at {args.simulator}", file=sys.stderr)
        return 1

    want_cfgs = set(args.configs) if args.configs else None
    selected_cfgs = [c for c in CONFIG_SPECS if want_cfgs is None or c[0] in want_cfgs]
    want_cases = set(args.cases) if args.cases else None
    selected_cases = [c for c in mb.CASES if want_cases is None or c[0] in want_cases]

    jobs_list: list[tuple[str, str, bool, list[str], str, str, bool]] = []
    for cfg_id, cfg_label, use_srcfc, extra in selected_cfgs:
        for case_name, fam, l15 in selected_cases:
            jobs_list.append((cfg_id, cfg_label, use_srcfc, extra, case_name, fam, l15))
    # LPT ordering: schedule heaviest cases first across all configs to minimize tail idle time.
    jobs_list.sort(key=lambda item: (HEAVY_ORDER.get(item[4], 99), item[0]))

    total_jobs = len(jobs_list)
    print(f"[study] Running {total_jobs} simulations ({len(selected_cfgs)} configs x {len(selected_cases)} cases) with jobs={args.jobs}", flush=True)

    def run_item(item: tuple[str, str, bool, list[str], str, str, bool]) -> tuple[str, str, dict[str, object]]:
        cfg_id, cfg_label, use_srcfc, extra, case_name, fam, l15 = item
        config_dir = srcfc_cfg_dir if use_srcfc else mb.DEFAULT_CONFIG_DIR
        system_cfg = config_dir / "system.cfg"
        top_dies = mb.count_top_dies(system_cfg)
        daw_name = "dv200_2bot_daw.cfg" if top_dies > 6 else "dv200_daw.cfg"
        ns = argparse.Namespace(
            simulator=args.simulator,
            config_dir=config_dir,
            system_cfg=system_cfg,
            dawcfg=mb.MEM_DATA_DIR / daw_name,
            out=out_root,
            tag=cfg_id,
            cores=args.cores,
            max_ns=args.max_ns,
            skip_existing=args.skip_existing,
            extra=extra,
        )
        row = mb.run_one(case_name, fam, l15, ns)
        row["config"] = cfg_id
        row["config_label"] = cfg_label
        return cfg_id, case_name, row

    by_cfg: dict[str, dict[str, dict[str, object]]] = {c[0]: {} for c in selected_cfgs}
    done = 0
    t_all = time.monotonic()
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        fut_map = {ex.submit(run_item, item): item for item in jobs_list}
        for fut in concurrent.futures.as_completed(fut_map):
            cfg_id, case_name, row = fut.result()
            by_cfg[cfg_id][case_name] = row
            done += 1
            extra_info = ""
            if cfg_id in ("srcfc", "cbusy_srcfc"):
                extra_info = f" fcBlk={row.get('flowctrl_blocks', 0)}"
            elif cfg_id == "cbusy":
                extra_info = f" cbStall={row.get('cbusy_stalls', 0)}"
            elif cfg_id == "dfw_v3":
                extra_info = (
                    f" flips={row.get('dfw_mark_flips', '')} tmo={row.get('dfw_l15_timeouts', '')}"
                    f" misp={row.get('dfw_mispredict', '')} l15={row.get('dfw_l15_issues', '')}"
                    f" pm={row.get('dfw_pool_mismatch', '')} res={row.get('dfw_residual', '')}"
                    f" owed={row.get('dfw_owed_end', '')}"
                )
            print(
                f"[{done:2d}/{total_jobs}] {cfg_id:11s} {case_name:4s} {str(row.get('status')):7s} "
                f"sim={row.get('sim_ns', 0):9.1f}ns rd={row.get('rd_GBs', 0):6.1f} wr={row.get('wr_GBs', 0):6.1f} "
                f"wall={row.get('wall_s', 0):5.1f}s{extra_info}",
                flush=True,
            )

    # Write per-config summary.csv and combined study_summary.csv / study_results.json
    case_order = [c[0] for c in selected_cases]
    combined_rows: list[dict[str, object]] = []
    for cfg_id, _, _, _ in selected_cfgs:
        cfg_rows = [by_cfg[cfg_id][c] for c in case_order if c in by_cfg[cfg_id]]
        cfg_csv = out_root / cfg_id / "summary.csv"
        cfg_csv.parent.mkdir(parents=True, exist_ok=True)
        with cfg_csv.open("w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=mb.SUMMARY_COLS, extrasaction="ignore")
            w.writeheader()
            for r in cfg_rows:
                w.writerow(r)
        combined_rows.extend(cfg_rows)

    comb_cols = ["config", "config_label"] + mb.SUMMARY_COLS
    comb_csv = out_root / "study_summary.csv"
    with comb_csv.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=comb_cols, extrasaction="ignore")
        w.writeheader()
        for r in combined_rows:
            w.writerow(r)

    # Verification summary
    verify_info: dict[str, object] = {}
    if "off" in by_cfg and args.baseline_dir.exists():
        ok, issues = verify_off_against_baseline(out_root / "off", args.baseline_dir, case_order)
        verify_info["off_bit_identical"] = ok
        verify_info["off_diff_issues"] = issues
        print(f"\n[verify] off vs baseline_off bit-for-bit: {'PASS' if ok else 'FAIL'}", flush=True)
        for iss in issues:
            print(f"  - {iss}", flush=True)

    if "dfw_v3" in by_cfg:
        dfw_inv_issues: list[str] = []
        for c in case_order:
            r = by_cfg["dfw_v3"][c]
            for k in ("dfw_pool_mismatch", "dfw_txn_residual", "dfw_residual", "dfw_owed_end"):
                if r.get(k, -1) != 0:
                    dfw_inv_issues.append(f"{c}: {k}={r.get(k)}")
        verify_info["dfw_invariants_ok"] = len(dfw_inv_issues) == 0
        verify_info["dfw_invariant_issues"] = dfw_inv_issues
        print(f"[verify] dfw_v3 invariants (all 0): {'PASS' if not dfw_inv_issues else 'FAIL'}", flush=True)
        for iss in dfw_inv_issues:
            print(f"  - {iss}", flush=True)

    for fc_cfg in ("srcfc", "cbusy_srcfc"):
        if fc_cfg in by_cfg:
            nonzero = sum(1 for c in case_order if int(by_cfg[fc_cfg][c].get("flowctrl_blocks", 0)) > 0)
            verify_info[f"{fc_cfg}_nonzero_cases"] = nonzero
            print(f"[verify] {fc_cfg}: FlowCtrlBlocks > 0 on {nonzero}/{len(case_order)} cases", flush=True)

    meta = {
        "configs": [{"id": c[0], "label": c[1], "use_srcfc": c[2], "extra": c[3]} for c in selected_cfgs],
        "cases": [{"name": c[0], "family": c[1], "l15_hit": c[2]} for c in selected_cases],
        "results": by_cfg,
        "verification": verify_info,
        "elapsed_s": round(time.monotonic() - t_all, 1),
    }
    (out_root / "study_results.json").write_text(json.dumps(meta, indent=2))
    print(f"\n[study] Completed in {meta['elapsed_s']}s. Saved {comb_csv} and study_results.json", flush=True)

    all_ok = all(r.get("status") == "OK" for r in combined_rows)
    return 0 if all_ok else 2


if __name__ == "__main__":
    raise SystemExit(main())
