#!/usr/bin/env python3
"""Wrapper: one config file -> full integration flow in one command.

Loads config.toml, validates every field, resolves all derived values, then
executes the stages: generate -> map -> adapt -> noc -> validate.

Every run creates/overwrites one folder per parameter tuple:

    wrapper/run/{model}_{iter}_{moe_comm}_bpp{B}/
    ├── wse_wg/in/system.json + wse_wg/out/{nodes/,graph/,...}   (WG outdir)
    ├── mapper/Wafer{N}            (Graph line gets this absolute path)
    ├── adapter/wafer{N}_{iter}[_bpp{B}].dag
    └── noc_sim/in/config.txt + noc_sim/out/{statistics_*,trace_timing_*,logs/}

Fixed by design (not configurable): pp=1, core_grid=[6,6], dp_ffn=1, tp_ffn=1,
ep=num_nodes, n_redundant_shared_exp=4, expert_workload_model=empirical_mmlu,
spec_dec=0, nodes=all, layers=all, log=info, protocol=TraceProtocol,
generator=NoOpGenerator, mapper mode=internode.
"""
import argparse
import json
import re
import subprocess
import sys
import tomllib
from pathlib import Path

WRAPPER = Path(__file__).resolve().parent
REPO = WRAPPER.parent
WSE = REPO / "wse-workload-generator"
NOC = REPO / "noc-simulator"
INTEGRATION = REPO / "integration"

RUNS = WRAPPER / "run"  # one folder per parameter tuple (see module docstring)

DTYPES = {"fp16", "fp8"}
MOE_COMMS = {"alltoall", "multicast", "allgather"}
ITER_RE = re.compile(r"^(prefill|decode_first|decode_last|decode(\d+))$")
ESWN_RE = re.compile(r"^(?=.{4}$)(?=.*E)(?=.*S)(?=.*W)(?=.*N)[ESWN]{4}$")

# fixed system.json fields (see header); ep = num_nodes is derived
FIXED_SYSTEM = {"core_grid": [6, 6], "dp_ffn": 1, "tp_ffn": 1, "pp": 1,
                "n_redundant_shared_exp": 4, "expert_workload_model": "empirical_mmlu"}
# fixed generate_nodes CLI fields: spec_dec=0, nodes=all, layers=all, log=info


class ConfigError(Exception):
    pass


def _routing_ok(entry: str) -> bool:
    t = entry.split()
    if not t:
        return False
    name, args = t[0], t[1:]
    if name == "DijkstraRouting":
        return not args
    if name == "BestEffortXYRouting":
        return len(args) <= 1 and (not args or args[0] in ("XY", "YX"))
    if name in ("DijkstraRoutingPropagateQueueSize", "DijkstraRoutingPropagateDeflectionValues"):
        return len(args) == 1 and args[0].lstrip("-").isdigit()
    if name == "DijkstraRoutingThresholdPropagation":
        return len(args) >= 1 and all(a.lstrip("-").isdigit() for a in args)
    return False


def _arbiter_ok(entry: str) -> bool:
    t = entry.split()
    if not t:
        return False
    if t[0] == "MinimumAverageArbiter":
        return len(t) == 1
    if t[0] == "DirectionalArbiter":
        return len(t) == 2 and bool(ESWN_RE.match(t[1]))
    return False


def load_and_validate(path: Path) -> dict:
    errs = []
    cfg = tomllib.loads(path.read_text())

    def get(*keys, required=True, default=None):
        node = cfg
        for k in keys:
            if not isinstance(node, dict) or k not in node:
                if required:
                    errs.append(f"missing key: {'.'.join(keys)}")
                    return None
                return default
            node = node[k]
        return node

    for repo_dir, name in ((WSE, "wse-workload-generator"), (NOC, "noc-simulator")):
        if not repo_dir.is_dir():
            errs.append(f"repo folder not found: {name} (expected at {repo_dir})")

    # --- run ---
    skip_generation = bool(get("run", "skip_generation"))
    skip_mapper = bool(get("run", "skip_mapper"))
    run_name = get("run", "name", required=False)
    outdir = get("run", "outdir", required=False)  # advanced: default <run folder>/wse_wg/out
    if outdir:
        outdir = Path(outdir)
        if not outdir.is_absolute():
            outdir = WRAPPER / outdir

    # --- workload ---
    model = get("workload", "model_config")
    dtype = get("workload", "dtype")
    bsz = get("workload", "bsz")
    prefill_len = get("workload", "prefill_len")
    decode_len = get("workload", "decode_len")
    only_decode = get("workload", "only_decode")
    only_prefill = get("workload", "only_prefill")
    simplified = get("workload", "simplified_decode")
    iteration = get("workload", "iteration")

    model_path = None
    if model is not None:
        model_path = WSE / "configs" / (model if model.endswith(".json") else model + ".json")
        if not model_path.is_file():
            errs.append(f"model_config {model!r}: file not found ({model_path}); legal: deepseekv3 | llama3")
    if dtype not in DTYPES:
        errs.append(f"dtype {dtype!r}: must be one of {sorted(DTYPES)}")
    for key, val in (("bsz", bsz), ("prefill_len", prefill_len), ("decode_len", decode_len)):
        if not isinstance(val, int) or val < 1:
            errs.append(f"{key} must be a positive integer, got {val!r}")
    for key, val in (("only_decode", only_decode), ("only_prefill", only_prefill), ("simplified_decode", simplified)):
        if val not in (0, 1):
            errs.append(f"{key} must be 0 or 1, got {val!r}")
    if only_decode == 1 and only_prefill == 1:
        errs.append("only_decode and only_prefill cannot both be 1")

    # --- iteration (validity matrix) ---
    iter_file = None
    m = ITER_RE.match(iteration or "")
    if not m:
        errs.append(f"iteration {iteration!r}: must be prefill | decode_first | decode_last | decode<N>")
    elif not errs:
        if iteration == "prefill":
            if only_decode == 1:
                errs.append("iteration=prefill requires only_decode=0 (prefill phase must be generated)")
            iter_file = "prefill"
        else:
            if only_prefill == 1:
                errs.append(f"iteration={iteration} requires only_prefill=0 (decode phase must be generated)")
            if iteration == "decode_first":
                iter_file = "decode0"
            elif iteration == "decode_last":
                iter_file = f"decode{decode_len - 1}" if isinstance(decode_len, int) else None
            else:  # decode<N>
                n = int(m.group(2))
                if simplified == 1:
                    errs.append(f"iteration=decode{n} requires simplified_decode=0 "
                                "(only first/last are generated when simplified)")
                if isinstance(decode_len, int) and not 0 <= n <= decode_len - 1:
                    errs.append(f"iteration=decode{n} out of range 0..decode{decode_len - 1}")
                iter_file = f"decode{n}"

    # --- parallelism ---
    grid = get("parallelism", "node_grid")
    if not (isinstance(grid, list) and len(grid) == 2 and all(isinstance(x, int) and x > 0 for x in grid)):
        errs.append(f"node_grid must be [rows, cols] of positive ints, got {grid!r}")
    phases = {}
    num_nodes = None
    for phase in ("prefill", "decode"):
        dp = get("parallelism", phase, "dp_attn")
        tp = get("parallelism", phase, "tp_attn")
        sp = get("parallelism", phase, "sp")
        mc = get("parallelism", phase, "moe_comm")
        phases[phase] = {"dp_attn": dp, "tp_attn": tp, "sp": sp, "moe_comm": mc}
        if not all(isinstance(x, int) and x > 0 for x in (dp, tp, sp)):
            errs.append(f"parallelism.{phase}: dp_attn/tp_attn/sp must be positive ints")
            continue
        if mc not in MOE_COMMS:
            errs.append(f"parallelism.{phase}.moe_comm {mc!r}: must be one of {sorted(MOE_COMMS)}")
        n = dp * tp * sp  # pp = 1 (fixed)
        if num_nodes is None:
            num_nodes = n
        elif n != num_nodes:
            errs.append(f"parallelism mismatch: prefill gives {num_nodes} nodes, {phase} gives {n}")
    if num_nodes is not None and isinstance(grid, list) and len(grid) == 2:
        if grid[0] * grid[1] != num_nodes:
            errs.append(f"node_grid {grid} = {grid[0] * grid[1]} nodes, but parallelism gives {num_nodes}")

    # --- adapter ---
    bpp = get("adapter", "bytes_per_packet")
    mac_rate = get("adapter", "mac_rate")
    elem_rate = get("adapter", "elem_rate")
    if not isinstance(bpp, int) or bpp < 0:
        errs.append(f"bytes_per_packet must be an integer >= 0, got {bpp!r}")
    for key, val in (("mac_rate", mac_rate), ("elem_rate", elem_rate)):
        if not isinstance(val, int) or val < 1:
            errs.append(f"{key} must be a positive integer, got {val!r}")

    # --- noc ---
    routing = get("noc", "routing")
    arbiters = get("noc", "arbiters")
    num_repeats = get("noc", "num_repeats")
    if not isinstance(routing, list) or not routing or not all(isinstance(r, str) for r in routing):
        errs.append("noc.routing must be a non-empty list of strings")
    else:
        for r in routing:
            if not _routing_ok(r):
                errs.append(f"noc.routing entry {r!r} invalid (see config.toml comments for legal forms)")
    if not isinstance(arbiters, list) or not arbiters or not all(isinstance(a, str) for a in arbiters):
        errs.append("noc.arbiters must be a non-empty list of strings")
    else:
        for a in arbiters:
            if not _arbiter_ok(a):
                errs.append(f"noc.arbiters entry {a!r} invalid (see config.toml comments for legal forms)")
    if not isinstance(num_repeats, int) or num_repeats < 1:
        errs.append(f"num_repeats must be an integer >= 1, got {num_repeats!r}")

    if errs:
        raise ConfigError("invalid config:\n  - " + "\n  - ".join(errs))

    # --- derived values ---
    iter_phase = "prefill" if iteration == "prefill" else "decode"
    moe_comm = phases[iter_phase]["moe_comm"]
    if not run_name:
        run_name = f"{model_path.stem}_{iter_file}_{moe_comm}_bpp{bpp}"
    run_dir = RUNS / run_name
    graph_name = f"Wafer{num_nodes}"
    dag_name = f"wafer{num_nodes}_{iter_file}" + (f"_bpp{bpp}" if bpp else "") + ".dag"
    return {
        "run_name": run_name, "run_dir": run_dir,
        "skip_generation": skip_generation, "skip_mapper": skip_mapper,
        "model_path": model_path, "dtype": dtype, "bsz": bsz,
        "prefill_len": prefill_len, "decode_len": decode_len,
        "only_decode": only_decode, "only_prefill": only_prefill, "simplified_decode": simplified,
        "iteration": iteration, "iter_file": iter_file, "iter_phase": iter_phase,
        "grid": grid, "num_nodes": num_nodes, "phases": phases, "moe_comm": moe_comm,
        "graph_name": graph_name, "graph_path": run_dir / "mapper" / graph_name,
        "bpp": bpp, "mac_rate": mac_rate, "elem_rate": elem_rate,
        "dag_path": run_dir / "adapter" / dag_name,
        "routing": routing, "arbiters": arbiters, "num_repeats": num_repeats,
        "noc_in_dir": run_dir / "noc_sim" / "in",
        "results_dir": run_dir / "noc_sim" / "out",
        "system_json": run_dir / "wse_wg" / "in" / "system.json",
        "outdir": outdir if outdir else run_dir / "wse_wg" / "out",
    }


class StageError(Exception):
    pass


def _stream_cmd(cmd: list, cwd: Path, log: Path, tag: str) -> None:
    """Run cmd with stdout streamed to console and tee'd to log; fail on nonzero."""
    log.parent.mkdir(parents=True, exist_ok=True)
    with open(log, "w") as lf:
        proc = subprocess.Popen(cmd, cwd=cwd, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        for line in proc.stdout:
            print(line, end="")
            lf.write(line)
    if proc.wait() != 0:
        raise StageError(f"[{tag}] command failed (see {log}): {' '.join(str(c) for c in cmd)}")


def ensure_simulator_built(p: dict, force: bool = False) -> None:
    """Build the NoC simulator if missing or stale (sources newer than the exe)."""
    sim = NOC / "build" / "Release" / "simulator.exe"
    stale = force or not sim.is_file()
    if not stale:
        srcs = (list((NOC / "src").rglob("*.cpp")) + list((NOC / "include").rglob("*.h"))
                + [NOC / "CMakeLists.txt"])
        stale = max(f.stat().st_mtime for f in srcs) > sim.stat().st_mtime
    if not stale:
        return
    import shutil
    if shutil.which("cmake") is None:
        raise StageError("[noc] simulator not built and cmake not on PATH - "
                         "install CMake and a C++ compiler (see wrapper/README.md)")
    log = p["results_dir"] / "logs" / "build.log"
    print(f"[noc] building simulator (log: {log.relative_to(WRAPPER)})")
    if force or not (NOC / "build" / "CMakeCache.txt").is_file():
        _stream_cmd(["cmake", "-S", ".", "-B", "build"], cwd=NOC, log=log, tag="noc")
    _stream_cmd(["cmake", "--build", "build", "--config", "Release"], cwd=NOC, log=log, tag="noc")
    if not sim.is_file():
        raise StageError(f"[noc] build finished but {sim} not found (see {log})")
    print("[noc] build OK")


def write_system_json(p: dict) -> None:
    """Emit wrapper/generated/system.json from config values + fixed constants."""
    doc = {}
    for phase in ("prefill", "decode"):
        par = p["phases"][phase]
        doc[phase] = {
            "num_nodes": p["num_nodes"],
            "node_grid": p["grid"],
            "dp_attn": par["dp_attn"], "tp_attn": par["tp_attn"], "sp": par["sp"],
            "ep": p["num_nodes"],
            "moe_comm": par["moe_comm"],
            **FIXED_SYSTEM,
        }
    p["system_json"].parent.mkdir(parents=True, exist_ok=True)
    p["system_json"].write_text(json.dumps(doc, indent=2) + "\n")
    print(f"[generate] wrote {p['system_json'].relative_to(WRAPPER)}")


def _csv_counts(p: dict) -> tuple:
    """(nodes files, graph files) present for the run's iteration."""
    nf = len(list((p["outdir"] / "nodes" / p["iter_phase"]).glob(f"node_*/{p['iter_file']}.csv")))
    gf = len(list((p["outdir"] / "graph").glob(f"node_*/{p['iter_file']}.csv")))
    return nf, gf


def stage_generate(p: dict) -> None:
    write_system_json(p)
    if p["skip_generation"]:
        nf, gf = _csv_counts(p)
        if nf != p["num_nodes"] or gf != p["num_nodes"]:
            raise StageError(
                f"[generate] skip_generation=true but only {nf}+{gf} of {p['num_nodes']}+{p['num_nodes']} "
                f"'{p['iter_file']}.csv' files exist under {p['outdir']} - run once without skip_generation")
        print(f"[generate] SKIPPED (skip_generation=true): reusing {nf}+{gf} CSVs in {p['outdir']}")
        return

    if p["iter_phase"] == "prefill":
        tokens = p["bsz"] * p["prefill_len"]
        if tokens > 100_000:
            print(f"[generate] WARNING: prefill at bsz*prefill_len = {tokens:,} tokens is very heavy "
                  "(measured ~90 min/node at 2M tokens, 56 nodes, single-threaded; may exceed 16 GB RAM) - "
                  "consider a smaller bsz/prefill_len for a first run")

    cmd = [sys.executable, "-m", "src.generate_nodes",
           "--model_config", str(p["model_path"]),
           "--system_config", str(p["system_json"]),
           "--bsz", str(p["bsz"]),
           "--prefill_len", str(p["prefill_len"]),
           "--decode_len", str(p["decode_len"]),
           "--only_decode", str(p["only_decode"]),
           "--only_prefill", str(p["only_prefill"]),
           "--simplified_decode", str(p["simplified_decode"]),
           "--dtype", p["dtype"],
           "--outdir", str(p["outdir"])]
    log = p["results_dir"] / "logs" / "generation.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    print(f"[generate] running generate_nodes (log: {log.relative_to(WRAPPER)}; "
          f"live progress also in wse-workload-generator/logs/generate_nodes.log)")
    with open(log, "w") as lf:
        proc = subprocess.Popen(cmd, cwd=WSE, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        for line in proc.stdout:
            print(line, end="")
            lf.write(line)
    if proc.wait() != 0:
        raise StageError(f"[generate] generate_nodes failed (see {log})")
    nf, gf = _csv_counts(p)
    if nf != p["num_nodes"] or gf != p["num_nodes"]:
        raise StageError(f"[generate] expected {p['num_nodes']}+{p['num_nodes']} '{p['iter_file']}.csv' "
                         f"files, found {nf}+{gf} under {p['outdir']}")
    print(f"[generate] OK: {nf}+{gf} CSV files for iter '{p['iter_file']}'")


def stage_map(p: dict) -> None:
    graph_path = p["graph_path"]
    if p["skip_mapper"]:
        if not graph_path.is_file():
            raise StageError(f"[map] skip_mapper=true but {graph_path} does not exist - "
                             "run once without skip_mapper")
        print(f"[map] SKIPPED (skip_mapper=true): reusing {graph_path.relative_to(REPO)}")
        return
    tmp = graph_path.parent / (p["graph_name"] + ".tmp")
    graph_path.parent.mkdir(parents=True, exist_ok=True)
    cmd = [sys.executable, str(INTEGRATION / "topology_mapper.py"),
           "--system_config", str(p["system_json"]),
           "--section", p["iter_phase"],
           "--mode", "internode",
           "--out", str(tmp)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise StageError(f"[map] topology_mapper failed:\n{r.stdout}{r.stderr}")
    new = tmp.read_bytes()
    if graph_path.is_file() and graph_path.read_bytes() == new:
        tmp.unlink()
        print(f"[map] {p['graph_name']} already up to date (byte-identical)")
    else:
        graph_path.write_bytes(new)
        tmp.unlink()
        print(f"[map] wrote {graph_path.relative_to(REPO)} ({p['num_nodes']} nodes, grid {p['grid']})")


def stage_adapt(p: dict) -> None:
    cmd = [sys.executable, str(INTEGRATION / "node_schedule.py"),
           "--nodes_dir", str(p["outdir"] / "nodes" / p["iter_phase"]),
           "--graph_dir", str(p["outdir"] / "graph"),
           "--iter", p["iter_file"],
           "--bytes_per_packet", str(p["bpp"]),
           "--mac_rate", str(p["mac_rate"]),
           "--elem_rate", str(p["elem_rate"]),
           "--out", str(p["dag_path"])]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise StageError(f"[adapt] node_schedule failed:\n{r.stdout}\n{r.stderr[-1500:]}")
    for line in r.stdout.splitlines():      # forward the adapter's audit lines
        if line.startswith("["):
            print(f"[adapt] {line}")
    print(f"[adapt] OK: {p['dag_path'].relative_to(WRAPPER)}")


def stage_noc(p: dict) -> None:
    ensure_simulator_built(p, force=p.get("build_sim", False))
    sim = NOC / "build" / "Release" / "simulator.exe"
    cfg = NOC / "config.txt"
    backup = cfg.read_bytes()
    lines = [f"TraceProtocol {p['dag_path'].as_posix()}",
             f"Graph {p['graph_path'].as_posix()}",  # absolute: sim prefixes relative names with data/
             *p["routing"], *p["arbiters"],
             f"numRepeats {p['num_repeats']}",
             "NoOpGenerator"]
    p["noc_in_dir"].mkdir(parents=True, exist_ok=True)
    (p["noc_in_dir"] / "config.txt").write_text("\n".join(lines) + "\n")  # traceability copy
    p["results_dir"].mkdir(parents=True, exist_ok=True)
    log = p["results_dir"] / "logs" / "noc.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    n_runs = len(p["routing"]) * len(p["arbiters"]) * p["num_repeats"]
    print(f"[noc] running simulator ({n_runs} run(s); log: {log.relative_to(WRAPPER)})")
    try:
        cfg.write_text("\n".join(lines) + "\n")
        with open(log, "w") as lf:
            proc = subprocess.Popen([str(sim), "--results-dir", p["results_dir"].as_posix()],
                                    cwd=NOC, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            for line in proc.stdout:
                print(line, end="")
                lf.write(line)
        rc = proc.wait()
    finally:
        cfg.write_bytes(backup)
    if cfg.read_bytes() != backup:
        raise StageError("[noc] FATAL: config.txt restore check failed")
    if rc != 0:
        tail = "".join(open(log).readlines()[-10:])
        raise StageError(f"[noc] simulator exited with code {rc}; log tail:\n{tail}")
    print(f"[noc] OK: results in {p['results_dir'].relative_to(WRAPPER)}")


def _parse_dag(path):
    ops, deps = {}, {}
    for line in open(path):
        if line.startswith('#') or not line.strip():
            continue
        t = line.split()
        if t[0] == 'OP':
            ops[t[1]] = (t[2], int(t[3]) if t[2] == 'COMPUTE' else 0)
        elif t[0] == 'DEP':
            deps[t[1]] = t[2:]
    return ops, deps


def _parse_timing(path):
    rows = {}
    with open(path) as f:
        next(f)  # header
        for line in f:
            t = line.split()
            rows[t[0]] = (t[1], int(t[2]), int(t[3]), int(t[4]), int(t[5]))
    return rows


def _norm(s: str) -> str:
    return re.sub(r'[^a-z0-9]', '', s.lower())


def _combo_file(p: dict, kind: str, r_entry: str, a_entry: str, rep: int) -> Path:
    prefix = f"{kind}_TraceProtocol_{p['dag_path'].stem}_{p['graph_name']}_"
    # exact match on the normalized full name: routing names can be prefixes of
    # each other (DijkstraRouting vs DijkstraRoutingPropagate*), so substring
    # matching is ambiguous. norm(entry-with-args) == norm(sim getName()).
    want = _norm(prefix + r_entry + "_" + a_entry) + (f"repeat{rep}" if rep else "")
    hits = [f for f in p["results_dir"].glob(prefix + "*") if _norm(f.name) == want]
    if len(hits) != 1:
        raise StageError(f"[validate] {r_entry} + {a_entry} (repeat {rep}): "
                         f"expected 1 {kind} file, found {len(hits)}")
    return hits[0]


def _asap_bound(ops: dict, deps: dict) -> int:
    """Zero-latency longest path (iterative Kahn; recursion-limit safe)."""
    from collections import deque
    indeg = {u: len(deps.get(u, [])) for u in ops}
    succ = {}
    for u, preds in deps.items():
        for p in preds:
            succ.setdefault(p, []).append(u)
    q = deque(u for u in ops if indeg[u] == 0)
    end = {u: ops[u][1] for u in q}
    best = 0
    while q:
        u = q.popleft()
        best = max(best, end[u])
        for v in succ.get(u, []):
            end[v] = max(end.get(v, 0), end[u] + ops[v][1])
            indeg[v] -= 1
            if indeg[v] == 0:
                q.append(v)
    return best


def _validate_combo(p: dict, r_entry: str, a_entry: str, rep: int, ops: dict, deps: dict) -> dict:
    """All DAG-vs-trace checks for one combo; returns its statistics row."""
    name = f"{r_entry} + {a_entry}"
    if p["num_repeats"] > 1:
        name += f" [rep {rep}]"
    rows = _parse_timing(_combo_file(p, "trace_timing", r_entry, a_entry, rep))
    stats = dict(line.split() for line in open(_combo_file(p, "statistics", r_entry, a_entry, rep)))
    errs = []

    if set(rows) != set(ops):
        errs.append(f"op set mismatch: {len(ops)} in DAG vs {len(rows)} in trace")
    for uid, (ty, cyc) in ops.items():
        if uid not in rows:
            continue
        rty, _, _, fire, end = rows[uid]
        if rty != ty or fire < 0 or end < fire:
            errs.append(f"{uid}: bad row {rty} fire={fire} end={end}")
        if ty == 'COMPUTE' and end - fire != cyc:
            errs.append(f"{uid}: COMPUTE took {end - fire}, DAG says {cyc}")
        if ty == 'BARRIER' and end != fire:
            errs.append(f"{uid}: BARRIER took {end - fire}, must be 0")
    n_edges = 0
    for uid, preds in deps.items():
        fire = rows[uid][3]
        for pred in preds:
            n_edges += 1
            if fire < rows[pred][4]:
                errs.append(f"DEP violated: {uid} fired @{fire} before {pred} ended @{rows[pred][4]}")
    for uid in ops:
        if uid not in deps and rows[uid][3] != 0:
            errs.append(f"root {uid} fired at {rows[uid][3]}, expected 0")

    n_comm = sum(1 for ty, _ in ops.values() if ty == 'COMM')
    makespan = max(r[4] for r in rows.values()) + 1
    if int(stats['totalPackets']) != n_comm or int(stats['deliveredPackets']) != n_comm:
        errs.append(f"packets {stats['totalPackets']}/{stats['deliveredPackets']} != {n_comm} COMM ops")
    if int(stats['totalCycles']) != makespan:
        errs.append(f"totalCycles {stats['totalCycles']} != max(end)+1 = {makespan}")

    if errs:
        raise StageError(f"[validate] {name}: {len(errs)} check(s) failed:\n  - " +
                         "\n  - ".join(errs[:10]))
    return {"name": name, "makespan": makespan, "n_comm": n_comm, "n_edges": n_edges,
            "avgLat": float(stats['averageNetworkLatency']),
            "maxLat": int(stats['maxNetworkLatency']),
            "avgInj": float(stats['averageInjectionDelay']),
            "avgDefl": float(stats['averageDeflections']),
            "avgLoad": float(stats['averageChannelLoad']),
            "maxLoad": float(stats['maxChannelLoad']),
            "jain": float(stats['jainFairnessAveragePacketLatency'])}


def stage_validate(p: dict) -> None:
    ops, deps = _parse_dag(p["dag_path"])
    rows = []
    for r in p["routing"]:
        for a in p["arbiters"]:
            for rep in range(p["num_repeats"]):
                rows.append(_validate_combo(p, r, a, rep, ops, deps))
    bound = _asap_bound(ops, deps)
    w = max(len(r["name"]) for r in rows)
    print(f"=== VALIDATION SUMMARY: {p['run_name']} ===")
    print(f"DAG: {len(ops)} ops, {sum(len(v) for v in deps.values())} dependency edges; "
          f"zero-latency ASAP lower bound {bound:,} cycles")
    for r in rows:
        print(f"[ok ] {r['name']}")
    hdr = f"{'combo'.ljust(w)} | {'makespan':>10} | {'packets':>13} | {'avgLat':>6} | {'maxLat':>6} | {'avgInj':>6} | {'avgDefl':>7} | {'avgLoad':>9} | {'maxLoad':>9} | {'Jain':>5}"
    print(hdr + "\n" + "-" * len(hdr))
    for r in rows:
        print(f"{r['name'].ljust(w)} | {r['makespan']:>10,} | "
              f"{r['n_comm']:>6}/{r['n_comm']:<6} | {r['avgLat']:>6.2f} | {r['maxLat']:>6} | "
              f"{r['avgInj']:>6.2f} | {r['avgDefl']:>7.3f} | {r['avgLoad']:>9.2e} | "
              f"{r['maxLoad']:>9.2e} | {r['jain']:>5.3f}")
    overhead = max(r['makespan'] for r in rows) - bound
    print(f"[validate] all {len(rows)} combo(s) passed; network overhead on critical path: "
          f"{overhead:,} cycles ({100 * overhead / bound:.4f}% of bound)")


def print_plan(p: dict) -> None:
    combos = [(r, a) for r in p["routing"] for a in p["arbiters"]]
    stages = [("generate", p["skip_generation"]), ("map", p["skip_mapper"]),
              ("adapt", False), ("noc", False), ("validate", False)]
    print(f"=== RUN PLAN: {p['run_name']} ===")
    print("Stages:   " + " -> ".join(f"{n}{' [SKIP]' if s else ''}" for n, s in stages))
    print(f"Workload: {p['model_path'].name} ({p['dtype']}), bsz={p['bsz']}, "
          f"prefill_len={p['prefill_len']}, decode_len={p['decode_len']}, "
          f"only_decode={p['only_decode']}, only_prefill={p['only_prefill']}, "
          f"simplified_decode={p['simplified_decode']}")
    par = p["phases"]
    print(f"Parallel: grid {p['grid']} -> {p['num_nodes']} nodes; "
          f"prefill dp/tp/sp={par['prefill']['dp_attn']}/{par['prefill']['tp_attn']}/{par['prefill']['sp']} "
          f"moe_comm={par['prefill']['moe_comm']}; "
          f"decode {par['decode']['dp_attn']}/{par['decode']['tp_attn']}/{par['decode']['sp']} "
          f"moe_comm={par['decode']['moe_comm']}")
    print(f"Iteration: {p['iteration']} -> --iter {p['iter_file']} (phase: {p['iter_phase']})")
    print(f"Mapper:   {p['graph_path'].relative_to(WRAPPER)} (mode internode)")
    print(f"Adapter:  bpp={p['bpp']} mac_rate={p['mac_rate']} elem_rate={p['elem_rate']} "
          f"-> {p['dag_path'].relative_to(WRAPPER)}")
    print(f"system.json: {p['system_json'].relative_to(WRAPPER)}; outdir: {p['outdir'].relative_to(WRAPPER)}")
    print(f"NoC:      {len(p['routing'])} routing x {len(p['arbiters'])} arbiters x "
          f"{p['num_repeats']} repeat(s) = {len(combos) * p['num_repeats']} run(s):")
    for r, a in combos:
        print(f"          - {r} + {a}")
    print(f"Results:  {p['results_dir'].relative_to(WRAPPER)}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--config", default=str(WRAPPER / "config.toml"))
    ap.add_argument("--dry-run", action="store_true", help="validate and print the run plan only")
    ap.add_argument("--build-sim", action="store_true",
                    help="force a simulator rebuild (auto-builds anyway if exe missing/stale)")
    args = ap.parse_args()
    try:
        plan = load_and_validate(Path(args.config))
    except ConfigError as e:
        print(str(e), file=sys.stderr)
        return 2
    except FileNotFoundError:
        print(f"config file not found: {args.config}", file=sys.stderr)
        return 2
    plan["build_sim"] = args.build_sim
    print_plan(plan)
    if args.dry_run:
        print("\n[dry run] no stages executed")
        return 0
    stages = [("generate", stage_generate), ("map", stage_map),
              ("adapt", stage_adapt), ("noc", stage_noc), ("validate", stage_validate)]
    try:
        for name, fn in stages:
            if fn is None:
                print(f"[{name}] not implemented yet (later phase)")
                break
            fn(plan)
    except StageError as e:
        print(str(e), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
