#!/usr/bin/env python3
"""Wrapper: one config file -> full integration flow in one command.

Loads config.toml, validates every field, resolves all derived values, then
executes the stages: generate -> adapt -> optimize -> map -> noc -> validate.

[run].level selects the integration: "node_level" (default) or "core_level".
Every run creates/overwrites one folder per parameter tuple, split by level:

    wrapper/run/{model}_{iter}_{moe_comm}_bpp{B}/{level}/
    ├── wse_wg/in/system.json + wse_wg/out/{nodes/,graph/[,traces/], manifest}
    ├── adapter/*.dag                     (TraceProtocol line gets this absolute path)
    ├── map_opt/mapping.json              (optimized node/core placement)
    ├── mapper/Wafer{N} | Cores{N*36}     (Graph line gets this absolute path)
    ├── noc_sim/in/config.txt + noc_sim/out/{statistics_*,trace_timing_*,
    │                                        trace_validation_*,logs/}
    └── wrapper.log                       (append-only live console transcript)

core_level runs WG stage 2 (generate_traces) inside the generate stage and uses
the integration/core_level/ tools; node_level behavior is unchanged.

Fixed by design (not configurable): pp=1, core_grid=[6,6], dp_ffn=1, tp_ffn=1,
ep=num_nodes, n_redundant_shared_exp=4, expert_workload_model=empirical_mmlu,
spec_dec=0, nodes=all, layers=all, log=info, protocol=TraceProtocol,
generator=NoOpGenerator, mapper mode=internode.
"""
import argparse
from contextlib import contextmanager
from datetime import datetime
import hashlib
import json
import math
import re
import shutil
import subprocess
import sys
import tomllib
import traceback
from pathlib import Path

WRAPPER = Path(__file__).resolve().parent
REPO = WRAPPER.parent
WSE = REPO / "wse-workload-generator"
NOC = REPO / "noc-simulator"
INTEGRATION = REPO / "integration" / "node_level"
INTEGRATION_CORE = REPO / "integration" / "core_level"

RUNS = WRAPPER / "run"  # one folder per parameter tuple (see module docstring)
LEVELS = ("node_level", "core_level")

DTYPES = {"fp16", "fp8"}
MOE_COMMS = {"alltoall", "multicast", "allgather"}
ITER_RE = re.compile(r"^(prefill|decode_first|decode_last|decode(\d+))$")
ESWN_RE = re.compile(r"^(?=.{4}$)(?=.*E)(?=.*S)(?=.*W)(?=.*N)[ESWN]{4}$")
TRACE_LAYER_RE = re.compile(r"^[A-Za-z0-9_-]+(?:,[A-Za-z0-9_-]+)*$")

# fixed system.json fields (see header); ep = num_nodes is derived
FIXED_SYSTEM = {"core_grid": [6, 6], "dp_ffn": 1, "tp_ffn": 1, "pp": 1,
                "n_redundant_shared_exp": 4, "expert_workload_model": "empirical_mmlu"}
CORES_PER_NODE = FIXED_SYSTEM["core_grid"][0] * FIXED_SYSTEM["core_grid"][1]  # 36
GENERATION_MANIFEST = ".wrapper_generation_manifest.json"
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
    skip_mapping = bool(get("run", "skip_mapping", required=False, default=False))
    level = get("run", "level", required=False, default="node_level")
    if level not in LEVELS:
        errs.append(f"run.level {level!r}: must be one of {list(LEVELS)}")
    run_name = get("run", "name", required=False)
    if run_name is not None and (
            not isinstance(run_name, str) or run_name in (".", "..") or
            any(separator in run_name for separator in ("/", "\\"))):
        errs.append("run.name must be a single folder name, not a path")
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

    # --- core_level guards (WG stage-2 envelope; CORE_INTEGRATION_PLAN section 12) ---
    if level == "core_level":
        if iteration == "prefill":
            errs.append("core_level: iteration must be decode_first | decode_last | decode<N> "
                        "(WG stage 2 hardcodes nodes/decode/ input paths and asserts seqlen_q == 1)")
        if model_path is not None and model_path.stem != "deepseekv3":
            errs.append("core_level: model_config must be deepseekv3 "
                        "(llama3 core-level tracing is broken - MHALayer)")
        if phases.get("decode", {}).get("moe_comm") == "allgather":
            errs.append("core_level: parallelism.decode.moe_comm must be alltoall or multicast "
                        "(core-level AllGather raises NotImplementedError)")

    # --- adapter ---
    bpp = get("adapter", "bytes_per_packet")
    mac_rate = get("adapter", "mac_rate")
    elem_rate = get("adapter", "elem_rate")
    if not isinstance(bpp, int) or bpp < 0:
        errs.append(f"bytes_per_packet must be an integer >= 0, got {bpp!r}")
    for key, val in (("mac_rate", mac_rate), ("elem_rate", elem_rate)):
        if not isinstance(val, int) or val < 1:
            errs.append(f"{key} must be a positive integer, got {val!r}")

    # --- core_level adapter rates (per-CORE placeholder model; the [adapter]
    #     mac_rate/elem_rate pair rates a whole WSE node and stays node_level-only) ---
    core_gemm_rate = get("core_level", "gemm_rate", required=False, default=1024)
    core_elem_rate = get("core_level", "elem_rate", required=False, default=64)
    core_trace_layers = get("core_level", "trace_layers", required=False, default="decode10")
    core_max_trace_gib = get("core_level", "max_trace_gib", required=False, default=1.0)
    for key, val in (("core_level.gemm_rate", core_gemm_rate),
                     ("core_level.elem_rate", core_elem_rate)):
        if isinstance(val, bool) or not isinstance(val, int) or val < 1:
            errs.append(f"{key} must be a positive integer, got {val!r}")
    if (not isinstance(core_trace_layers, str) or
            not TRACE_LAYER_RE.fullmatch(core_trace_layers) or
            ("all" in core_trace_layers.split(",") and core_trace_layers != "all")):
        errs.append("core_level.trace_layers must be 'all' or a comma-separated layer-prefix "
                    f"list such as 'decode10' or 'decode10,decode11', got {core_trace_layers!r}")
    if (isinstance(core_max_trace_gib, bool) or
            not isinstance(core_max_trace_gib, (int, float)) or
            not math.isfinite(core_max_trace_gib) or core_max_trace_gib <= 0):
        errs.append(f"core_level.max_trace_gib must be a positive number, got "
                    f"{core_max_trace_gib!r}")

    # --- mapping optimization (all keys optional; defaults mirror mapping_optimizer.py) ---
    if "mapping" in cfg:
        errs.append("[mapping] was renamed to [mapping_opt]; update the config section name")
    mapping_enabled = get("mapping_opt", "enabled", required=False, default=True)
    mapping = {
        "beam": get("mapping_opt", "beam", required=False, default=32),
        "top_k": get("mapping_opt", "top_k", required=False, default=4),
        "sa_iters": get("mapping_opt", "sa_iters", required=False, default=120000),
        "compact_factor": get("mapping_opt", "compact_factor", required=False, default=1.20),
        "se_weight": get("mapping_opt", "se_weight", required=False, default=1.0),
        "seed": get("mapping_opt", "seed", required=False, default=42),
    }
    if not isinstance(mapping_enabled, bool):
        errs.append(f"mapping_opt.enabled must be true or false, got {mapping_enabled!r}")
    for key in ("beam", "top_k", "sa_iters", "seed"):
        v = mapping[key]
        if isinstance(v, bool) or not isinstance(v, int) or v < 1:
            errs.append(f"mapping_opt.{key} must be a positive integer, got {v!r}")
    for key in ("compact_factor", "se_weight"):
        v = mapping[key]
        if (isinstance(v, bool) or not isinstance(v, (int, float)) or
                not math.isfinite(v) or v <= 0):
            errs.append(f"mapping_opt.{key} must be a positive number, got {v!r}")
    mapping["core_rounds"] = get("mapping_opt", "core_rounds", required=False, default=10)
    mapping["core_swaps_per_node"] = get("mapping_opt", "core_swaps_per_node", required=False,
                                         default=1000)
    for key, minimum in (("core_rounds", 0), ("core_swaps_per_node", 1)):
        v = mapping[key]
        if type(v) is not int or v < minimum:
            errs.append(f"mapping_opt.{key} must be an integer >= {minimum}, got {v!r}")
    traffic_mode = get("mapping_opt", "traffic_mode", required=False, default="packet_weighted")
    if traffic_mode not in ("packet_weighted", "equal_workload"):
        errs.append("mapping_opt.traffic_mode must be packet_weighted or equal_workload")
    profiles = get("mapping_opt", "profiles", required=False, default=[])
    mapping_profiles = []
    if not isinstance(profiles, list):
        errs.append("mapping_opt.profiles must be an array of {dag, system_config, section}")
    else:
        for profile in profiles:
            if (not isinstance(profile, dict) or set(profile) != {"dag", "system_config", "section"}
                    or not all(isinstance(v, str) and v for v in profile.values())
                    or profile["section"] not in ("decode", "prefill")):
                errs.append("each mapping profile requires dag, system_config and section=decode|prefill")
            else:
                mapping_profiles.append({**profile,
                    "dag": (WRAPPER / profile["dag"]).resolve(),
                    "system_config": (WRAPPER / profile["system_config"]).resolve()})
    if level == "core_level" and mapping["se_weight"] != 1.0:
        errs.append("core mapping minimizes actual packet distance: mapping_opt.se_weight must be 1.0")
    if level == "node_level" and (mapping_profiles or traffic_mode != "packet_weighted"):
        errs.append("mapping_opt.profiles and equal_workload are supported only at core level")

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
    level_dir = run_dir / level
    # Generation replaces nodes/ and graph/ under outdir.  An override must
    # never redirect those writes into another wrapper run or granularity.
    # Resolve aliases as well, so '..' and symlinks cannot bypass isolation.
    runs_root = RUNS.resolve()
    owned_level = run_dir.resolve() / level
    if run_dir.resolve() != runs_root / run_name or level_dir.resolve() != owned_level:
        raise ConfigError(f"run/level folder must not alias another directory: {level_dir}")
    generation_dir = (outdir if outdir else level_dir / "wse_wg" / "out").resolve()
    if (generation_dir == runs_root or generation_dir in runs_root.parents or
            (generation_dir.is_relative_to(runs_root) and
             (generation_dir == owned_level or
              not generation_dir.is_relative_to(owned_level)))):
        raise ConfigError(
            f"run.outdir must stay inside the selected {level} folder ({level_dir}), "
            "or use a separate external directory; refusing cross-run/level writes")
    num_units = num_nodes * CORES_PER_NODE
    if level == "node_level":
        graph_name = f"Wafer{num_nodes}"
        dag_name = f"wafer{num_nodes}_{iter_file}" + (f"_bpp{bpp}" if bpp else "") + ".dag"
    else:
        graph_name = f"Cores{num_units}"
        dag_name = f"cores{num_units}_{iter_file}" + (f"_bpp{bpp}" if bpp else "") + ".dag"
    return {
        "level": level, "run_name": run_name, "run_dir": run_dir, "level_dir": level_dir,
        "skip_generation": skip_generation, "skip_mapper": skip_mapper,
        "skip_mapping": skip_mapping,
        "mapping_enabled": mapping_enabled, "mapping_params": mapping,
        "mapping_profiles": mapping_profiles, "mapping_traffic_mode": traffic_mode,
        "mapping_path": level_dir / "map_opt" / "mapping.json",
        "model_path": model_path, "dtype": dtype, "bsz": bsz,
        "prefill_len": prefill_len, "decode_len": decode_len,
        "only_decode": only_decode, "only_prefill": only_prefill, "simplified_decode": simplified,
        "iteration": iteration, "iter_file": iter_file, "iter_phase": iter_phase,
        "grid": grid, "num_nodes": num_nodes, "num_units": num_units,
        "phases": phases, "moe_comm": moe_comm,
        "graph_name": graph_name, "graph_path": level_dir / "mapper" / graph_name,
        "bpp": bpp, "mac_rate": mac_rate, "elem_rate": elem_rate,
        "core_gemm_rate": core_gemm_rate, "core_elem_rate": core_elem_rate,
        "core_trace_layers": core_trace_layers,
        "core_max_trace_gib": float(core_max_trace_gib),
        "dag_path": level_dir / "adapter" / dag_name,
        "routing": routing, "arbiters": arbiters, "num_repeats": num_repeats,
        "noc_in_dir": level_dir / "noc_sim" / "in",
        "results_dir": level_dir / "noc_sim" / "out",
        "system_json": level_dir / "wse_wg" / "in" / "system.json",
        "outdir": outdir if outdir else level_dir / "wse_wg" / "out",
    }


class StageError(Exception):
    pass


def _clear_run_artifact(path: Path, level_dir: Path) -> bool:
    """Remove one wrapper-owned stage artifact without following symlinks."""
    try:
        path.relative_to(level_dir)
    except ValueError as exc:
        raise StageError(f"[prepare] refusing to clear path outside {level_dir}: {path}") from exc

    if path.is_symlink() or path.is_file():
        path.unlink()
        return True
    if path.is_dir():
        shutil.rmtree(path)
        return True
    return False


def _clear_noc_artifacts(p: dict) -> bool:
    """Clear NoC outputs, retaining generation evidence only when it is reused.

    The historical layout stores generation.log and the core Stage-2 traces.log
    below noc_sim/out/logs even though they certify wse_wg/out.  Preserve those
    two files for skip_generation; core trace validation requires traces.log.
    Everything actually produced by the NoC stage is invalidated.
    """
    level_dir = p["level_dir"]
    noc_root = level_dir / "noc_sim"
    if not p["skip_generation"]:
        return _clear_run_artifact(noc_root, level_dir)

    if noc_root.is_symlink() or noc_root.is_file():
        return _clear_run_artifact(noc_root, level_dir)
    if not noc_root.is_dir():
        return False

    changed = False
    for child in noc_root.iterdir():
        if child.name != "out":
            changed = _clear_run_artifact(child, level_dir) or changed

    out = noc_root / "out"
    if out.is_symlink() or out.is_file():
        return _clear_run_artifact(out, level_dir) or changed
    if not out.is_dir():
        return changed

    for child in out.iterdir():
        if child.name != "logs" or child.is_symlink() or not child.is_dir():
            changed = _clear_run_artifact(child, level_dir) or changed
            continue
        for log in child.iterdir():
            if log.name not in ("generation.log", "traces.log"):
                changed = _clear_run_artifact(log, level_dir) or changed
    return changed


def prepare_run_artifacts(p: dict) -> None:
    """Invalidate artifacts that the coming invocation is expected to replace.

    This runs before any stage, so a failure in an upstream stage cannot leave
    an older DAG or simulator result looking like output from the new session.
    Explicit skip flags retain the corresponding reusable inputs.  The
    append-only wrapper.log is deliberately outside every cleared stage root.
    """
    level_dir = p["level_dir"]
    targets = {
        "adapter": level_dir / "adapter",       # adapt always runs
    }
    if not p["skip_generation"]:
        targets["wse_wg"] = level_dir / "wse_wg"
    if not p["mapping_enabled"] or not p["skip_mapping"]:
        targets["map_opt"] = level_dir / "map_opt"
    if not p["skip_mapper"]:
        targets["mapper"] = level_dir / "mapper"

    cleared = [name for name, path in targets.items()
               if _clear_run_artifact(path, level_dir)]
    if _clear_noc_artifacts(p):
        cleared.append("noc_sim")
    if cleared:
        print(f"[prepare] cleared previous {p['level']} artifacts: " +
              ", ".join(sorted(cleared)))
    else:
        print(f"[prepare] no previous {p['level']} stage artifacts to clear")


class _Tee:
    """Mirror text to the original console stream and a durable run log."""

    def __init__(self, console, log):
        self.console = console
        self.log = log

    def write(self, text):
        self.console.write(text)
        self.log.write(text)
        # A line-buffered file normally flushes on newlines; flushing every
        # write also preserves partial progress/status lines on abrupt exits.
        self.console.flush()
        self.log.flush()
        return len(text)

    def flush(self):
        self.console.flush()
        self.log.flush()

    def __getattr__(self, name):
        # Preserve stream properties used by libraries (encoding, isatty,
        # fileno, etc.) while stdout/stderr are wrapped.
        return getattr(self.console, name)


@contextmanager
def _tee_console(log_path: Path):
    """Mirror this process's stdout/stderr to an append-only per-run log."""
    log_path.parent.mkdir(parents=True, exist_ok=True)
    original_stdout, original_stderr = sys.stdout, sys.stderr
    with open(log_path, "a", encoding="utf-8", buffering=1) as log:
        sys.stdout = _Tee(original_stdout, log)
        sys.stderr = _Tee(original_stderr, log)
        try:
            yield
        finally:
            # Restore first so interpreter shutdown cannot try to use a closed
            # log file through sys.stdout/sys.stderr.
            sys.stdout = original_stdout
            sys.stderr = original_stderr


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


def _simulator_candidates(noc_dir: Path = NOC, platform: str | None = None) -> tuple[Path, ...]:
    """Return CMake simulator locations in platform-preferred order."""
    platform = sys.platform if platform is None else platform
    build = noc_dir / "build"
    if platform == "win32":
        # Visual Studio/multi-config first, then Ninja/single-config.
        return (build / "Release" / "simulator.exe", build / "simulator.exe")
    # Unix single-config first; also support a multi-config generator.
    return (build / "simulator", build / "Release" / "simulator")


def _find_simulator_executable(noc_dir: Path = NOC,
                               platform: str | None = None) -> Path | None:
    """Find the simulator produced by the active platform's CMake generator."""
    return next((path for path in _simulator_candidates(noc_dir, platform)
                 if path.is_file()), None)


def ensure_simulator_built(p: dict, force: bool = False) -> Path:
    """Return a simulator executable, building it when missing or stale."""
    sim = _find_simulator_executable(NOC)
    stale = force or sim is None
    if not stale:
        srcs = (list((NOC / "src").rglob("*.cpp")) + list((NOC / "include").rglob("*.h"))
                + [NOC / "CMakeLists.txt"])
        stale = max(f.stat().st_mtime for f in srcs) > sim.stat().st_mtime
    if not stale:
        return sim
    if shutil.which("cmake") is None:
        raise StageError("[noc] simulator not built and cmake not on PATH - "
                         "install CMake and a C++ compiler (see wrapper/README.md)")
    log = p["results_dir"] / "logs" / "build.log"
    print(f"[noc] building simulator (log: {log.relative_to(WRAPPER)})")
    if force or not (NOC / "build" / "CMakeCache.txt").is_file():
        _stream_cmd(["cmake", "-S", ".", "-B", "build"], cwd=NOC, log=log, tag="noc")
    _stream_cmd(["cmake", "--build", "build", "--config", "Release"], cwd=NOC, log=log, tag="noc")
    sim = _find_simulator_executable(NOC)
    if sim is None:
        expected = ", ".join(str(path) for path in _simulator_candidates(NOC))
        raise StageError(f"[noc] build finished but simulator not found; expected one of: "
                         f"{expected} (see {log})")
    print("[noc] build OK")
    return sim


def _system_document(p: dict) -> dict:
    """Return the exact system configuration consumed by both WG stages."""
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
    return doc


def write_system_json(p: dict) -> None:
    """Emit the run-owned system.json from config values + fixed constants."""
    p["system_json"].parent.mkdir(parents=True, exist_ok=True)
    p["system_json"].write_text(json.dumps(_system_document(p), indent=2) + "\n")
    print(f"[generate] wrote {p['system_json'].relative_to(WRAPPER)}")


def _sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as fh:
        for block in iter(lambda: fh.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def _python_source_digest(*roots: Path) -> str:
    """Fingerprint runtime Python sources, excluding tests and generated files."""
    files = []
    for root in roots:
        if root.is_file():
            files.append(root)
        else:
            files.extend(path for path in root.rglob("*.py")
                         if "tests" not in path.relative_to(root).parts
                         and "__pycache__" not in path.relative_to(root).parts)
    digest = hashlib.sha256()
    for path in sorted(set(files)):
        relative = path.relative_to(WSE).as_posix()
        digest.update(relative.encode("utf-8") + b"\0")
        digest.update(path.read_bytes())
        digest.update(b"\0")
    return digest.hexdigest()


def _generation_manifest_document(p: dict) -> dict:
    """Describe all inputs that affect the reusable WSE artifact tree."""
    src = WSE / "src"
    manifest = {
        "schema_version": 1,
        "stage1": {
            "generator": "src.generate_nodes",
            "source_sha256": _python_source_digest(src / "generate_nodes.py",
                                                     src / "node_level"),
            "model_config": {
                "file": p["model_path"].name,
                "sha256": _sha256_file(p["model_path"]),
            },
            "system": _system_document(p),
            "arguments": {
                "bsz": p["bsz"],
                "prefill_len": p["prefill_len"],
                "decode_len": p["decode_len"],
                "only_decode": p["only_decode"],
                "only_prefill": p["only_prefill"],
                "simplified_decode": p["simplified_decode"],
                "dtype": p["dtype"],
                "spec_dec": 0,
                "nodes": "all",
                "layers": "all",
                "log": "info",
            },
        },
        "stage2": None,
    }
    if p["level"] == "core_level":
        tiling = WSE / "configs" / "tiling.json"
        manifest["stage2"] = {
            "generator": "src.generate_traces",
            "source_sha256": _python_source_digest(src / "generate_traces.py",
                                                     src / "core_level"),
            "tiling_config_sha256": _sha256_file(tiling),
            "arguments": {
                "iteration": p["iter_file"],
                "layers": p["core_trace_layers"],
                "dtype": p["dtype"],
                "log": "info",
            },
        }
    return manifest


def _generation_manifest_path(p: dict) -> Path:
    return p["outdir"] / GENERATION_MANIFEST


def _manifest_differences(expected, actual, prefix="") -> list[str]:
    """Return concise leaf-level differences between two JSON values."""
    if isinstance(expected, dict) and isinstance(actual, dict):
        differences = []
        for key in sorted(expected.keys() | actual.keys()):
            name = f"{prefix}.{key}" if prefix else key
            if key not in expected:
                differences.append(f"{name}: unexpected value {actual[key]!r}")
            elif key not in actual:
                differences.append(f"{name}: missing (expected {expected[key]!r})")
            else:
                differences.extend(_manifest_differences(expected[key], actual[key], name))
        return differences
    if expected != actual:
        return [f"{prefix}: expected {expected!r}, found {actual!r}"]
    return []


def _validate_generation_manifest(p: dict) -> None:
    """Fail unless existing WG artifacts were generated from the same inputs."""
    path = _generation_manifest_path(p)
    if not path.is_file():
        raise StageError(
            f"[generate] skip_generation=true but provenance manifest {path} is missing. "
            "The existing artifacts cannot be verified; run once with skip_generation=false")
    try:
        actual = json.loads(path.read_text())
    except (OSError, json.JSONDecodeError) as exc:
        raise StageError(
            f"[generate] skip_generation=true but provenance manifest {path} is invalid: {exc}. "
            "Run once with skip_generation=false") from exc
    differences = _manifest_differences(_generation_manifest_document(p), actual, "manifest")
    if differences:
        details = "\n  - ".join(differences[:10])
        extra = (f"\n  - ... and {len(differences) - 10} more" if len(differences) > 10 else "")
        raise StageError(
            f"[generate] skip_generation=true but artifacts in {p['outdir']} were generated "
            f"from different inputs:\n  - {details}{extra}\n"
            "Run once with skip_generation=false, or use a matching outdir/run.name")


def _write_generation_manifest(p: dict) -> Path:
    """Atomically certify a fully successful generation run."""
    path = _generation_manifest_path(p)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".tmp")
    tmp.write_text(json.dumps(_generation_manifest_document(p), indent=2, sort_keys=True) + "\n")
    tmp.replace(path)
    return path


def _csv_counts(p: dict) -> tuple:
    """(nodes files, graph files) present for the run's iteration."""
    nf = len(list((p["outdir"] / "nodes" / p["iter_phase"]).glob(f"node_*/{p['iter_file']}.csv")))
    gf = len(list((p["outdir"] / "graph").glob(f"node_*/{p['iter_file']}.csv")))
    return nf, gf


def _validate_core_trace_outputs(p: dict) -> int:
    """Validate a complete, clean core-level stage-2 export.

    Returns the number of core trace files.  A successful generator exit is
    not sufficient: every WSE node must contain exactly one file for every
    configured local core, and the stage-2 log must contain no tensor-lifetime
    canaries.  Missing logs are rejected because an old/copied trace tree
    cannot otherwise be certified as clean.
    """
    tdir = p["outdir"] / "traces" / "decode"
    problems = []
    expected_cores = set(range(CORES_PER_NODE))

    for node in range(p["num_nodes"]):
        idir = tdir / f"node_{node}" / p["iter_file"]
        if not idir.is_dir():
            problems.append(f"node {node}: missing directory {idir}")
            continue

        found = set()
        bad_names = []
        for path in idir.glob("core_*.csv"):
            m = re.fullmatch(r"core_(\d+)\.csv", path.name)
            if m:
                found.add(int(m.group(1)))
            else:
                bad_names.append(path.name)
        missing = sorted(expected_cores - found)
        extra = sorted(found - expected_cores)
        if missing or extra or bad_names:
            detail = []
            if missing:
                detail.append(f"missing core ids {missing}")
            if extra:
                detail.append(f"unexpected core ids {extra}")
            if bad_names:
                detail.append(f"malformed files {sorted(bad_names)}")
            problems.append(f"node {node}: " + ", ".join(detail))

    actual_node_ids = set()
    for path in tdir.glob("node_*"):
        if not path.is_dir():
            continue
        m = re.fullmatch(r"node_(\d+)", path.name)
        if m:
            actual_node_ids.add(int(m.group(1)))
    extra_nodes = sorted(actual_node_ids - set(range(p["num_nodes"])))
    if extra_nodes:
        problems.append(f"unexpected node ids {extra_nodes}")

    log = p["results_dir"] / "logs" / "traces.log"
    if not log.is_file():
        problems.append(f"missing stage-2 log {log}")
    else:
        canaries = []
        with open(log, encoding="utf-8", errors="replace") as fh:
            for lineno, line in enumerate(fh, 1):
                if "CANARY:" in line:
                    canaries.append((lineno, line.strip()))
        if canaries:
            sample = "; ".join(f"line {n}: {line}" for n, line in canaries[:3])
            problems.append(f"{len(canaries)} tensor-lifetime CANARY warning(s) in {log}: {sample}")

    if problems:
        raise StageError("[generate] invalid core trace output:\n  - " +
                         "\n  - ".join(problems[:10]))
    return p["num_nodes"] * CORES_PER_NODE


def _core_trace_size_bytes(p: dict) -> int:
    """Return the size of the selected complete core-trace input tree."""
    root = p["outdir"] / "traces" / "decode"
    return sum(path.stat().st_size for path in root.glob(
        f"node_*/{p['iter_file']}/core_*.csv"))


def _enforce_core_trace_size(p: dict) -> int:
    """Require an explicit opt-in before unusually large core-level runs.

    Returns total input bytes.  This is intentionally based on the generated
    files rather than a batch-size heuristic: instruction volume varies widely
    by layer and communication pattern, and the old heuristic underpredicted a
    real bsz=8 full-iteration trace tree by more than two orders of magnitude.
    """
    total = _core_trace_size_bytes(p)
    limit = int(p["core_max_trace_gib"] * 1024 ** 3)
    if total > limit:
        scale_detail = (
            "the bpp=0 adapter streams with bounded memory, but its large DAG "
            "and TraceProtocol's in-memory graph may still exceed machine resources"
            if p.get("bpp", 0) == 0 else
            "packetized adaptation still materializes the parsed traces and DAG")
        raise StageError(
            f"[scale] core trace input is {total / 1024 ** 3:,.2f} GiB, exceeding "
            f"core_level.max_trace_gib={p['core_max_trace_gib']:g}. "
            f"{scale_detail}; select fewer core_level.trace_layers (for example "
            "'decode10') or explicitly raise the cap only for a measured long run")
    return total


def _run_stage2_traces(p: dict) -> None:
    """core_level: WG stage 2 (generate_traces) - per-core instruction traces."""
    (WSE / "logs" / "core_level").mkdir(parents=True, exist_ok=True)  # stage 2 crashes without it
    cmd = [sys.executable, "-m", "src.generate_traces",
           "--system_config", str(p["system_json"]),
           "--layers", p["core_trace_layers"],
           "--iter", p["iter_file"],
           "--dtype", p["dtype"],
           "--trace_storage", "stream",
           "--log", "info",
           "--outdir", str(p["outdir"])]
    log = p["results_dir"] / "logs" / "traces.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    print(f"[generate] running generate_traces --layers {p['core_trace_layers']} "
          f"(log: {log.relative_to(WRAPPER)})")
    with open(log, "w") as lf:  # log only - stage 2 prints one line per graph node
        proc = subprocess.Popen(cmd, cwd=WSE, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        for line in proc.stdout:
            lf.write(line)
    if proc.wait() != 0:
        raise StageError(f"[generate] generate_traces failed (see {log})")
    nt = _validate_core_trace_outputs(p)
    trace_bytes = _core_trace_size_bytes(p)
    print(f"[generate] OK: {nt} core traces for {p['num_nodes']} nodes "
          f"(iter '{p['iter_file']}', {trace_bytes / 1024 ** 2:,.1f} MiB)")


def stage_generate(p: dict) -> None:
    write_system_json(p)
    if p["skip_generation"]:
        _validate_generation_manifest(p)
        nf, gf = _csv_counts(p)
        if nf != p["num_nodes"] or gf != p["num_nodes"]:
            raise StageError(
                f"[generate] skip_generation=true but only {nf}+{gf} of {p['num_nodes']}+{p['num_nodes']} "
                f"'{p['iter_file']}.csv' files exist under {p['outdir']} - run once without skip_generation")
        msg = f"[generate] SKIPPED (skip_generation=true): reusing {nf}+{gf} CSVs"
        if p["level"] == "core_level":
            nt = _validate_core_trace_outputs(p)
            trace_bytes = _enforce_core_trace_size(p)
            msg += f" + {nt} core traces ({trace_bytes / 1024 ** 2:,.1f} MiB)"
        print(msg + f" in {p['outdir']}")
        return

    # A manifest certifies a complete two-stage run. Invalidate any old one
    # before generate_nodes starts wiping/replacing its artifact directories.
    manifest_path = _generation_manifest_path(p)
    manifest_path.unlink(missing_ok=True)
    manifest_path.with_name(manifest_path.name + ".tmp").unlink(missing_ok=True)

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
           "--spec_dec", "0",
           "--nodes", "all",
           "--layers", "all",
           "--log", "info",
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
    if p["level"] == "core_level":
        _run_stage2_traces(p)
    manifest_path = _write_generation_manifest(p)
    print(f"[generate] wrote provenance manifest {manifest_path}")
    # The size cap protects the materializing adapter; it does not determine
    # whether generation itself completed successfully.  Certify valid output
    # first so it remains safely reusable if this downstream preflight fails.
    if p["level"] == "core_level":
        _enforce_core_trace_size(p)


def stage_map(p: dict) -> None:
    graph_path = p["graph_path"]
    if p["skip_mapper"]:
        if not graph_path.is_file():
            raise StageError(f"[map] skip_mapper=true but {graph_path} does not exist - "
                             "run once without skip_mapper")
        if p["level"] == "core_level":
            cmd = [sys.executable, str(INTEGRATION_CORE / "topology_mapper.py"),
                   "--system_config", str(p["system_json"]), "--section", p["iter_phase"],
                   "--out", str(graph_path), "--check_reuse"]
            if p["mapping_enabled"]:
                cmd += ["--mapping", str(p["mapping_path"])]
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode:
                raise StageError(f"[map] core graph reuse rejected:\n{r.stdout}{r.stderr}")
        print(f"[map] SKIPPED (skip_mapper=true): reusing {graph_path.relative_to(REPO)}")
        return
    tmp = graph_path.parent / (p["graph_name"] + ".tmp")
    graph_path.parent.mkdir(parents=True, exist_ok=True)
    if p["mapping_enabled"] and not p["mapping_path"].is_file():
        raise StageError(f"[map] mapping_opt.enabled=true but {p['mapping_path']} is missing - "
                         "the optimize stage must run first")
    if p["level"] == "node_level":
        cmd = [sys.executable, str(INTEGRATION / "topology_mapper.py"),
               "--system_config", str(p["system_json"]),
               "--section", p["iter_phase"],
               "--mode", "internode",
               "--out", str(tmp)]
    else:
        cmd = [sys.executable, str(INTEGRATION_CORE / "topology_mapper.py"),
               "--system_config", str(p["system_json"]),
               "--section", p["iter_phase"],
               "--out", str(tmp)]
        cmd += ["--manifest_path", str(tmp) + ".mapping_manifest.json"]
    if p["mapping_enabled"]:
        cmd += ["--mapping", str(p["mapping_path"])]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise StageError(f"[map] topology_mapper failed:\n{r.stdout}{r.stderr}")
    new = tmp.read_bytes()
    if graph_path.is_file() and graph_path.read_bytes() == new:
        tmp.unlink()
        print(f"[map] {p['graph_name']} already up to date (byte-identical)")
    else:
        if p["level"] == "core_level":
            tmp.replace(graph_path)
        else:
            graph_path.write_bytes(new)
            tmp.unlink()
        size = (f"{p.get('num_units', p['num_nodes'])} core/bank units"
                if p["level"] == "core_level" else f"{p['num_nodes']} nodes")
        print(f"[map] wrote {graph_path.relative_to(REPO)} ({size}, node grid {p['grid']})")
    if p["level"] == "core_level":
        Path(str(tmp) + ".mapping_manifest.json").replace(
            Path(str(graph_path) + ".mapping_manifest.json"))


def stage_adapt(p: dict) -> None:
    if p["level"] == "node_level":
        cmd = [sys.executable, str(INTEGRATION / "node_schedule.py"),
               "--nodes_dir", str(p["outdir"] / "nodes" / p["iter_phase"]),
               "--graph_dir", str(p["outdir"] / "graph"),
               "--iter", p["iter_file"],
               "--bytes_per_packet", str(p["bpp"]),
               "--mac_rate", str(p["mac_rate"]),
               "--elem_rate", str(p["elem_rate"]),
               "--out", str(p["dag_path"])]
    else:
        cmd = [sys.executable, str(INTEGRATION_CORE / "trace_schedule.py"),
               "--traces_dir", str(p["outdir"] / "traces" / "decode"),
               "--iter", p["iter_file"],
               "--system_config", str(p["system_json"]),
               "--bytes_per_packet", str(p["bpp"]),
               "--gemm_rate", str(p["core_gemm_rate"]),
               "--elem_rate", str(p["core_elem_rate"]),
               "--max_trace_gib", str(p["core_max_trace_gib"]),
               "--out", str(p["dag_path"])]
        if p["bpp"] == 0:
            cmd.append("--numeric_ids")
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise StageError(f"[adapt] node_schedule failed:\n{r.stdout}\n{r.stderr[-1500:]}")
    for line in r.stdout.splitlines():      # forward the adapter's audit lines
        if line.startswith("["):
            print(f"[adapt] {line}")
    print(f"[adapt] OK: {p['dag_path'].relative_to(WRAPPER)}")


def stage_optimize(p: dict) -> None:
    if not p["mapping_enabled"]:
        print("[optimize] SKIPPED (mapping_opt.enabled=false): mapper uses identity placement")
        return
    if p["skip_mapping"]:
        if not p["mapping_path"].is_file():
            raise StageError(f"[optimize] skip_mapping=true but {p['mapping_path']} does not exist - "
                             "run once without skip_mapping")
        if p["level"] == "node_level":
            print(f"[optimize] SKIPPED (skip_mapping=true): reusing "
                  f"{p['mapping_path'].relative_to(WRAPPER)}")
            return
    mp = p["mapping_params"]
    opt_script = (INTEGRATION if p["level"] == "node_level" else INTEGRATION_CORE) / "mapping_optimizer.py"
    cmd = [sys.executable, str(opt_script),
           "--dag", str(p["dag_path"]),
           "--system_config", str(p["system_json"]),
           "--section", p["iter_phase"],
           "--out", str(p["mapping_path"]),
           "--beam", str(mp["beam"]), "--top_k", str(mp["top_k"]),
           "--sa_iters", str(mp["sa_iters"]), "--compact_factor", str(mp["compact_factor"]),
           "--se_weight", str(mp["se_weight"]), "--seed", str(mp["seed"])]
    if p["level"] == "core_level":
        cmd += ["--core_rounds", str(mp.get("core_rounds", 10)),
                "--core_swaps_per_node", str(mp.get("core_swaps_per_node", 1000)),
                "--traffic_mode", p.get("mapping_traffic_mode", "packet_weighted")]
        for profile in p.get("mapping_profiles", []):
            cmd += ["--profile", str(profile["dag"]), str(profile["system_config"]),
                    profile["section"]]
        if p["skip_mapping"]:
            cmd.append("--check_reuse")
        # Stream progress into the console tee; do not retain a full log in RAM.
        with subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, bufsize=1) as process:
            for line in process.stdout:
                print(f"[optimize] {line.rstrip()}", flush=True)
            status = process.wait()
        if status:
            raise StageError(f"[optimize] core mapping failed (exit {status}); "
                             "see wrapper.log; regenerate with skip_mapping=false")
        print(f"[optimize] {'REUSE VERIFIED' if p['skip_mapping'] else 'OK'}: "
              f"{p['mapping_path'].relative_to(WRAPPER)}")
        return
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise StageError(f"[optimize] mapping_optimizer failed:\n{r.stdout}{r.stderr[-1500:]}")
    for line in r.stdout.splitlines():      # forward the optimizer's audit lines
        if line.startswith("["):
            print(f"[optimize] {line}")
    print(f"[optimize] OK: {p['mapping_path'].relative_to(WRAPPER)}")


def stage_noc(p: dict) -> None:
    sim = ensure_simulator_built(p, force=p.get("build_sim", False))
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
            proc = subprocess.Popen([str(sim), "--config", (p["noc_in_dir"] / "config.txt").as_posix(), "--data", p["level_dir"].as_posix(), "--results-dir", p["results_dir"].as_posix()],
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


def _read_key_values(path: Path, tag: str) -> dict[str, str]:
    """Read a small two-column simulator summary with strict diagnostics."""
    values = {}
    try:
        with open(path, encoding="utf-8") as stream:
            for lineno, line in enumerate(stream, 1):
                fields = line.split()
                if not fields:
                    continue
                if len(fields) != 2:
                    raise StageError(f"[{tag}] malformed {path} line {lineno}: {line.rstrip()!r}")
                if fields[0] in values:
                    raise StageError(f"[{tag}] duplicate key {fields[0]!r} in {path}")
                values[fields[0]] = fields[1]
    except OSError as exc:
        raise StageError(f"[{tag}] cannot read {path}: {exc}") from exc
    return values


def _stream_dag_timing(dag_path: Path, timing_path: Path, name: str) -> dict:
    """Validate DAG OP records against timing rows with constant Python memory.

    TraceProtocol deliberately emits timing rows in the same order in which OP
    records occur in the DAG.  DEP records may be anywhere in the DAG; they are
    counted here while their runtime ordering is audited by TraceProtocol using
    its already-resident compact integer graph.
    """
    counts = {"ops": 0, "comm": 0, "compute": 0, "barrier": 0,
              "dep_lines": 0, "edges": 0}
    max_end = -1
    error_count = 0
    error_samples = []
    next_op_progress = 10_000_000
    next_edge_progress = 50_000_000
    timing_line_number = 1
    numeric_ids = False
    seen_dag_record = False

    def error(message: str) -> None:
        nonlocal error_count
        error_count += 1
        if len(error_samples) < 10:
            error_samples.append(message)

    def next_timing_row(stream):
        nonlocal timing_line_number
        for timing_line in stream:
            timing_line_number += 1
            if timing_line.strip():
                return timing_line_number, timing_line.split()
        return None, None

    with open(dag_path, encoding="utf-8") as dag, \
            open(timing_path, encoding="utf-8") as timing:
        header = timing.readline().split()
        expected_header = ["uid", "type", "src", "dst", "fireCycle", "endCycle"]
        if header != expected_header:
            error(f"timing header {header!r} != {expected_header!r}")

        for dag_lineno, line in enumerate(dag, 1):
            fields = line.split()
            if not fields or fields[0].startswith("#"):
                continue
            if fields[0] == "DAG_IDS":
                if seen_dag_record or fields != ["DAG_IDS", "1"]:
                    error(f"DAG line {dag_lineno}: invalid DAG_IDS header")
                numeric_ids = True
                seen_dag_record = True
                continue
            seen_dag_record = True
            if fields[0] in ("DEP", "DEPID"):
                if (fields[0] == "DEPID") != numeric_ids:
                    error(f"DAG line {dag_lineno}: dependency format disagrees with header")
                if len(fields) < 3:
                    error(f"DAG line {dag_lineno}: DEP has no predecessor")
                    continue
                counts["dep_lines"] += 1
                counts["edges"] += len(fields) - 2
                if counts["edges"] >= next_edge_progress:
                    print(f"[validate] {name}: scanned {counts['edges']:,} dependency edges",
                          flush=True)
                    while counts["edges"] >= next_edge_progress:
                        next_edge_progress += 50_000_000
                continue
            if fields[0] != "OP":
                error(f"DAG line {dag_lineno}: unknown record {fields[0]!r}")
                continue

            counts["ops"] += 1
            if counts["ops"] >= next_op_progress:
                print(f"[validate] {name}: checked {counts['ops']:,} operations",
                      flush=True)
                next_op_progress += 10_000_000

            timing_lineno, row = next_timing_row(timing)
            if row is None:
                uid_hint = fields[1] if len(fields) > 1 else "<missing uid>"
                error(f"DAG line {dag_lineno}: timing file ended before OP {uid_hint!r}")
                continue

            try:
                uid, op_type = fields[1], fields[2]
                if op_type == "COMM":
                    if len(fields) != 5:
                        raise ValueError("COMM requires src and dst")
                    expected_src, expected_dst = int(fields[3]), int(fields[4])
                    expected_cycles = None
                    counts["comm"] += 1
                elif op_type == "COMPUTE":
                    if len(fields) != 4:
                        raise ValueError("COMPUTE requires cycles")
                    expected_src = expected_dst = -1
                    expected_cycles = int(fields[3])
                    counts["compute"] += 1
                elif op_type == "BARRIER":
                    if len(fields) != 3:
                        raise ValueError("BARRIER takes no arguments")
                    expected_src = expected_dst = -1
                    expected_cycles = None
                    counts["barrier"] += 1
                else:
                    raise ValueError(f"unknown OP type {op_type!r}")
            except (IndexError, ValueError) as exc:
                error(f"DAG line {dag_lineno}: {exc}")
                continue

            try:
                if len(row) != 6:
                    raise ValueError(f"expected 6 columns, found {len(row)}")
                row_uid, row_type = row[0], row[1]
                src, dst, fire, end = map(int, row[2:])
            except ValueError as exc:
                error(f"timing line {timing_lineno}: {exc}")
                continue

            if row_uid != uid or row_type != op_type:
                error(f"DAG/timing order mismatch at OP {counts['ops']:,}: "
                      f"{uid} {op_type} != {row_uid} {row_type}")
            if src != expected_src or dst != expected_dst:
                error(f"{uid}: timing endpoints {src}->{dst} != DAG "
                      f"{expected_src}->{expected_dst}")
            if fire < 0 or end < fire:
                error(f"{uid}: invalid timing fire={fire} end={end}")
            else:
                max_end = max(max_end, end)
                if op_type == "COMPUTE" and end - fire != expected_cycles:
                    error(f"{uid}: COMPUTE took {end - fire}, DAG says {expected_cycles}")
                if op_type == "BARRIER" and end != fire:
                    error(f"{uid}: BARRIER took {end - fire}, expected 0")

        extra_rows = 0
        for line in timing:
            if line.strip():
                extra_rows += 1
        if extra_rows:
            error(f"timing file contains {extra_rows:,} extra row(s)")

    if error_count:
        raise StageError(f"[validate] {name}: {error_count:,} streamed check(s) failed:\n  - " +
                         "\n  - ".join(error_samples))
    counts["makespan"] = max_end + 1 if counts["ops"] else 0
    return counts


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


def _validate_combo(p: dict, r_entry: str, a_entry: str, rep: int) -> dict:
    """Bounded-memory DAG/timing/audit checks for one simulator run."""
    name = f"{r_entry} + {a_entry}"
    if p["num_repeats"] > 1:
        name += f" [rep {rep}]"
    audit_path = _combo_file(p, "trace_validation", r_entry, a_entry, rep)
    audit = _read_key_values(audit_path, "validate")
    required = {
        "status", "opCount", "dependencyEdges", "commOps", "computeOps",
        "barrierOps", "rootOps", "timingViolations", "dependencyViolations",
        "rootViolations", "packetCountViolations", "cycleCountViolations",
        "completionViolations", "makespan",
    }
    missing = sorted(required - audit.keys())
    if missing:
        raise StageError(f"[validate] {name}: audit file is missing keys {missing}")
    try:
        audit_numbers = {key: int(audit[key]) for key in required - {"status"}}
    except ValueError as exc:
        raise StageError(f"[validate] {name}: non-integer audit value in {audit_path}") from exc
    violations = {key: audit_numbers[key] for key in (
        "timingViolations", "dependencyViolations", "rootViolations",
        "packetCountViolations", "cycleCountViolations", "completionViolations")
        if audit_numbers[key] != 0}
    if audit["status"] != "PASS" or violations:
        raise StageError(f"[validate] {name}: TraceProtocol audit failed: "
                         f"status={audit['status']}, violations={violations}")

    timing_path = _combo_file(p, "trace_timing", r_entry, a_entry, rep)
    scan = _stream_dag_timing(p["dag_path"], timing_path, name)
    expected = {
        "opCount": scan["ops"], "dependencyEdges": scan["edges"],
        "commOps": scan["comm"], "computeOps": scan["compute"],
        "barrierOps": scan["barrier"], "makespan": scan["makespan"],
    }
    mismatches = [f"{key}: audit {audit_numbers[key]:,} != streamed {value:,}"
                  for key, value in expected.items() if audit_numbers[key] != value]
    if mismatches:
        raise StageError(f"[validate] {name}: audit/DAG mismatch:\n  - " +
                         "\n  - ".join(mismatches))

    stats = _read_key_values(_combo_file(p, "statistics", r_entry, a_entry, rep),
                             "validate")
    stats_required = {
        "totalCycles", "totalPackets", "deliveredPackets", "averageNetworkLatency",
        "maxNetworkLatency", "averageInjectionDelay", "averageDeflections",
        "averageChannelLoad", "maxChannelLoad", "jainFairnessAveragePacketLatency",
    }
    missing_stats = sorted(stats_required - stats.keys())
    if missing_stats:
        raise StageError(f"[validate] {name}: statistics file is missing keys {missing_stats}")
    errs = []
    if int(stats['totalPackets']) != scan["comm"] or \
            int(stats['deliveredPackets']) != scan["comm"]:
        errs.append(f"packets {stats['totalPackets']}/{stats['deliveredPackets']} != "
                    f"{scan['comm']} COMM ops")
    if int(stats['totalCycles']) != scan["makespan"]:
        errs.append(f"totalCycles {stats['totalCycles']} != max(end)+1 = "
                    f"{scan['makespan']}")
    if errs:
        raise StageError(f"[validate] {name}: {len(errs)} statistics check(s) failed:\n  - " +
                         "\n  - ".join(errs))
    return {"name": name, "makespan": scan["makespan"], "n_ops": scan["ops"],
            "n_comm": scan["comm"], "n_edges": scan["edges"],
            "avgLat": float(stats['averageNetworkLatency']),
            "maxLat": int(stats['maxNetworkLatency']),
            "avgInj": float(stats['averageInjectionDelay']),
            "avgDefl": float(stats['averageDeflections']),
            "avgLoad": float(stats['averageChannelLoad']),
            "maxLoad": float(stats['maxChannelLoad']),
            "jain": float(stats['jainFairnessAveragePacketLatency'])}


def stage_validate(p: dict) -> None:
    rows = []
    for r in p["routing"]:
        for a in p["arbiters"]:
            for rep in range(p["num_repeats"]):
                rows.append(_validate_combo(p, r, a, rep))
    w = max(len(r["name"]) for r in rows)
    print(f"=== VALIDATION SUMMARY: {p['run_name']} ===")
    print(f"DAG: {rows[0]['n_ops']:,} ops, {rows[0]['n_edges']:,} dependency edges "
          "(bounded-memory streaming audit)")
    for r in rows:
        print(f"[ok ] {r['name']}")
    hdr = f"{'combo'.ljust(w)} | {'makespan':>10} | {'packets':>13} | {'avgLat':>6} | {'maxLat':>6} | {'avgInj':>6} | {'avgDefl':>7} | {'avgLoad':>9} | {'maxLoad':>9} | {'Jain':>5}"
    print(hdr + "\n" + "-" * len(hdr))
    for r in rows:
        print(f"{r['name'].ljust(w)} | {r['makespan']:>10,} | "
              f"{r['n_comm']:>6}/{r['n_comm']:<6} | {r['avgLat']:>6.2f} | {r['maxLat']:>6} | "
              f"{r['avgInj']:>6.2f} | {r['avgDefl']:>7.3f} | {r['avgLoad']:>9.2e} | "
              f"{r['maxLoad']:>9.2e} | {r['jain']:>5.3f}")
    print(f"[validate] all {len(rows)} combo(s) passed bounded-memory validation")


def print_plan(p: dict) -> None:
    combos = [(r, a) for r in p["routing"] for a in p["arbiters"]]
    stages = [("generate", p["skip_generation"]), ("adapt", False),
              ("optimize", p["skip_mapping"] or not p["mapping_enabled"]),
              ("map", p["skip_mapper"]), ("noc", False), ("validate", False)]
    print(f"=== RUN PLAN: {p['run_name']} ({p['level']}) ===")
    print("Stages:   " + " -> ".join(f"{n}{' [SKIP]' if s else ''}" for n, s in stages))
    if p["level"] == "core_level":
        print(f"Generate:  stage 1 (nodes) + stage 2 (core traces, "
              f"--layers {p['core_trace_layers']})")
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
    if p["level"] == "core_level":
        if p["mapping_enabled"]:
            mp = p["mapping_params"]
            print(f"Mapping:  hierarchical (node proposals={mp['sa_iters']}, "
                  f"core rounds={mp['core_rounds']}, swaps/node/round={mp['core_swaps_per_node']}, "
                  f"seed={mp['seed']}, objective={p['mapping_traffic_mode']}) -> "
                  f"{p['mapping_path'].relative_to(WRAPPER)}")
        else:
            print("Mapping:  disabled (identity placement)")
    elif p["mapping_enabled"]:
        mp = p["mapping_params"]
        print(f"Mapping:  enabled (beam={mp['beam']} top_k={mp['top_k']} sa_iters={mp['sa_iters']} "
              f"compact_factor={mp['compact_factor']} se_weight={mp['se_weight']} seed={mp['seed']}) "
              f"-> {p['mapping_path'].relative_to(WRAPPER)}")
    else:
        print("Mapping:  disabled (identity placement)")
    print(f"Mapper:   {p['graph_path'].relative_to(WRAPPER)}")
    if p["level"] == "node_level":
        print(f"Adapter:  bpp={p['bpp']} mac_rate={p['mac_rate']} elem_rate={p['elem_rate']} "
              f"-> {p['dag_path'].relative_to(WRAPPER)}")
    else:
        print(f"Adapter:  bpp={p['bpp']} gemm_rate={p['core_gemm_rate']} "
              f"elem_rate={p['core_elem_rate']} max_trace_gib={p['core_max_trace_gib']:g} "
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
    console_log = plan["level_dir"] / "wrapper.log"
    rc = 0
    with _tee_console(console_log):
        started = datetime.now().astimezone().isoformat(timespec="seconds")
        print(f"\n=== WRAPPER SESSION START {started} ===")
        print(f"Console log: {console_log.relative_to(WRAPPER)}")
        try:
            print_plan(plan)
            if args.dry_run:
                print("\n[dry run] no stages executed")
            else:
                prepare_run_artifacts(plan)
                stages = [("generate", stage_generate), ("adapt", stage_adapt),
                          ("optimize", stage_optimize), ("map", stage_map),
                          ("noc", stage_noc), ("validate", stage_validate)]
                for name, fn in stages:
                    if fn is None:
                        print(f"[{name}] not implemented yet (later phase)")
                        break
                    fn(plan)
        except StageError as e:
            print(str(e), file=sys.stderr)
            rc = 1
        except KeyboardInterrupt:
            print("\n[wrapper] interrupted by user", file=sys.stderr)
            rc = 130
        except Exception:
            # Keep unexpected Python tracebacks in the run log as well as on
            # the console instead of letting them appear after the tee closes.
            traceback.print_exc()
            rc = 1
        finished = datetime.now().astimezone().isoformat(timespec="seconds")
        print(f"=== WRAPPER SESSION END {finished} (exit code {rc}) ===")
    return rc


if __name__ == "__main__":
    sys.exit(main())
