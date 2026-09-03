#/bin/bash
set -e

cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
mkdir -p output/results-perf
rm -f output/results-perf/*
scripts/flamescript.sh build/simulator --results-dir output/results-perf
