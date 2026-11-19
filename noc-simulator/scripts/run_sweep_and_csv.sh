#!/usr/bin/env bash
# One-shot ReqRep Core->MC sweep: run every config dir, then write one CSV per
# configuration (topology x routing) with one row per injection rate, averaged
# over the repeats (seeds). CSVs land in experiments/reqrep_sweep/csv/.
#
#   SIM=/path/to/simulator OMP_NUM_THREADS=32 scripts/run_sweep_and_csv.sh
#
# Optional positional args: which config subdirs to run (default: mesh16 others).
# OMP_NUM_THREADS sets how many runs execute concurrently; peak memory scales
# with it (each thread holds one full 2M-packet simulation).
set -u
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SWEEP="$ROOT/experiments/reqrep_sweep"
PY="${PYTHON:-python3}"

# Locate the simulator binary (override with SIM=...).
SIM="${SIM:-}"
if [ -z "$SIM" ]; then
  for c in "$ROOT/build/simulator" "$ROOT/build-wsl/simulator"; do
    [ -x "$c" ] && SIM="$c" && break
  done
fi
[ -x "${SIM:-}" ] || { echo "ERROR: simulator not found; set SIM=/path/to/simulator" >&2; exit 1; }

DIRS=("$@"); [ ${#DIRS[@]} -eq 0 ] && DIRS=(mesh16 others)
echo "simulator : $SIM"
echo "threads   : ${OMP_NUM_THREADS:-<all cores>}"

RESULT_DIRS=()
for D in "${DIRS[@]}"; do
  echo "=== RUN $D $(date) ==="
  [ -f "$SWEEP/$D/config.txt" ] || { echo "skip: missing $SWEEP/$D/config.txt" >&2; continue; }
  rm -rf "$SWEEP/$D/results" && mkdir "$SWEEP/$D/results"
  "$SIM" --config "$SWEEP/$D/config.txt" --data "$ROOT/data" --results-dir "$SWEEP/$D/results" > "$SWEEP/$D/results/run.log" 2>&1
  echo "=== DONE $D exit=$? stats=$(ls "$SWEEP/$D"/results/statistics_* 2>/dev/null | wc -l) $(date) ==="
  RESULT_DIRS+=("$SWEEP/$D/results")
done

CSVDIR="$SWEEP/csv"
echo "=== AGGREGATE -> $CSVDIR $(date) ==="
"$PY" "$ROOT/scripts/aggregate_sweep.py" --outdir "$CSVDIR" "${RESULT_DIRS[@]}"
ls "$CSVDIR"
echo "=== ALL DONE $(date) ==="
