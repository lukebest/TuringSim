#/bin/bash
set -e

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
python3 scripts/run_locally.py
