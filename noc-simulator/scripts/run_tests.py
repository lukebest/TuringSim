#!/usr/bin/env python3
"""Run the simulator tests in noc-simulator/tests.

Each folder there with a config.txt is a test case:
  config.txt        the simulator config; relative paths in it are under
                    noc-simulator/data (test inputs live in data/tests)
  expected/         files the run must reproduce exactly"""
import argparse
import os
import subprocess
import sys
import tempfile

NOC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TESTS = os.path.join(NOC, "tests")
DATA = os.path.join(NOC, "data")


def run(simulator, case, results_dir):
    return subprocess.run(
        [simulator, "--config", os.path.join(case, "config.txt"),
         "--data", DATA, "--results-dir", results_dir],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)


def check_outputs(case, results_dir):
    diff = subprocess.run(
        ["diff", "-r", os.path.join(case, "expected"), results_dir],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return diff.stdout.splitlines()


def main():
    parser = argparse.ArgumentParser(description="Run all the simulator tests.")
    parser.add_argument("--simulator", default=os.path.join(NOC, "build", "simulator"),
                        help="simulator binary (default: noc-simulator/build/simulator)")
    args = parser.parse_args()

    if not os.path.isfile(args.simulator):
        parser.error(f"simulator not found: {args.simulator} (build it with scripts/compile.sh)")
    simulator = os.path.abspath(args.simulator)

    names = sorted(
        d for d in os.listdir(TESTS)
        if os.path.isfile(os.path.join(TESTS, d, "config.txt")))

    failed = 0
    for name in names:
        case = os.path.join(TESTS, name)
        with tempfile.TemporaryDirectory() as results_dir:
            proc = run(simulator, case, results_dir)
            if proc.returncode != 0:
                problems = [f"the run failed (exit {proc.returncode})",
                            *proc.stdout.splitlines()[-5:]]
            else:
                problems = check_outputs(case, results_dir)
        print(("FAIL " if problems else "PASS ") + name)
        for line in problems:
            print("     " + line)
        failed += bool(problems)

    print(f"{len(names) - failed}/{len(names)} passed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
