#!/usr/bin/env bash
# Dual-run one probe case: MoonSim -> canonical CSV, ESL (via ./esl_run.sh) -> canonical CSV,
# then event-level diff. Run inside the internal machine; only out/<case>/REPORT.md leaves.
#
# Usage:
#   MOON_BIN=/path/to/simulator ./run_both.sh <case> [workdir]
#
# Environment:
#   MOON_BIN   MoonSim simulator binary          (required)
#   MOON_DATA  data dir passed to --data         (default: cases/<case>/data)
#   MOON_GHZ   cycles per ns for the flit trace  (default: 2.8)
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
# Works from a bundle root (noc-simulator next to the script) and from a synced
# repository (script under scripts/calibration).
if [ -d "$here/noc-simulator" ]; then ROOT="$here"; else ROOT="$(cd "$here/../.." && pwd)"; fi

case_arg="${1:?usage: run_both.sh <case-name|case-dir> [workdir]}"
if [ -d "$case_arg" ]; then
    case_dir="$(cd "$case_arg" && pwd)"
else
    case_dir="$ROOT/cases/$case_arg"
    [ -d "$case_dir" ] || case_dir="$ROOT/noc-simulator/experiments/$case_arg"
fi
case_name="$(basename "$case_dir")"
workdir="${2:-$ROOT/out/$case_name}"

[ -d "$case_dir" ] || { echo "[ERR] no such case: $case_dir" >&2; exit 2; }
[ -f "$case_dir/config.txt" ] || { echo "[ERR] missing $case_dir/config.txt" >&2; exit 2; }

moon_bin="${MOON_BIN:?set MOON_BIN to the MoonSim simulator binary}"
case "$moon_bin" in /*) ;; *) moon_bin="$(cd "$(dirname "$moon_bin")" && pwd)/$(basename "$moon_bin")";; esac
data_dir="${MOON_DATA:-$case_dir}"

mkdir -p "$workdir/moon" "$workdir/esl"
workdir="$(cd "$workdir" && pwd)"
data_dir="$(cd "$data_dir" && pwd)"

echo "[1/4] MoonSim run"
# Relative paths inside config.txt (MultiRing, corecfg, traceDir) resolve against the
# process CWD, so the simulator must start inside the data directory.
( cd "$data_dir" && "$moon_bin" --config "$case_dir/config.txt" --data "$data_dir" \
      --results-dir "$workdir/moon" )
tgt=""
nbytes=""
since=""
win=""
lim=""
txfile=""
txcol=""
node=""
chan=""
if [ -f "$case_dir/probe.cfg" ]; then
    tgt="$(sed -n 's/^tgt=//p' "$case_dir/probe.cfg")"
    nbytes="$(sed -n 's/^bytes=//p' "$case_dir/probe.cfg")"
    since="$(sed -n 's/^since=//p' "$case_dir/probe.cfg")"
    win="$(sed -n 's/^window=//p' "$case_dir/probe.cfg")"
    lim="$(sed -n 's/^limit=//p' "$case_dir/probe.cfg")"
    txfile="$(sed -n 's/^txfile=//p' "$case_dir/probe.cfg")"
    txcol="$(sed -n 's/^txcol=//p' "$case_dir/probe.cfg")"
    node="$(sed -n 's/^node=//p' "$case_dir/probe.cfg")"
    chan="$(sed -n 's/^channel=//p' "$case_dir/probe.cfg")"
fi

trace_dir="$data_dir/trace"
[ -d "$trace_dir" ] || trace_dir="$workdir/moon/trace"
[ -d "$trace_dir" ] || trace_dir="$workdir/moon"
python3 "$ROOT/noc-simulator/tools/flit_to_canonical.py" \
    --trace-dir "$trace_dir" --scope ring ${tgt:+--only-tgt "$tgt"} --out "$workdir/moon.csv"

if [ -f "$trace_dir/calib_events.csv" ]; then
    echo "[2b/4] MoonSim SoC 7-stage baseline"
    python3 "$ROOT/noc-simulator/tools/soc_calib_diff.py" \
        --case "$case_name" --moon-only "$workdir/moon" --out-dir "$workdir"
fi

if [ ! -x "$ROOT/esl_run.sh" ]; then
    echo "[STOP] esl_run.sh not found: MoonSim side is ready at $workdir/moon.csv" >&2
    echo "       write esl_run.sh (case_name, outdir) and re-run" >&2
    exit 3
fi

echo "[2/4] ESL run"
"$ROOT/esl_run.sh" "$case_name" "$workdir/esl"

if [ -f "$trace_dir/calib_events.csv" ]; then
    echo "[3b/4] Multi-layer SoC paired diff & config audit"
    python3 "$ROOT/noc-simulator/tools/soc_calib_diff.py" \
        --case "$case_name" --moon "$workdir/moon" --esl-logs "$workdir/esl/logs" --out-dir "$workdir"
    if [ -n "${ESL_DIR:-}" ] && [ -d "$ESL_DIR" ] && [ -f "$ROOT/noc-simulator/tools/cfg_audit.py" ]; then
        python3 "$ROOT/noc-simulator/tools/cfg_audit.py" \
            --esl-dir "$ESL_DIR" --moon-repo "$ROOT" --out-dir "$workdir"
    fi
    python3 "$ROOT/noc-simulator/tools/sanitize_check.py" "$workdir"/REPORT_"$case_name".md "$workdir"/DIFF_"$case_name".json
fi

echo "[3/4] Normalise ESL log"
# This round compares the NoC layer: ESL per-flit log vs MoonSim flit.csv.
# The HA layer needs a MoonSim-side HHA converter that does not exist yet.
map="$case_dir/field_map.json"
[ -f "$map" ] || map="$ROOT/esl_flit_map.json"
[ -f "$map" ] || map="$ROOT/docs/calibration/esl_flit_map.json"
python3 "$ROOT/noc-simulator/tools/esl_shim.py" \
    --in "$workdir/esl/logs" --map "$map" ${tgt:+--only-tgt "$tgt"} ${win:+--time-window "$win"} --out "$workdir/esl.csv"

echo "[4/4] Differential"
# A large event-count asymmetry means the two runs did not do the same work; a diff
# report from that is misleading, so stop before writing one.
n_ref=$(($(wc -l < "$workdir/esl.csv") - 1))
n_ext=$(($(wc -l < "$workdir/moon.csv") - 1))
if [ "$n_ref" -eq 0 ] || [ "$n_ext" -eq 0 ]; then
    echo "[STOP] one side has no events after filtering: esl=$n_ref moon=$n_ext" >&2
    echo "       the filter removed the probe; check probe.cfg before diffing" >&2
    exit 4
fi
if [ -n "$lim" ] || [ -n "$txfile" ]; then
    : # a limit or a transaction-set filter defines the comparison by construction
elif [ "$n_ref" -gt 0 ] && [ "$n_ext" -gt 0 ]; then
    lo=$n_ref; hi=$n_ext; [ "$hi" -ge "$lo" ] || { lo=$n_ext; hi=$n_ref; }
    if [ $((hi / lo)) -ge 4 ]; then
        echo "[STOP] event counts differ too much: esl=$n_ref moon=$n_ext" >&2
        echo "       the two runs did not execute the same probe; fix the input first" >&2
        exit 4
    fi
fi
python3 "$ROOT/noc-simulator/tools/event_diff.py" \
    --probe "$case_name" --ref "$workdir/esl.csv" --ext "$workdir/moon.csv" \
    --key addr --align first --tol 0 ${tgt:+--only-addr "$tgt"} ${nbytes:+--only-bytes "$nbytes"} ${since:+--ref-since "$since"} ${win:+--window "$win"} ${lim:+--limit "$lim"} ${txfile:+--only-tx-file "$case_dir/$txfile"} ${txcol:+--tx-col "$txcol"} ${node:+--only-node "$node"} ${chan:+--only-channel "$chan"} --out "$workdir/REPORT.md"
rc=$?
echo "[DONE] report: $workdir/REPORT.md (exit $rc)"
exit "$rc"
