#!/usr/bin/env python3
"""Validate dv200_12top af01 simulation statistics_* against docs/external_impl/10_verification.md §3/§4."""

import argparse
import glob
import math
import sys
from pathlib import Path

SOC_GHZ = 2.8  # SoC cycle reference (10 §3)
DMC_CHANNELS = 376  # 188 HHAs x 2 DMCs
HBM_LINE_BYTES = 256.0
D2U_SPEC_PORTS = 16
D2U_EXPORTED_PORTS = 10


def parse_stats(path: Path) -> dict[str, float]:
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


def find_stats_file(results_dir: Path) -> Path:
    files = sorted(p for p in results_dir.glob("statistics_*") if p.is_file())
    if not files:
        raise FileNotFoundError(f"No statistics_* found in {results_dir}")
    # Pick the most recently modified statistics file.
    files.sort(key=lambda p: p.stat().st_mtime, reverse=True)
    return files[0]


def pct_delta(actual: float, target: float) -> float:
    return (actual - target) / target * 100.0 if target != 0 else 0.0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--results-dir", type=Path, help="Directory containing statistics_*.txt")
    ap.add_argument("--stats", type=Path, help="Explicit statistics_*.txt file")
    ap.add_argument("--half", action="store_true", help="L3 half-chip af01 (block_dim=60) thresholds")
    args = ap.parse_args()

    if args.stats:
        stats_path = args.stats
    elif args.results_dir:
        stats_path = find_stats_file(args.results_dir)
    else:
        ap.error("Provide --results-dir or --stats")

    st = parse_stats(stats_path)
    print(f"Stats file: {stats_path}")

    scale = 0.5 if args.half else 1.0
    sim_ns = st.get("simulatedNs", 0.0)
    soc_cycles = sim_ns * SOC_GHZ
    drained = st.get("drained", 0.0)
    leaked = st.get("leakedFlits", 0.0)

    # HBM commands in 256B lines (10 §3: 423,360 reads, 9,227 writes).
    hbm_rd_bytes = st.get("haHbmRdBytes", st.get("haDmcRdBytes", 0.0))
    hbm_wr_bytes = st.get("haHbmWrBytes", st.get("haDmcWrBytes", 0.0))
    hbm_rd_lines = hbm_rd_bytes / HBM_LINE_BYTES
    hbm_wr_lines = hbm_wr_bytes / HBM_LINE_BYTES
    hbm_rd_per_ch = hbm_rd_lines / DMC_CHANNELS

    ha_hit = st.get("haTagHit", 0.0)
    ha_miss = st.get("haTagMiss", 0.0)
    ha_tot = ha_hit + ha_miss
    l2_hit_pct = (ha_hit / ha_tot * 100.0) if ha_tot > 0 else 0.0

    hbm_rd_lat_ns = st.get("haHbmAvgReadLatencyNs", 0.0)
    chip_rd_tbs = (hbm_rd_bytes / sim_ns) / 1000.0 if sim_ns > 0 else 0.0  # bytes/ns = GB/s -> /1000 = TB/s

    aic_rd_bytes = st.get("bytesRead", 0.0)
    aic_wr_bytes = st.get("bytesWritten", 0.0)
    exp_aic_bytes = 108_380_160.0 * scale

    tgt_cycles = 43_120.0
    cyc_tol = 10.0 if args.half else 1.0  # L3: ±10% (10 §7.5), L4: ±1% (10 §4.5)
    tgt_hbm_rd = 423_360.0 * scale
    tgt_hbm_wr = 9_227.0 * scale
    tgt_per_ch = 1126.0 * scale
    tgt_rd_lat = 60.0
    tgt_bw_tbs = 7.04 * scale

    checks: list[tuple[str, str, str, str, bool]] = []

    def add_rel(name: str, actual: float, target: float, tol_pct: float, unit: str = "") -> None:
        d = pct_delta(actual, target)
        ok = abs(d) <= tol_pct
        checks.append((name, f"{actual:,.2f}{unit}", f"{target:,.2f}{unit} (±{tol_pct:g}%)", f"{d:+.2f}%", ok))

    def add_abs(name: str, actual: float, target: float, tol: float, unit: str = "") -> None:
        d = actual - target
        ok = abs(d) <= tol
        checks.append((name, f"{actual:.4f}{unit}", f"{target:.4f}{unit} (±{tol:g}{unit})", f"{d:+.4f}{unit}", ok))

    checks.append(("Drained", f"{int(drained)}", "1", "ok" if drained == 1 else "FAIL", drained == 1))
    checks.append(("Leaked flits", f"{int(leaked)}", "0", "ok" if leaked == 0 else "FAIL", leaked == 0))
    add_rel("AIC read bytes", aic_rd_bytes, exp_aic_bytes, 0.01, " B")
    add_rel("AIC write bytes", aic_wr_bytes, exp_aic_bytes, 0.01, " B")
    add_rel("SoC cycles (@2.8GHz)", soc_cycles, tgt_cycles, cyc_tol, " cyc")
    add_rel("HBM read (256B lines)", hbm_rd_lines, tgt_hbm_rd, 1.0)
    if not args.half:
        add_rel("HBM write (256B lines)", hbm_wr_lines, tgt_hbm_wr, 2.0)
        add_abs("L2 hit rate", l2_hit_pct, 0.018, 0.05, "%")
    else:
        checks.append(("HBM write (256B lines)", f"{hbm_wr_lines:,.1f}", "info (half-chip)", "-", True))
        checks.append(("L2 hit rate", f"{l2_hit_pct:.4f}%", "info (half-chip)", "-", True))
    add_rel("HBM reads / channel", hbm_rd_per_ch, tgt_per_ch, 20.0)
    add_rel("HBM avg read latency", hbm_rd_lat_ns, tgt_rd_lat, 15.0, " ns")
    add_rel("HBM read BW", chip_rd_tbs, tgt_bw_tbs, 10.0, " TB/s")

    print()
    print(f"{'Metric':<26} {'Actual':>18} {'Target':>24} {'Delta':>12}  Status")
    print("-" * 92)
    failed = 0
    for name, act, tgt, delta, ok in checks:
        tag = "PASS" if ok else "FAIL"
        if not ok:
            failed += 1
        print(f"{name:<26} {act:>18} {tgt:>24} {delta:>12}  {tag}")

    print()
    print("Additional diagnostics:")
    print(f"  simulatedNs={sim_ns:.2f} ns, haNodes={int(st.get('haNodes', 0))}, cocNodes={int(st.get('cocNodes', 0))}")
    print(f"  haAvgReadLatencyNs={st.get('haAvgReadLatencyNs', 0.0):.2f} ns, "
          f"haAvgWriteLatencyNs={st.get('haAvgWriteLatencyNs', 0.0):.2f} ns")
    print(f"  haTagHit={int(ha_hit)}, haTagMiss={int(ha_miss)}, haDirtyWritebacks={int(st.get('haDirtyWritebacks', 0))}")
    print(f"  UturnSwaps(d0/d7)={int(st.get('die0_UturnSwaps', 0))}/{int(st.get('die7_UturnSwaps', 0))}, "
          f"DetourFlits(d0/d7)={int(st.get('die0_DetourFlits', 0))}/{int(st.get('die7_DetourFlits', 0))}")
    print(f"  Known spec gap (O13): D2U exported ports/bottom-die = {D2U_EXPORTED_PORTS} vs spec {D2U_SPEC_PORTS}")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
