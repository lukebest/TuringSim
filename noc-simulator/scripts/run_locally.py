#!/usr/bin/env python3
import os
import glob
import re
import subprocess
import sys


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

    output_base = "./output"  
    os.makedirs(output_base, exist_ok=True)
    if len(sys.argv) > 1:
        results_dir = sys.argv[1]
    else:
        results_dir = get_next_results_dir(output_base)

    os.makedirs(results_dir, exist_ok=True)

    print("--- Running Simulator ---")

    r = subprocess.run(["build/simulator", "--results-dir", results_dir])

    if r.returncode != 0:
        sys.exit(r.returncode)

if __name__ == "__main__":
    main()
