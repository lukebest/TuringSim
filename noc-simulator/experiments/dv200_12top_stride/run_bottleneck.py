#!/usr/bin/env python3
"""Reproduce the 7b40a63 Hit 13056 / Miss 12032 stride cases and the bottleneck knobs.

Baseline matches the handoff: 120 cores, one 64 KiB tile, req=128, fixed 2 MiB
core stride, 8-row DAW, COC send window 4, AIC CompData flit cost 2, BIU 512.
"""

import argparse
import concurrent.futures
import os
import subprocess
import sys
from pathlib import Path

EXP = Path(__file__).resolve().parent
NOC = EXP.parent.parent
REPO = NOC.parent
DATA = NOC / "data" / "dv200_12top"
MEM = REPO / "memory-simulator" / "data"
CORE = REPO / "core-simulator" / "data"
BUNDLE = REPO / "PG94_TuringSim_7b40a63_复测交接包" / "evidence"
SIM = NOC / "build" / "simulator"
SYSTEM = DATA / "system.cfg"
SYSTEM_COMP1 = DATA / "system_aic_compcost1.cfg"

# name, mode, extra CoreProtocol tokens, system cfg
CASES = [
    ("hit_base", "hit", [], SYSTEM),
    ("miss_base", "miss", [], SYSTEM),
    ("hit_win8", "hit", ["coc.p_tx_req_buffer_size=8"], SYSTEM),
    ("miss_win8", "miss", ["coc.p_tx_req_buffer_size=8"], SYSTEM),
    ("hit_win16", "hit", ["coc.p_tx_req_buffer_size=16"], SYSTEM),
    ("miss_win16", "miss", ["coc.p_tx_req_buffer_size=16"], SYSTEM),
    ("hit_win28", "hit", ["coc.p_tx_req_buffer_size=28"], SYSTEM),
    ("miss_win28", "miss", ["coc.p_tx_req_buffer_size=28"], SYSTEM),
    ("hit_comp1", "hit", [], SYSTEM_COMP1),
    ("hit_win8_comp1", "hit", ["coc.p_tx_req_buffer_size=8"], SYSTEM_COMP1),
    ("miss_rl24", "miss", ["hbm.RL=24"], SYSTEM),
    ("hit_ostd1024", "hit", ["core.read_ostd_64b=1024"], SYSTEM),
    ("miss_ostd1024", "miss", ["core.read_ostd_64b=1024"], SYSTEM),
]


def ensure_comp1() -> None:
    text = SYSTEM.read_text()
    old = "devport AIC 1.5 1 2"
    new = "devport AIC 1.5 1 1"
    if old not in text:
        raise SystemExit(f"{SYSTEM} has no '{old}'")
    SYSTEM_COMP1.write_text(
        text.replace(old, new + "  # bottleneck probe: CompData costs 1 flit instead of 2\n", 1)
    )


def write_case(case_dir: Path, mode: str, extra: list[str], system: Path) -> None:
    wl = BUNDLE / ("hit13056" if mode == "hit" else "miss12032") / "workload.cfg"
    tokens = [
        f"workload={wl}",
        f"corecfg={CORE / 'dv200_12top_aicore.cfg'}",
        "cores=120",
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
    tokens.extend(extra)
    case_dir.mkdir(parents=True, exist_ok=True)
    (case_dir / "config.txt").write_text(
        f"numRepeats 1\nMultiRing {system}\nCoreProtocol {' '.join(tokens)}\n"
    )


def parse_stats(path: Path) -> dict[str, float]:
    out = {}
    for line in path.read_text().splitlines():
        parts = line.split()
        if len(parts) >= 2:
            try:
                out[parts[0]] = float(parts[1])
            except ValueError:
                pass
    return out


def run_one(spec, out_root: Path, jobs_note: str) -> str:
    name, mode, extra, system = spec
    case_dir = out_root / name
    results = case_dir / "results"
    results.mkdir(parents=True, exist_ok=True)
    write_case(case_dir, mode, extra, system)
    env = {**os.environ, "OMP_NUM_THREADS": "1"}
    proc = subprocess.run(
        [str(SIM), "--config", str(case_dir / "config.txt"), "--data", str(NOC / "data"),
         "--results-dir", str(results)],
        cwd=str(case_dir),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        env=env,
    )
    (case_dir / "console.log").write_text(proc.stdout)
    stats_files = sorted(results.glob("statistics_*"))
    if proc.returncode != 0 or not stats_files:
        tail = proc.stdout.strip().splitlines()[-1] if proc.stdout.strip() else ""
        return f"{name}: FAIL {proc.returncode} {tail}"
    st = parse_stats(stats_files[-1])
    ns = st.get("simulatedNs", 0.0)
    b = st.get("bytesRead", 0.0)
    gbs = b / ns if ns else 0.0
    return (
        f"{name:16} {gbs:8.1f} GB/s  ns {ns:8.1f}  L2hit {st.get('haTagHit', 0):.0f} "
        f"miss {st.get('haTagMiss', 0):.0f}  ioStall {st.get('cocIoStallCycles', 0):.0f} "
        f"lat {st.get('averageCoreReadLatencyNs', 0):.1f}  hbmLat {st.get('haHbmAvgReadLatencyNs', 0):.2f} "
        f"ostd {st.get('maxReadOstd64B', 0):.0f}  sllcBlk {st.get('sllcTxBlockedCycles', 0):.0f} "
        f"sllcUtil {st.get('sllcPldUtil', 0):.3f}  drained {st.get('drained', 0):.0f}"
    )


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--jobs", type=int, default=3)
    p.add_argument("--cases", nargs="*")
    p.add_argument("--out", type=Path, default=EXP / "out")
    args = p.parse_args()
    if not SIM.exists():
        print(f"missing {SIM}", file=sys.stderr)
        return 1
    ensure_comp1()
    selected = [c for c in CASES if not args.cases or c[0] in args.cases]
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    lines = []
    if args.jobs <= 1:
        for spec in selected:
            print(f"[run] {spec[0]}", flush=True)
            lines.append(run_one(spec, out, ""))
            print(lines[-1], flush=True)
    else:
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
            futs = [ex.submit(run_one, spec, out, "") for spec in selected]
            for fut in futs:
                line = fut.result()
                lines.append(line)
                print(line, flush=True)
    (out / "summary.txt").write_text("\n".join(lines) + "\n")
    return 0 if all("FAIL" not in ln for ln in lines) else 2


if __name__ == "__main__":
    raise SystemExit(main())
