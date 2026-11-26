#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NOC_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
ROOT_DIR="$(cd "${NOC_DIR}/.." && pwd)"
OUT_DIR="${1:-${SCRIPT_DIR}/out}"
TRACE_DIR="${OUT_DIR}/trace"
REF_JSON="${ROOT_DIR}/trace/log/trace_af01/report.json.gz"

echo "=== [1/4] Building simulator ==="
cmake --build "${NOC_DIR}/build" -j"$(nproc)" --target simulator

echo "=== [2/4] Running af01 12top_2bot trace simulation ==="
mkdir -p "${OUT_DIR}" "${TRACE_DIR}"
(cd "${SCRIPT_DIR}" && "${NOC_DIR}/build/simulator" --results-dir "${OUT_DIR}")

echo "=== [3/4] Generating MoonSim trace report ==="
python3 "${NOC_DIR}/tools/trace_perf.py" \
    --dev "${TRACE_DIR}/flit.csv" \
    --pkt "${TRACE_DIR}/pkg.csv" \
    --exc "${TRACE_DIR}/exc.csv" \
    --full "${TRACE_DIR}/flit.csv" \
    --window 24.64:10499.64 \
    --routing-limit 10 \
    --out "${OUT_DIR}/report.md" \
    --json "${OUT_DIR}/report.json"

echo "=== [4/4] Comparing against ESL reference report ==="
python3 "${NOC_DIR}/tools/trace_compare.py" \
    --ref "${REF_JSON}" \
    --mine "${OUT_DIR}/report.json" \
    --out "${OUT_DIR}/diff.md"

echo "Done. Report: ${OUT_DIR}/report.md | Diff: ${OUT_DIR}/diff.md"
