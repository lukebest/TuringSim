#!/usr/bin/env python3
"""Steady-state bandwidth from group_bw.csv via cumulative-byte percentile window.

Cuts startup and drain by taking the time between lo_frac and hi_frac of total
completed read bytes (default 20%–80%).
"""

from __future__ import annotations

import argparse
import csv
import sys
from pathlib import Path


def load_cum_rd(path: Path) -> list[tuple[float, int]]:
    """Return [(t_ns, cumulative_read_bytes), ...] from group_bw.csv."""
    rows: list[tuple[float, int]] = []
    with path.open() as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if line.startswith("t_ns"):
                continue
            parts = line.split()
            t = float(parts[0])
            # columns: t_ns g0_rd g0_wr g1_rd g1_wr ...
            total = sum(int(parts[i]) for i in range(1, len(parts), 2))
            rows.append((t, total))
    return rows


def _interp_time(series: list[tuple[float, int]], target: float) -> float:
    """Linear interpolate time when cumulative bytes reach target."""
    if target <= series[0][1]:
        return series[0][0]
    for (t0, b0), (t1, b1) in zip(series, series[1:]):
        if b1 < target:
            continue
        if b1 == b0:
            return t1
        frac = (target - b0) / (b1 - b0)
        return t0 + frac * (t1 - t0)
    return series[-1][0]


def mid_window_bw(
    path: Path, lo_frac: float = 0.2, hi_frac: float = 0.8
) -> dict[str, float]:
    """Bandwidth in GB/s over [lo_frac, hi_frac] of cumulative completed bytes."""
    series = load_cum_rd(path)
    if len(series) < 2:
        raise ValueError(f"need >=2 samples in {path}")
    total = float(series[-1][1])
    if total <= 0:
        raise ValueError(f"zero total bytes in {path}")
    if not (0.0 <= lo_frac < hi_frac <= 1.0):
        raise ValueError(f"bad window {lo_frac}..{hi_frac}")

    b_lo = lo_frac * total
    b_hi = hi_frac * total
    t_lo = _interp_time(series, b_lo)
    t_hi = _interp_time(series, b_hi)
    dt = t_hi - t_lo
    db = b_hi - b_lo
    if dt <= 0:
        raise ValueError(f"non-positive dt in {path}: t_lo={t_lo} t_hi={t_hi}")
    return {
        "GBps_mid": db / dt,
        "t_lo_ns": t_lo,
        "t_hi_ns": t_hi,
        "bytes_lo": b_lo,
        "bytes_hi": b_hi,
        "bytes_total": total,
        "n_samples": float(len(series)),
        "lo_frac": lo_frac,
        "hi_frac": hi_frac,
    }


def recompute_summary(
    sweep_dir: Path,
    summary_in: Path,
    summary_out: Path,
    lo_frac: float,
    hi_frac: float,
) -> int:
    rows = list(csv.DictReader(summary_in.open()))
    if not rows:
        print(f"empty {summary_in}", file=sys.stderr)
        return 1

    fieldnames = list(rows[0].keys())
    for key in (
        "GBps_mid",
        "GBps_full",
        "t_lo_ns",
        "t_hi_ns",
        "mid_window",
        "n_bw_samples",
    ):
        if key not in fieldnames:
            fieldnames.append(key)

    out_rows = []
    n_fail = 0
    for row in rows:
        mode = row["mode"]
        stride = row["stride"]
        case = sweep_dir / f"{mode}_{stride}" / "results" / "group_bw.csv"
        # Keep original full-window metric under GBps_full; GBps becomes mid.
        full = float(row.get("GBps", 0) or 0)
        row["GBps_full"] = f"{full:.6f}"
        try:
            mid = mid_window_bw(case, lo_frac=lo_frac, hi_frac=hi_frac)
            row["GBps_mid"] = f"{mid['GBps_mid']:.6f}"
            row["GBps"] = f"{mid['GBps_mid']:.6f}"
            row["t_lo_ns"] = f"{mid['t_lo_ns']:.6f}"
            row["t_hi_ns"] = f"{mid['t_hi_ns']:.6f}"
            row["mid_window"] = f"{lo_frac:.2f}-{hi_frac:.2f}"
            row["n_bw_samples"] = str(int(mid["n_samples"]))
        except Exception as exc:  # noqa: BLE001 — surface per-case failure in CSV
            n_fail += 1
            row["GBps_mid"] = ""
            row["t_lo_ns"] = ""
            row["t_hi_ns"] = ""
            row["mid_window"] = f"FAIL {exc}"
            row["n_bw_samples"] = "0"
            row["status"] = f"MID_FAIL {exc}"
        out_rows.append(row)

    with summary_out.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fieldnames)
        w.writeheader()
        w.writerows(out_rows)
    print(f"wrote {summary_out} fail={n_fail}/{len(out_rows)}", flush=True)
    return 0 if n_fail == 0 else 2


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument(
        "--sweep-dir",
        type=Path,
        default=Path(__file__).resolve().parent / "out" / "sweep_auto_cs",
    )
    p.add_argument("--summary-in", type=Path, default=None)
    p.add_argument("--summary-out", type=Path, default=None)
    p.add_argument("--lo-frac", type=float, default=0.2)
    p.add_argument("--hi-frac", type=float, default=0.8)
    p.add_argument(
        "--case",
        type=Path,
        default=None,
        help="Optional single group_bw.csv to print mid BW for",
    )
    args = p.parse_args()

    if args.case is not None:
        mid = mid_window_bw(args.case, args.lo_frac, args.hi_frac)
        print(
            f"{args.case}: {mid['GBps_mid']:.2f} GB/s  "
            f"t=[{mid['t_lo_ns']:.1f},{mid['t_hi_ns']:.1f}] ns  "
            f"samples={int(mid['n_samples'])}"
        )
        return 0

    sweep = args.sweep_dir.resolve()
    summary_in = (args.summary_in or sweep / "summary.csv").resolve()
    summary_out = (args.summary_out or sweep / "summary_mid.csv").resolve()
    return recompute_summary(sweep, summary_in, summary_out, args.lo_frac, args.hi_frac)


if __name__ == "__main__":
    raise SystemExit(main())
