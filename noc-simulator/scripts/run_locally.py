#!/usr/bin/env python3
"""Run the simulator. Defaults come from the current folder: ./config.txt,
./data and the next free ./output/results-N. The results folder is created."""
import argparse
import os
import re
import subprocess
import sys

NOC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def get_next_results_dir(base_dir, base_name="results"):
    """Find next available results-N directory. Never overwrites previous runs."""
    pattern = re.compile(r"^" + re.escape(base_name) + r"-(\d+)$")
    max_n = -1
    plain = os.path.join(base_dir, base_name)
    if os.path.isdir(plain):
        max_n = max(max_n, 0)
    try:
        for name in os.listdir(base_dir):
            m = pattern.match(name)
            if m:
                max_n = max(max_n, int(m.group(1)))
    except OSError:
        pass
    return os.path.join(base_dir, f"{base_name}-{max_n + 1}")


def main():

    parser = argparse.ArgumentParser(description="Run the NoC simulator.")
    parser.add_argument("--config", default="config.txt",
                        help="simulation config (default: ./config.txt)")
    parser.add_argument("--data", default="data",
                        help="base folder for relative paths in the config (default: ./data)")
    parser.add_argument("--results-dir",
                        help="output folder (default: next free ./output/results-N)")
    parser.add_argument("--simulator", default=os.path.join(NOC, "build", "simulator"),
                        help="simulator binary (default: noc-simulator/build/simulator)")
    args = parser.parse_args()

    if not os.path.isfile(args.config):
        parser.error(f"config file not found: {args.config}")
    if not os.path.isdir(args.data):
        parser.error(f"data folder not found: {args.data}")
    if not os.path.isfile(args.simulator):
        parser.error(f"simulator not found: {args.simulator} (build it with scripts/compile.sh)")

    results_dir = args.results_dir
    if results_dir is None:
        output_base = "./output"
        os.makedirs(output_base, exist_ok=True)
        results_dir = get_next_results_dir(output_base)

    os.makedirs(results_dir, exist_ok=True)

    cmd = [os.path.abspath(args.simulator),
           "--config", os.path.abspath(args.config),
           "--data", os.path.abspath(args.data),
           "--results-dir", os.path.abspath(results_dir)]

    print("--- Running Simulator ---")
    print(" ".join(cmd))

    r = subprocess.run(cmd)

    if r.returncode != 0:
        sys.exit(r.returncode)

if __name__ == "__main__":
    main()
