#!/usr/bin/env bash
# Build, then run; arguments go to run_locally.py, whose defaults use the current folder.
#   scripts/compile_and_run.sh [--config F] [--data D] [--results-dir R]
set -euo pipefail

SCRIPTS="$(dirname "${BASH_SOURCE[0]}")"
"$SCRIPTS/compile.sh"
python3 "$SCRIPTS/run_locally.py" "$@"
