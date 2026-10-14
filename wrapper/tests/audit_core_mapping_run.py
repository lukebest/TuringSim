"""Opt-in independent numeric-dependency/physical-hop audit for a core run.

Uses two int64 cycle arrays plus root flags (about 17 bytes/operation before
array capacity). Run separately AFTER the simulator, not alongside it. OP
labels are retained names; numeric dependency identity is OP record position.
"""
import argparse
import json
from pathlib import Path

from validate_core_mapping import independent_audit, key_values, one_file


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dag", type=Path, required=True)
    parser.add_argument("--graph", type=Path, required=True)
    parser.add_argument("--results-dir", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    stats = key_values(one_file(args.results_dir, "statistics_*"))
    result = independent_audit(args.dag, one_file(args.results_dir, "trace_timing_*"),
                               args.graph, stats)
    args.out.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2), flush=True)


if __name__ == "__main__":
    main()
