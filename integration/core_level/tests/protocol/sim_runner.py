# Shared helper: run the NoC simulator on a DAG file.
# Writes the config into a fresh results folder and runs the simulator with it.
# Returns (returncode, combined_output, results_dir).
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


def run_sim(dag_path, graph, timeout=900, mapping=None, ejection_latency=None):
    """graph: the config line for the topology, e.g. "Mesh 4 4"; with
    ejection_latency it must be "Graph <file>"."""
    sim, candidates = _find_simulator()
    if sim is None:
        raise RuntimeError("simulator not built; expected one of: " + ", ".join(candidates))
    dag_path = os.path.abspath(dag_path).replace('\\', '/')
    results_dir = tempfile.mkdtemp(prefix='trace_test_').replace('\\', '/')

    # Callers pass either a config line ("Mesh 4 4") or a topology file path.
    kind = graph.split(maxsplit=1)[0]
    if kind not in {"Mesh", "Graph", "TileGraph", "StripedMesh", "MultiRing", "Torus"}:
        graph = "Graph " + os.path.abspath(graph).replace('\\', '/')

    if ejection_latency is not None:
        # ejection latency is a topology parameter: run on a copy of the graph
        # with a default for every node (the graph must not set one already),
        # kept out of the results folder, where the simulator writes its own copy
        kind, name = graph.split(maxsplit=1)
        assert kind == 'Graph', "ejection_latency needs a graph file: 'Graph <file>'"
        source = name if os.path.isabs(name) else os.path.join(NOC, 'data', name)
        with open(source, encoding='utf-8') as f:
            lines = f.read().splitlines()
        first = next(i for i, line in enumerate(lines) if line.startswith('topology '))
        lines.insert(first + 1, f"default node ejectionLatency={ejection_latency}")
        copy = os.path.join(tempfile.mkdtemp(prefix='trace_graph_'),
                            os.path.basename(source)).replace('\\', '/')
        with open(copy, 'w', encoding='utf-8', newline='\n') as f:
            f.write("\n".join(lines) + "\n")
        graph = f"Graph {copy}"
    trace = f"TraceProtocol {dag_path}"
    if mapping is not None:
        trace += " " + os.path.abspath(mapping).replace('\\', '/')
    # The config lives in the results folder; the simulator keeps it as its copy.
    config = os.path.join(results_dir, 'config.txt')
    with open(config, 'w', newline='\n') as f:
        f.write(f"{trace}\n"
                f"{graph}\n"
                "DijkstraRouting\n"
                "MinimumAverageArbiter\n"
                "numRepeats 1\n"
                "NoOpGenerator\n")
    r = subprocess.run([sim, '--config', config, '--data', os.path.join(NOC, 'data'), '--results-dir', results_dir],
                       capture_output=True, text=True, timeout=timeout)
    return r.returncode, r.stdout + r.stderr, results_dir
