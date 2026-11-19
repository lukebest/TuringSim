# Shared helper: run the NoC simulator on a DAG file.
# Swaps noc-simulator/config.txt for the run and restores it byte-identically
# afterwards (even on failure). Returns (returncode, combined_output, results_dir).
# Copied from integration/node_level/tests/protocol/sim_runner.py (core-level copy).
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..', '..'))
NOC = os.path.join(REPO, 'noc-simulator')


def _find_simulator():
    build = os.path.join(NOC, 'build')
    if sys.platform == 'win32':
        candidates = (os.path.join(build, 'Release', 'simulator.exe'),
                      os.path.join(build, 'simulator.exe'))
    else:
        candidates = (os.path.join(build, 'simulator'),
                      os.path.join(build, 'Release', 'simulator'))
    return next((path for path in candidates if os.path.isfile(path)), None), candidates


def run_sim(dag_path, graph, timeout=900):
    sim, candidates = _find_simulator()
    if sim is None:
        raise RuntimeError("simulator not built; expected one of: " + ", ".join(candidates))
    dag_path = os.path.abspath(dag_path).replace('\\', '/')
    results_dir = tempfile.mkdtemp(prefix='trace_test_').replace('\\', '/')

    # The config lives in the results folder; the simulator keeps it as its copy.
    config = os.path.join(results_dir, 'config.txt')
    with open(config, 'w', newline='\n') as f:
        f.write(f"TraceProtocol {dag_path}\n"
                f"Graph {graph}\n"
                "DijkstraRouting\n"
                "MinimumAverageArbiter\n"
                "numRepeats 1\n"
                "NoOpGenerator\n")
    r = subprocess.run([sim, '--config', config, '--data', os.path.join(NOC, 'data'), '--results-dir', results_dir],
                       capture_output=True, text=True, timeout=timeout)
    return r.returncode, r.stdout + r.stderr, results_dir
