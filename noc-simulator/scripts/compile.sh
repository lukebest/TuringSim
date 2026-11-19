#!/usr/bin/env bash
# Build the simulator; works from any folder.
#   scripts/compile.sh [Release|Debug] [build-dir]   (build-dir is relative to noc-simulator/)
set -euo pipefail

BUILD_TYPE="${1:-Release}"
BUILD_DIR="${2:-build}"

cd "$(dirname "${BASH_SOURCE[0]}")/.."
cmake -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
cmake --build "$BUILD_DIR" --config "$BUILD_TYPE"
