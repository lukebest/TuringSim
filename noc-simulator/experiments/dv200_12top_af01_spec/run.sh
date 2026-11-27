#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NOC_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
ROOT_DIR="$(cd "${NOC_DIR}/.." && pwd)"

HALF=0
OUT_DIR=""
DATA_DIR="${SCRIPT_DIR}"
CONFIG_FILE="${SCRIPT_DIR}/config.txt"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --half)
            HALF=1
            shift
            ;;
        --config)
            CONFIG_FILE="$2"
            shift 2
            ;;
        --data)
            DATA_DIR="$2"
            shift 2
            ;;
        --results-dir)
            OUT_DIR="$2"
            shift 2
            ;;
        *)
            OUT_DIR="$1"
            shift
            ;;
    esac
done

if [[ -z "${OUT_DIR}" ]]; then
    if [[ "${HALF}" -eq 1 ]]; then
        OUT_DIR="${SCRIPT_DIR}/out_half"
    else
        OUT_DIR="${SCRIPT_DIR}/out"
    fi
fi

mkdir -p "${OUT_DIR}"

if [[ ! -x "${NOC_DIR}/build/simulator" ]]; then
    echo "=== Building simulator ==="
    cmake --build "${NOC_DIR}/build" -j"$(nproc)" --target simulator
fi

RUN_CONFIG="${CONFIG_FILE}"
CHECK_ARGS=()

if [[ "${HALF}" -eq 1 ]]; then
    # L3 half-chip check (10 §1, §7.5): 60 cores, block_dim=60, per-block work unchanged.
    HALF_WL="${OUT_DIR}/af01_half.cfg"
    sed 's/block_dim=120/block_dim=60/' "${ROOT_DIR}/core-simulator/data/workloads/microbench/af01.cfg" > "${HALF_WL}"
    RUN_CONFIG="${OUT_DIR}/config_half.txt"
    sed -e "s|workload=[^ ]*|workload=${HALF_WL}|" \
        -e 's|cores=120|cores=60|' \
        "${CONFIG_FILE}" > "${RUN_CONFIG}"
    CHECK_ARGS+=(--half)
fi

echo "=== Running dv200_12top af01 spec simulation (half=${HALF}) ==="
(cd "${DATA_DIR}" && "${NOC_DIR}/build/simulator" \
    --config "${RUN_CONFIG}" \
    --data "${DATA_DIR}" \
    --results-dir "${OUT_DIR}")

echo "=== Checking results against docs/external_impl/10_verification.md ==="
python3 "${NOC_DIR}/tools/spec_check.py" --results-dir "${OUT_DIR}" "${CHECK_ARGS[@]}"
