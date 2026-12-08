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
case_name="${1:?usage: run_both.sh <case> [workdir]}"
workdir="${2:-$here/out/$case_name}"
case_dir="$here/cases/$case_name"

[ -d "$case_dir" ] || { echo "[ERR] no such case: $case_dir" >&2; exit 2; }
[ -f "$case_dir/config.txt" ] || { echo "[ERR] missing $case_dir/config.txt" >&2; exit 2; }

moon_bin="${MOON_BIN:?set MOON_BIN to the MoonSim simulator binary}"
data_dir="${MOON_DATA:-$case_dir}"

mkdir -p "$workdir/moon" "$workdir/esl"

echo "[1/4] MoonSim run"
"$moon_bin" --config "$case_dir/config.txt" --data "$data_dir" --results-dir "$workdir/moon"
python3 "$here/noc-simulator/tools/flit_to_canonical.py" \
    --trace-dir "$workdir/moon" --out "$workdir/moon.csv"

if [ ! -x "$here/esl_run.sh" ]; then
    echo "[STOP] esl_run.sh not found: MoonSim side is ready at $workdir/moon.csv" >&2
    echo "       write esl_run.sh (case_name, outdir) and re-run" >&2
    exit 3
fi

echo "[2/4] ESL run"
"$here/esl_run.sh" "$case_name" "$workdir/esl"

echo "[3/4] Normalise ESL log"
# This round compares the NoC layer: ESL per-flit log vs MoonSim flit.csv.
# The HA layer needs a MoonSim-side HHA converter that does not exist yet.
map="$case_dir/field_map.json"
[ -f "$map" ] || map="$here/esl_flit_map.json"
python3 "$here/noc-simulator/tools/esl_shim.py" \
    --in "$workdir/esl/logs" --map "$map" --out "$workdir/esl.csv"

echo "[4/4] Differential"
python3 "$here/noc-simulator/tools/event_diff.py" \
    --probe "$case_name" --ref "$workdir/esl.csv" --ext "$workdir/moon.csv" \
    --out "$workdir/REPORT.md"
rc=$?
echo "[DONE] report: $workdir/REPORT.md (exit $rc)"
exit "$rc"
