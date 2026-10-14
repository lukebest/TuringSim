"""Phase-6 real small core-wrapper mapping comparisons (explicit opt-in).

Six serial end-to-end wrapper runs: alltoall/multicast x identity/node-only/
hierarchical. Workload generation is fresh once per mode, then reused with its
manifest. Each variant gets an isolated wrapper run, durable profiling and an
independent numeric-DAG timing/edge/hop audit. Never launched by pytest.
"""
import argparse
from array import array
from datetime import datetime
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
WRAPPER = HERE.parent
REPO = WRAPPER.parent
CORE = REPO / "integration/core_level"
sys.path.insert(0, str(HERE))
from profile_run import Profiler, install_hooks, timed_popen_class


def sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(4 * 1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def one_file(folder, pattern):
    paths = list(Path(folder).glob(pattern))
    if len(paths) != 1:
        raise ValueError(f"expected one {pattern} file in {folder}, got {len(paths)}")
    return paths[0]


def key_values(path):
    result = {}
    for line in Path(path).read_text().splitlines():
        key, value = line.split()
        if key in result:
            raise ValueError(f"duplicate summary key {key}")
        result[key] = value
    return result


def independent_audit(dag, timing, graph, stats):
    """Independent numeric-ID oracle. Stores only two cycle arrays and root flags.

    Does not import the production traffic reader, placement cost model or
    TraceProtocol audit. Accepts forward references by inspecting edges after
    collecting all fire/end values. Small validation only: O(number of ops) RAM.
    """
    positions = {}
    for line in Path(graph).read_text().splitlines():
        fields = line.split()
        if fields and fields[0] == "NodeLine":
            unit, x, y = map(int, fields[1:4])
            if unit in positions:
                raise ValueError("duplicate graph unit")
            positions[unit] = x, y
    fire, end = array("q"), array("q")
    counts = {"ops": 0, "comm": 0, "compute": 0, "barrier": 0, "edges": 0,
              "packet_hops": 0}
    with Path(timing).open() as rows, Path(dag).open() as instructions:
        if rows.readline().split() != ["uid", "type", "src", "dst", "fireCycle", "endCycle"]:
            raise ValueError("unexpected timing header")
        numeric = False
        for line in instructions:
            fields = line.split()
            if not fields or fields[0].startswith("#"):
                continue
            if fields[0] == "DAG_IDS":
                if numeric or counts["ops"] or fields != ["DAG_IDS", "1"]:
                    raise ValueError("invalid numeric DAG header")
                numeric = True
                continue
            if fields[0] == "DEPID":
                continue
            # Numeric IDs are OP ordinals, NOT their retained diagnostic labels.
            if fields[0] != "OP" or not numeric:
                raise ValueError("expected OP records under a numeric dependency header")
            row = rows.readline().split()
            if len(row) != 6 or row[:2] != fields[1:3]:
                raise ValueError(f"timing/operation identity mismatch: {fields[:3]} / {row}")
            src, dst, f, e = map(int, row[2:])
            if f < 0 or e < f:
                raise ValueError("invalid operation timestamps")
            kind = fields[2]
            if kind == "COMM":
                if [src, dst] != list(map(int, fields[3:])):
                    raise ValueError("communication endpoints changed")
                hops = sum(abs(a - b) for a, b in zip(positions[src], positions[dst]))
                if e - f < hops + 1:
                    raise ValueError("communication violates physical hop lower bound")
                counts["comm"] += 1
                counts["packet_hops"] += hops
            elif kind == "COMPUTE":
                if src != -1 or dst != -1 or e - f != int(fields[3]):
                    raise ValueError("compute duration/endpoints changed")
                counts["compute"] += 1
            elif kind == "BARRIER":
                if src != -1 or dst != -1 or e != f:
                    raise ValueError("barrier duration/endpoints changed")
                counts["barrier"] += 1
            else:
                raise ValueError("unknown operation type")
            fire.append(f)
            end.append(e)
            counts["ops"] += 1
        if any(line.strip() for line in rows):
            raise ValueError("extra timing rows")
    has_pred = bytearray(counts["ops"])
    with Path(dag).open() as instructions:
        for line in instructions:
            if not line.startswith("DEPID "):
                continue
            fields = line.split()
            uid = int(fields[1])
            if not 0 <= uid < len(fire) or len(fields) < 3:
                raise ValueError("invalid dependency consumer")
            has_pred[uid] = 1
            for text in fields[2:]:
                pred = int(text)
                if not 0 <= pred < len(end) or fire[uid] < end[pred]:
                    raise ValueError(f"dependency violated: {pred} -> {uid}")
                counts["edges"] += 1
    for uid, dependent in enumerate(has_pred):
        if not dependent and fire[uid] != 0:
            raise ValueError("root did not fire at zero")
    counts["roots"] = has_pred.count(0)
    counts["makespan"] = max(end, default=-1) + 1
    if (int(stats["totalCycles"]) != counts["makespan"] or
            int(stats["totalPackets"]) != counts["comm"] or
            int(stats["deliveredPackets"]) != counts["comm"]):
        raise ValueError("statistics mismatch")
    counts["status"] = "PASS"
    return counts


def config_text(name, mode, variant, shared_output):
    enabled = variant != "identity"
    return f'''[run]
level = "core_level"
name = {json.dumps(name)}
outdir = {json.dumps(str(shared_output))}
skip_generation = {str(variant != "identity").lower()}
skip_mapping = false
skip_mapper = false
[workload]
model_config = "deepseekv3"
dtype = "fp16"
bsz = 8
prefill_len = 32
decode_len = 10
only_decode = 1
only_prefill = 0
simplified_decode = 1
iteration = "decode_first"
[parallelism]
node_grid = [7, 8]
[parallelism.prefill]
dp_attn = 7
tp_attn = 2
sp = 4
moe_comm = "{mode}"
[parallelism.decode]
dp_attn = 7
tp_attn = 4
sp = 2
moe_comm = "{mode}"
[adapter]
bytes_per_packet = 0
mac_rate = 1024
elem_rate = 64
[core_level]
gemm_rate = 1024
elem_rate = 64
trace_layers = "decode10"
max_trace_gib = 1.0
[mapping_opt]
enabled = {str(enabled).lower()}
beam = 32
top_k = 4
sa_iters = 120000
compact_factor = 1.20
se_weight = 1.0
seed = 42
core_rounds = {0 if variant == "node_only" else 10}
core_swaps_per_node = 1000
[noc]
routing = ["DijkstraRouting"]
arbiters = ["MinimumAverageArbiter"]
num_repeats = 1
'''


def wrapper_module():
    spec = importlib.util.spec_from_file_location("phase6_wrapper", WRAPPER / "run.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run_wrapper(config, evidence, generation_plan=None):
    module = wrapper_module()
    plan = module.load_and_validate(config)
    if plan["level_dir"].exists() and not list(evidence.glob("failed_attempt_*/monitor/stage_resources.json")):
        raise ValueError(f"refusing to overwrite an existing run not owned by this failed case: {plan['level_dir']}")
    plan["level_dir"].mkdir(parents=True, exist_ok=True)
    if plan["skip_generation"]:
        if generation_plan is None:
            raise ValueError("reused generation requires its original log evidence")
        destination = plan["results_dir"] / "logs"
        destination.mkdir(parents=True, exist_ok=True)
        for name in ("generation.log", "traces.log"):
            shutil.copy2(generation_plan["results_dir"] / "logs" / name, destination / name)
    profiler = Profiler(evidence / "monitor", 1.0)
    generate = module.stage_generate
    install_hooks(module, profiler)
    if plan["skip_generation"]:
        def reuse(p):
            profiler.begin("generation_reuse")
            try:
                generate(p)
            except BaseException:
                profiler.end("failed")
                raise
            profiler.end()
        module.stage_generate = reuse
    previous_popen, previous_argv = subprocess.Popen, sys.argv
    status = 1
    try:
        subprocess.Popen = timed_popen_class(profiler, previous_popen)
        sys.argv = [str(WRAPPER / "run.py"), "--config", str(config)]
        status = module.main()
        if status:
            raise RuntimeError(f"wrapper failed: {config}, exit {status}")
        return plan
    finally:
        subprocess.Popen, sys.argv = previous_popen, previous_argv
        profiler.close(status)


def verify_geometry(plan):
    sys.path.insert(0, str(CORE / "tests/mapper"))
    from graph_check import check_graph, derive_convention
    positions = {}
    for line in plan["graph_path"].read_text().splitlines():
        fields = line.split()
        if fields and fields[0] == "NodeLine":
            unit, x, y = map(int, fields[1:4])
            positions[unit] = (x, y)
    result = check_graph(plan["graph_path"], 56, 7, 8, 6, 6, "MeshCore",
                         derive_convention(REPO / "noc-simulator/data/Mesh4x4"), positions=positions)
    if result != (2016, 3942):
        raise ValueError("physical mesh changed")
    return result


def repeat_simulation(plan, evidence):
    """No regeneration/remapping; byte-compare deterministic simulator outputs."""
    module = wrapper_module()
    repeat = {**plan, "results_dir": evidence / "repeat/out", "noc_in_dir": evidence / "repeat/in"}
    with module._tee_console(evidence / "repeat/wrapper.log"):
        module.stage_noc(repeat)
        module.stage_validate(repeat)
    compared = {}
    for prefix in ("statistics", "trace_timing", "trace_validation", "heatmap"):
        before = one_file(plan["results_dir"], prefix + "_*")
        after = one_file(repeat["results_dir"], prefix + "_*")
        if sha256(before) != sha256(after):
            raise ValueError(f"nondeterministic simulator {prefix}")
        compared[prefix] = sha256(after)
    return compared


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-root", type=Path, help="new directory outside wrapper/run")
    parser.add_argument("--resume", action="store_true", help="reuse completed cases in --output-root")
    args = parser.parse_args()
    profiling = WRAPPER / "profiling"
    profiling.mkdir(exist_ok=True)
    root = args.output_root.resolve() if args.output_root else Path(tempfile.mkdtemp(
        prefix="core_mapping_phase6_" + datetime.now().strftime("%Y%m%d_%H%M%S") + "_",
        dir=profiling))
    if args.resume and not args.output_root:
        parser.error("--resume requires --output-root")
    if args.output_root:
        if (not root.is_relative_to(WRAPPER.resolve()) or
                root.is_relative_to((WRAPPER / "run").resolve())):
            parser.error("evidence must live under wrapper but outside wrapper/run (use profiling/)")
        if args.resume and not root.is_dir():
            parser.error("resume evidence directory does not exist")
        root.mkdir(parents=True, exist_ok=args.resume)
    print(f"[phase6] evidence: {root}", flush=True)
    token = root.name.replace("-", "_")
    initial_config = (REPO / "noc-simulator/config.txt").read_bytes()
    rows = []
    try:
        for mode in ("alltoall", "multicast"):
            expected_digest = None
            generation_plan = None
            for variant in ("identity", "node_only", "hierarchical"):
                case = root / f"{mode}_{variant}"
                case.mkdir(exist_ok=args.resume)
                config = case / "config.toml"
                expected_config = config_text(f"{token}_{mode}_{variant}", mode, variant,
                                              root / "generation" / mode / "out")
                if config.exists():
                    if config.read_text() != expected_config:
                        raise ValueError("resume configuration differs from requested comparison")
                else:
                    config.write_text(expected_config)
                print(f"[phase6] START {mode}/{variant}", flush=True)
                started = time.monotonic()
                profile_path = case / "monitor/stage_resources.json"
                if args.resume and profile_path.is_file():
                    if json.loads(profile_path.read_text())["exit_code"] == 0:
                        plan = wrapper_module().load_and_validate(config)
                        print(f"[phase6] re-auditing completed wrapper case: {plan['level_dir']}", flush=True)
                    else:
                        # Retain failed validation-attempt evidence before retrying owned files.
                        archive = case / f"failed_attempt_{time.time_ns()}"
                        archive.mkdir()
                        (case / "monitor").replace(archive / "monitor")
                        failed_plan = wrapper_module().load_and_validate(config)
                        old_log = failed_plan["level_dir"] / "wrapper.log"
                        if old_log.exists():
                            old_log.replace(archive / "wrapper.log")
                        plan = run_wrapper(config, case, generation_plan)
                else:
                    plan = run_wrapper(config, case, generation_plan)
                if variant == "identity":
                    generation_plan = plan
                if variant == "identity" and plan["mapping_path"].exists():
                    raise ValueError("disabled mapping unexpectedly emitted an optimized mapping")
                verify_geometry(plan)
                fingerprint = sha256(plan["dag_path"])
                if expected_digest is not None and fingerprint != expected_digest:
                    raise ValueError("DAG changed between mapping variants")
                expected_digest = fingerprint
                stats = key_values(one_file(plan["results_dir"], "statistics_*"))
                audit = independent_audit(plan["dag_path"], one_file(plan["results_dir"], "trace_timing_*"),
                                          plan["graph_path"], stats)
                if variant != "identity":
                    mapping = json.loads(plan["mapping_path"].read_text())
                    if audit["packet_hops"] != mapping["search"]["cost_final"]:
                        raise ValueError("optimizer objective disagrees with independent DAG/graph cost")
                    audit["optimizer_costs"] = {key: mapping["search"][key] for key in
                        ("cost_identity", "cost_node_only", "cost_final")}
                if variant == "hierarchical":
                    audit["deterministic_replay_sha256"] = repeat_simulation(plan, case)
                # The older coverage oracle expects the conventional local WG path.
                # Link only inside this new validation run, to its owned shared generation.
                local_output = plan["level_dir"] / "wse_wg/out"
                if not local_output.exists():
                    local_output.symlink_to(plan["outdir"], target_is_directory=True)
                from audit_stage2_coverage import audit as coverage_audit
                coverage = coverage_audit(plan["level_dir"])
                (case / "stage2_coverage.json").write_text(json.dumps(coverage, indent=2) + "\n")
                if coverage["status"] != "PASS":
                    raise ValueError(f"Stage-1/Stage-2 semantic audit failed: {case / 'stage2_coverage.json'}")
                audit["stage2_coverage"] = {key: coverage[key] for key in (
                    "status", "selected_rows", "source_dependency_checks", "unattributed_instructions",
                    "expected_macs", "actual_macs", "expected_remote_bytes", "actual_remote_bytes")}
                row = {"mode": mode, "variant": variant, "level_dir": str(plan["level_dir"]),
                       "evidence_dir": str(case), "dag_sha256": fingerprint, "stats": stats,
                       "audit": audit, "audit_attempt_wall_s": time.monotonic() - started,
                       "wrapper_wall_s": json.loads(profile_path.read_text())["elapsed_s"]}
                warnings = []
                for log in (plan["level_dir"] / "wrapper.log",
                            plan["results_dir"] / "logs/traces.log"):
                    if not log.is_file():
                        continue
                    with log.open() as stream:
                        for number, line in enumerate(stream, 1):
                            if any(term in line.lower() for term in ("warning", "[warn]", "not recognized", "canary", "traceback")):
                                warnings.append({"log": str(log), "line": number, "text": line.strip()})
                row["warning_lines"] = warnings
                rows.append(row)
                (case / "audit.json").write_text(json.dumps(row, indent=2) + "\n")
                (root / "summary.json").write_text(json.dumps({"status": "RUNNING", "cases": rows}, indent=2))
                print(f"[phase6] PASS {mode}/{variant}: hops={audit['packet_hops']:,}, "
                      f"cycles={stats['totalCycles']}, packets={stats['totalPackets']}", flush=True)
        for mode in ("alltoall", "multicast"):
            costs = [row["audit"]["packet_hops"] for row in rows if row["mode"] == mode]
            if not costs[2] <= costs[1] <= costs[0]:
                raise ValueError(f"mapping cost increased for {mode}: {costs}")
        if rows[0]["dag_sha256"] == rows[3]["dag_sha256"]:
            raise ValueError("alltoall and multicast unexpectedly have identical DAGs")
        (root / "summary.json").write_text(json.dumps({"status": "PASS", "cases": rows}, indent=2) + "\n")
        print(f"[phase6] ALL SIX COMPARISONS PASSED: {root / 'summary.json'}", flush=True)
    except BaseException as exc:
        (root / "summary.json").write_text(json.dumps({"status": "FAIL", "cases": rows,
                                                       "error": str(exc)}, indent=2) + "\n")
        raise
    finally:
        if (REPO / "noc-simulator/config.txt").read_bytes() != initial_config:
            raise RuntimeError("NoC config was not restored byte-identically")


if __name__ == "__main__":
    main()
