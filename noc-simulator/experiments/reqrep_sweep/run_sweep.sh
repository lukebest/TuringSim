#!/usr/bin/env bash
set -u
ROOT=/mnt/c/Users/c84432130/Downloads/sim/noc-sim/noc-simulator
SIM="$ROOT/build-wsl/simulator"
SWEEP="$ROOT/experiments/reqrep_sweep"

echo "=== SWEEP START $(date) ==="
for D in mesh16 others; do
  echo "=== START $D $(date) ==="
  cd "$SWEEP/$D" || { echo "cd failed for $D"; continue; }
  rm -rf results
  mkdir results
  "$SIM" --results-dir results > results/run.log 2>&1
  rc=$?
  stats=$(ls results/statistics_* 2>/dev/null | wc -l)
  echo "=== DONE $D exit=$rc stats=$stats $(date) ==="
done
echo "=== SWEEP ALL DONE $(date) ==="
