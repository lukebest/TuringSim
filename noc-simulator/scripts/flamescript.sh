#!/bin/bash
time sudo perf record -F 100 -g $@
sudo perf script > perf/out.perf
~/Desktop/flamegraph/stackcollapse-perf.pl perf/out.perf > perf/out.folded
~/Desktop/flamegraph/flamegraph.pl perf/out.folded > perf/flamegraph.svg
sxiv perf/flamegraph.svg
