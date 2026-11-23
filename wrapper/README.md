# Wrapper — one config, one command, full flow

Runs the complete WSE WG × NoC integration flow from a single config file, at
either granularity (`[run].level`):

```
config.toml → validate → system.json → WSE generation → adapter → mapping optimization → mapper → NoC sweep → validation summary
```

- **`level = "node_level"`** (default): WG stage 1 → `node_schedule` adapter →
  `Wafer{N}` graph (one NoC node per WSE node).
- **`level = "core_level"`**: WG stage 1 **+ stage 2** (core traces) →
  `trace_schedule` adapter → `Cores{N×36}` graph (one NoC node per core+bank
  pair). Restrictions: iteration must be decode*, model `deepseekv3`, decode
  `moe_comm` alltoall|multicast (WG stage-2 envelope). The optimize stage runs
  a hierarchical optimizer: place whole node blocks, then arrange cores inside
  each node to minimize packet-weighted Manhattan distance. Mesh dimensions,
  node ownership and core/bank IDs stay unchanged.

The wrapper does not edit either source tree at runtime. Generated files live under
`wrapper/run/<run>/<level>/`. The repository itself does contain documented,
user-authorized WG correctness/memory fixes and the approved NoC timing-type and
`TraceProtocol` fixes; see `CORE_INTEGRATION_PLAN.md` and `AI_CONTEXT.md`.

Maintained wrapper/integration regression tests live in `tests/`; run them with
`python -m pytest wrapper/tests -q` from the repository root. Their small config
fixtures are included, so personal example configs are not required.
Standalone measurement tools, validation campaigns, checks of those local tools,
and reports live in `profiling/`. That entire directory is gitignored and may
be absent in a fresh clone. The optional profiling commands below require those
local tools.

The deterministic core integration suite runs with
`python integration/core_level/tests/run_all.py`. Its 16 suites create their own
small traces, reference configs and graphs; they do not read generated workload
outputs, ignored mini fixtures or the WG's editable `configs/system.json`. A
built NoC simulator is required; the cycle-width compile probe skips when no C++
compiler is available. Test simulations use private configs and working folders.
Topology regressions cover invalid mappings and records, weighted and pipelined
links, per-node latency, tiled graphs, and legacy topology conversion.

Large-artifact checks are explicit local commands:
`wrapper/profiling/profile_core_adapter.py` adapts existing traces, and
`wrapper/profiling/validate_core_protocol.py` replays an existing DAG and audits
named or numeric dependencies. Both require input paths and a new output folder;
their logs, DAGs and results are retained. Use `--help` for arguments. The old
`tests/protocol/check_trace_timing.py` standalone auditor has been retired.

## Getting started (from zero)

You need, on the machine:

1. **Python 3.11+** (for `tomllib`)
2. **CMake** (`winget install Kitware.CMake`, or cmake.org — check "add to PATH")
3. **A C++ compiler** — Visual Studio / Build Tools with the
   "Desktop development with C++" workload
4. The four projects side by side under one parent folder:
   `wse-workload-generator/`, `integration/`, `noc-simulator/`, plus this `wrapper/`

Then, from the `wrapper/` folder:

```powershell
cd wrapper
python run.py --config examples\decode_alltoall.toml
```

The **first run builds the simulator for you** (CMake configure + Release build,
streamed to console and to `run\<run>\<level>\noc_sim\out\logs\build.log`), then runs the whole
flow. Later runs skip the build unless the executable is missing or the C++ sources
changed.

## Everyday commands

```powershell
cd wrapper

python run.py                                  # run ./config.toml
python run.py --config examples\prefill.toml   # run a specific config
python run.py --config my_cfg.toml --dry-run   # validate + print the run plan only
python run.py --build-sim                      # force a simulator rebuild, then run
```

Building the simulator **manually** instead (optional — the wrapper does it
automatically when needed):

```powershell
cd noc-simulator
cmake -S . -B build                      # once: creates build\
cmake --build build --config Release     # creates build\Release\simulator.exe
```

On Linux with the usual single-config generator, the same commands create
`build/simulator` (adding `-DCMAKE_BUILD_TYPE=Release` at configure time is
recommended). The wrapper detects both layouts automatically.

## What a run does

| stage | action | skip flag |
|---|---|---|
| validate | checks every config field (iteration validity matrix, `dp×tp×sp = grid product`, enum values, paths, core-level restrictions) before spending a minute | — |
| generate | writes `run/<run>/<level>/wse_wg/in/system.json`, runs `generate_nodes` (streams progress to `.../noc_sim/out/logs/generation.log`). **core_level:** then runs WG stage 2 `generate_traces --layers <core_level.trace_layers>` (log-only, `.../logs/traces.log`) → `.../wse_wg/out/traces/decode/`. A successful complete run writes `.wrapper_generation_manifest.json`. | `skip_generation` reuses outputs only when their manifest exactly matches the generation inputs; it skips both WG stages at core level. |
| adapt | node_level: `node_schedule` → `.../adapter/wafer{num_nodes}_{iter}.dag`. core_level: `trace_schedule` → `.../adapter/cores{num_nodes×36}_{iter}.dag` | — |
| optimize | `mapping_optimizer` → `.../map_opt/mapping.json` (+ placement `.svg`); deterministic for fixed inputs/settings. Core level optimizes node blocks and then their internal core positions. `mapping_opt.enabled = false` uses identity placement | `skip_mapping` |
| map | node_level: `topology_mapper` (with `--mapping` when enabled) → `.../mapper/mapping.csv`, placing WSE nodes on the simulator's `Mesh <cols> <rows>` of the node grid. core_level: the core-level `topology_mapper` → `.../mapper/mapping.csv`, placing core/bank units on the flat `Mesh <cols×6> <rows×6>`. Both assume the mesh numbers its nodes row by row, as the simulator's `Mesh` does | — |
| noc | auto-builds the simulator if missing/stale, writes `.../noc_sim/in/config.txt` (`TraceProtocol <dag> <mapping.csv>`, `Mesh <cols> <rows>`) and runs the simulator with `--config`, `--data` and `--results-dir`, covering every routing × arbiter combo | — |
| validate | per combo: streams the DAG and timing rows in lockstep; checks UIDs, types, endpoints, COMPUTE/BARRIER timing, packet/cycle accounting, and the TraceProtocol dependency audit; memory stays bounded independently of DAG size | — |

Before executing the stages, the wrapper clears artifacts that the new
invocation will replace. `adapter/` and old NoC inputs/results are always cleared;
`mapper/` is always rewritten; `wse_wg/` and `map_opt/` are retained only when
their corresponding reuse/skip setting requires them. Cleanup is confined to the selected
`node_level/` or `core_level/` folder, never its sibling. The append-only
`wrapper.log` is preserved, and `--dry-run` performs no cleanup. When generation
is explicitly reused, its `generation.log`/`traces.log` evidence is retained
while old NoC configs and results are still removed.

For core-level runs, both generation and the standalone adapter require the
complete `num_nodes x 36` trace-file set. A core with no instructions must have
an empty `core_<id>.csv`; missing, extra, malformed, or duplicate core entries
are errors rather than implicit empty cores. Once that trace set passes
generation validation, its provenance manifest is written before the adapter
size preflight. Therefore a `max_trace_gib` rejection does not force an
expensive regeneration: the same traces can be reused with
`skip_generation = true` after adjusting downstream settings.

WG Stage 2 now streams rendered instructions through at most 64 buffered files
(64 KiB each, 4 MiB total buffer capacity), instead of retaining all trace text
in RAM. IDs, dependencies, comments and output paths are unchanged. Ordinary
`Wafer(...)` library use still keeps traces in memory; the standalone Stage-2
CLI offers `--trace_storage memory` for small comparisons. The wrapper always
selects streaming.

Stage 2 writes into a private `wse_wg/out/.traces-stage2-*` directory and publishes
the complete `traces/` tree only after every core is finalized and all files
close successfully. Handled failures remove staging; hard stops can leave
hidden staging/backup directories for manual cleanup or recovery. This is not
an fsync/power-loss durability guarantee. Replacing existing traces temporarily
requires disk space for both old and new trees. Standalone regeneration also
invalidates any previous wrapper generation manifest before mapping. The source
fingerprint changes with this implementation: old manifests will require fresh
generation, not a `skip_generation` bypass. See [measured savings](profiling/memory_report.md).
The matched full DeepSeekv3 decode run used **6.71 GiB** peak RAM with streaming
versus **33.52 GiB** with retained text; all 2,016 core files matched. See the
[full Stage-2 memory investigation](profiling/memory_report.md#wse-stage-2-full-model-investigation) for scope,
runtime measurements and remaining bottlenecks.

For `core_level` with `bytes_per_packet = 0`, the wrapper requests numeric
dependency IDs from the adapter. This avoids TraceProtocol's model-wide name
lookup without retaining all operation names/IDs in Python. Human-readable OP
names and simulation outputs remain unchanged. The standalone adapter retains
named output by default; use `--numeric_ids` for the same optimized path. See
[the numeric DAG format](../integration/core_level/docs/NUMERIC_DAG.md).

The complete console transcript (wrapper messages plus all stdout/stderr that is
shown from child processes) is appended live to
`run/<run>/<level>/wrapper.log`. Each invocation has timestamped start/end
markers, so rerunning the same configuration preserves earlier sessions, and
each write is flushed immediately to retain progress if the wrapper or machine
stops unexpectedly. Invalid configuration errors cannot use this log because a
respective run directory has not yet been resolved.

Exit codes: `0` all stages passed; `1` a stage failed (message + log tail); `2`
invalid config; `130` interrupted with Ctrl+C.

Results land in `run\<run>\<level>\noc_sim\out\`: `statistics_*` (headline metrics),
`trace_timing_*` (per-op cycles), `trace_validation_*` (small dependency/timing
audit), `heatmap_*`, the exact `config.txt` used, and `logs\` (generation /
build / simulator output).

Mapped NoC result filenames include `_Map<16 hex digits>` before any repeat
suffix. The fingerprint identifies the mapping CSV's raw contents; the wrapper
matches that fingerprint when validating results. This separates outputs from
different placements of the same DAG.

## Where each stage reads/writes during a wrapper run

`<run>` = `{model}_{iter}_{moe_comm}_bpp{B}` (or `run.name` if set). Paths are
relative to the repos' parent folder (`DEV/`):

| step | reads (inputs) | writes (outputs) |
|---|---|---|
| WSE WG | `.../wse_wg/in/system.json` (assembled from `config.toml`)<br>`wse-workload-generator/configs/<model>.json` | `.../wse_wg/out/nodes/{decode,prefill}/*.csv`, `graph/*.csv`, `footprint.json`; core_level also writes the complete `traces/decode/node_*/<iter>/core_*.csv` tree; both write `.wrapper_generation_manifest.json` |
| Adapter | node_level: `.../wse_wg/out/{nodes,graph}/`; core_level: complete `.../wse_wg/out/traces/decode/node_*/<iter>/core_*.csv` tree | node_level: `.../adapter/wafer{num_nodes}_{iter}[_bpp{B}].dag`; core_level: `.../adapter/cores{num_nodes×36}_{iter}[_bpp{B}].dag` |
| Mapping optimizer | `.../adapter/*.dag` (traffic source)<br>`.../wse_wg/in/system.json`<br>`[mapping_opt]` params from `config.toml` | `.../map_opt/mapping.json` + `mapping.svg`; core JSON includes exact baseline/final costs, search statistics and provenance |
| Mapper | `.../wse_wg/in/system.json`<br>`.../map_opt/mapping.json` (when `mapping_opt.enabled`) | `.../mapper/mapping.csv` (`logical,physical`: DAG unit → node of the simulator's `Mesh`) |
| NoC sim | `.../noc_sim/in/config.txt` | `.../noc_sim/out/`: `statistics_*`, `trace_timing_*`, `heatmap_*`, graph dump, `logs/` |

Exceptions: `run.outdir` relocates the whole `wse_wg/out/` folder.
An override inside `wrapper/run/` must stay below the selected run's level
folder; cross-level/cross-run paths, parent folders, and symlink aliases are
rejected before cleanup. Separate external output directories remain supported;
do not share them between fresh runs. `run.name` must be a folder name, not a path.
`skip_generation` requires the colocated provenance manifest from a prior
successful wrapper generation; unverified legacy/repo CSV trees must be
regenerated once before they can be reused. `skip_mapping` reuses
`map_opt/mapping.json`; at core level, reuse verifies input/settings/source hashes
and artifact integrity. Old placeholder maps must be regenerated once with
`skip_mapping = false`.

### Core mapping controls

`beam`, `top_k`, `sa_iters` and `compact_factor` control node-block search.
`core_rounds = 10` and `core_swaps_per_node = 1000` set the subsequent per-node
core-search budget. `core_rounds = 0` produces node-only placement. `seed = 42`
makes the search reproducible; `se_weight` must remain `1.0` at core level because
the objective counts actual packets, without special expert weighting. Annealing
may explore worse intermediate states, but the returned result never exceeds
the identity or node-only packet-hop cost. This does not guarantee a shorter
cycle-accurate NoC runtime; congestion still matters.

By default, mapping uses only the current run's DAG. Optional additional
representative profiles are core-only; their paths are relative to `wrapper/`
(absolute paths also work):

```toml
[mapping_opt]
enabled = true
traffic_mode = "packet_weighted" # sum packets; equal_workload: equal profile weight
profiles = [{dag="saved/other.dag", system_config="saved/system.json", section="decode"}]
```

All profiles must have identical node/core grid dimensions. `equal_workload`
minimizes average hops per packet across nonempty profiles using exact integer
scaling; unusually large/incompatible counts can exceed the uint64 pair-weight
limit and fail explicitly. Profile DAGs contribute to placement only; the NoC
still simulates the current run's DAG. See
[MAPPING_INTEGRATION.md](../integration/core_level/docs/MAPPING_INTEGRATION.md).
Core mapping progress is streamed into `wrapper.log`. Reuse hashes stream large
DAG files rather than loading them into RAM; validating reuse still costs disk I/O.

### Small comparative mapping validation (phase 6)

```bash
python wrapper/profiling/validate_core_mapping.py
```

Run from the workspace root using the WG Python environment. This opt-in script
executes alltoall and multicast, each with identity, node-only and hierarchical
placement (bsz 8, decode0, `trace_layers="decode10"`, bpp 0). It generates fresh
workloads once per mode and reuses their identical traces and original generation
logs for the other placements. Every variant gets a uniquely named
`wrapper/run/<validation-name>/core_level/` folder; your normal runs are untouched.
Runs are serial.

Evidence/configs, per-stage profiling, one-second memory samples, independent
dependency/hop audits and Stage-1→Stage-2 semantic audits go under a new
`wrapper/profiling/core_mapping_phase6_*/` folder. Hierarchical simulations are
repeated to check byte-identical results. The summary compares packet-hops,
completion cycles, latency, injection delay, deflections and channel loads; only
packet-hop cost is guaranteed not to increase. This is not full-model validation.

To re-audit completed cases and resume an interrupted validation:

```bash
python wrapper/profiling/validate_core_mapping.py --output-root wrapper/profiling/<validation-folder> --resume
```

Failed-attempt profiling/logs are archived before retrying their owned run folders.
Do not run another wrapper/simulator validation concurrently.

### Fresh full-model mapping validation (phase 7)

```bash
python wrapper/profiling/validate_core_mapping_full.py
```

This explicit long-run command generates all layers from scratch for DeepSeekV3
batch 8 / decode0 / alltoall / bpp 0, with hierarchical mapping enabled. It creates
new run/evidence folders, records per-stage runtime and one-second memory samples,
then serially replays the exact same DAG with identity placement. Independent
dependency/hop audits and full Stage-1→Stage-2 source coverage run after NoC, not
alongside it. The extra dependency oracle uses about 17 bytes per DAG operation
plus array capacity (roughly 2.3 GiB at 140 million ops); it does not reconstruct
operation-name lookup tables or retain the edges.

The evidence folder's `summary.json` is PASS only after all requested post-run
checks complete. The main wrapper profile lives under the new run's `monitor/`;
identity replay and post-audit measurements live in the evidence `post_monitor/`.
This validates one full decode iteration, not all autoregressive iterations or
all communication/routing variants. Keep simulator jobs serial. On this machine
the latest separately measured Stage 2 took about 51 minutes; allow substantial
additional time for the adapter, simulations and full semantic audits.

### Serial parameter-validation campaign

Run from the workspace root in the WG Python environment (Linux, Python 3.11+,
GNU `/usr/bin/time`, and pytest). The default matrix contains **41 fresh runs**:
batch sizes 1/7/8/14/32, positive BPP 65536/4096, contexts 32/128/1023/1024/1025,
different DP/TP/SP groups, first/middle/last decode iterations, FP16/FP8,
alltoall/multicast interactions, hierarchical mapping, five node-level checks,
and four full-model regressions. It is not the Cartesian product of all settings.
The prerequisite suite also uses the local reference configs in
`wrapper/examples/` and Stage-2 semantic fixtures under
`wse-workload-generator/src/core_level/tests/fixtures/`. These intentionally
gitignored inputs are present on this machine; copy them along for a clean
checkout on another machine. Missing prerequisites fail before the campaign runs.

```bash
# Inspect the complete matrix without creating folders or starting jobs.
python wrapper/profiling/run_validation_campaign.py --list

# Run the complete campaign, including the four full-model cases, serially.
systemd-inhibit --what=sleep:idle \
  python -u wrapper/profiling/run_validation_campaign.py --campaign robustness_20261015

# Continue after an interruption/resource pause. Completed cases are untouched.
python -u wrapper/profiling/run_validation_campaign.py --resume robustness_20261015

# Also retry failed/blocked cases; each retry gets a NEW attempt/run folder.
python -u wrapper/profiling/run_validation_campaign.py --resume robustness_20261015 --retry-failed
```

For a shorter campaign, use `--suite small` (no full-model regressions),
`--suite smoke` (baseline, FP8, BPP 4096, node baseline), or
`--only baseline,bpp_4096`. Selecting a full case automatically includes its
small prerequisites. Matrix/limits are frozen when creating the campaign;
resume uses the saved matrix, not a newly selected suite.

Every case/attempt has its **own** `wrapper/run/<campaign>__<case>__a01/` folder,
containing `config.toml` and its `core_level/` or `node_level/` tree. Generation,
adaptation, mapping and simulation are fresh; no normal run or earlier attempt
is overwritten. Small core cases select one MoE layer; the scope cases include
a dense layer, adjacent MoE layers, and the LM head. The Stage-2 selector for
LM-head rows is `lm` because it matches the first underscore-separated UID
component. Node-level cases consume full Stage-1 outputs and do not run Stage 2.

Progress and evidence:

- `wrapper/profiling/<campaign>/campaign.json`: authoritative checkpoint,
  selected parameters, statuses, attempts and source/binary fingerprints.
- `.../summary.md`: case-by-case progress; `.../stages.csv`: runtime and memory
  measurements across every attempt, refreshed after each case.
- `.../prerequisites.log`: tensor chunk/Add/barrier and integration regression tests.
- Per-run `<level>/wrapper.log`: wrapper console output.
- Per-run `<level>/validation/console.log`: worker output, including audits/errors.
- Per-run `<level>/validation/monitor/samples.csv`: one-second process-tree
  RSS/swap and machine headroom; `stage_resources.json` records live stage
  progress and child GNU-time high-water RSS; `resources.md` summarizes it.
- Per-run `<level>/validation/{result,dimension_audit,edge_audit,source_audit,coverage_audit}.json`:
  final status and applicable audits. Source/coverage audits are core-only.

For example, watch `summary.md` or `tail -f` the current run's `wrapper.log`.
Stage 2 may be quiet on the wrapper console; its generation log and live
`stage_resources.json` still show activity. The launcher prints a heartbeat
every minute. `systemd-inhibit` prevents automatic sleep, **not terminal closure**;
use an existing tmux session or a user service if you intend to disconnect.

An ordinary case failure is recorded and unrelated cases continue. Full cases
are `BLOCKED`, never passed, if their relevant small prerequisites failed.
Failed edge cases (e.g. empty DP ranks) are retained for later diagnosis; the
campaign does not automatically fix code or treat failures as expected passes.
Source packet/compute/gate accounting, independent dependency/hop timing checks,
Stage-1-to-Stage-2 coverage and non-mutating generation-manifest reuse checks
run after a successful wrapper. Named packetized/node DAG audits use a temporary
disk-backed SQLite index; numeric DAG audits use compact cycle arrays.
These validate workload representation and simulation invariants, **not numerical
LLM outputs, physical FP8 quantization, or a calibrated hardware timing model**.
The dimension audit checks configured batch/context/head partitions and exact
TP/SP communication groups against Stage 1. Current WG attention pads every
SP rank to `ceil(context/SP)` KV entries; the audit records that padding rather
than claiming validation of ragged/unequal physical KV shards. The SP=7 and
empty-rank cases deliberately probe configurations that may expose unsupported
collective chunk dimensions or generator errors.

Safety and resource limits:

- NoC jobs are serial. A lock excludes another instance of this campaign runner;
  **do not launch other wrapper/simulator jobs concurrently**.
- All outputs are retained. Allow substantial disk space (potentially hundreds
  of GiB). Before each small/full case, the runner requires 15/90 GiB free disk
  and 8/20 GiB available RAM respectively; otherwise it pauses for `--resume`.
- During a case, less than 2 GiB available RAM for five consecutive samples or
  less than 5 GiB free disk triggers a process-group stop and a resource pause.
  These are sampled safeguards, **not an OS-enforced memory quota**.
- Positive-BPP core cases are restricted to 0.5 GiB trace inputs and five million
  predicted packets because that adapter still materializes its DAG. Over-budget
  cases are `BLOCKED`. No full-model positive-BPP run is attempted by default.
- Each case has a 24-hour wall-time limit; set `--case-hours` when creating the
  campaign to change it. No timeout is imposed on the whole campaign.
- Ctrl+C/SIGTERM stops the active worker process group and preserves evidence.
  Resume retries interrupted cases in new folders. Resource-aborted cases are
  also retried on resume. Ordinary failures require `--retry-failed`.
- A still-active prior worker group blocks resume. Fully
  published worker results survive a launcher-only crash without rerunning.
  Code/config/Python/key-package/simulator changes require a new campaign,
  so measurements from different versions are not silently mixed.

Exit codes: `0` all passed, `1` failures/blocked cases, `75` resource pause,
`130` interruption. Review `campaign.json` and each `result.json`, not merely
whether the launcher stopped. Old attempts are never automatically deleted.

### Outstanding-case correction round

After the `robustness_20261015` campaign, run **only** the five failed core cases
and the affected node-level SP=7 and packetization cases:

```bash
systemd-inhibit --what=sleep:idle \
  /home/giulio/venv/wse/bin/python -u wrapper/profiling/validate_outstanding.py \
  --campaign robustness_fixes_20261015
```

This is seven fresh, serial end-to-end runs: `batch_1`, `parallel_1_8_7`,
`parallel_empty_ranks`, `uneven_batch_sp`, `multicast_sp`, `node_parallel`, and
`node_bpp`. The last case previously passed limited checks but is affected by
the newly discovered AllToAll byte undercount. **No full-model runs are included.**
Small prerequisite tests exercise FP16/FP8 chunk contents, remainder and empty
chunks, empty-rank metadata, collective synchronization, and exact byte oracles.
Use `--list` to inspect the scope without launching anything.

New outputs go under `wrapper/run/robustness_fixes_20261015__<case>__a01/`.
The previous campaign is never overwritten; its frozen source fingerprints
correctly prevent resuming it after these code changes. Progress and per-stage
resources are under `wrapper/profiling/robustness_fixes_20261015/` as above.
Resume this new round with:

```bash
python wrapper/profiling/validate_outstanding.py --resume robustness_fixes_20261015
# Add --retry-failed to retry failures into new attempt folders.
```

The core AllReduce now partitions its last axis into exactly one chunk per
group member, retaining all remainder elements and zero-width chunks. Empty DP
ranks retain mapped empty tensor outputs and synchronization, without arithmetic
or memory instructions. The node adapter retains its coarse aggregate-flow
timing model but computes exact per-rank ring bytes and no longer subtracts
AllToAll self-shares twice (WG's network bytes already exclude local traffic). Its new
`adapter/*.dag.transfers.jsonl` ledger records bytes and packet counts per
logical transfer (not per packet). `validation/node_source_audit.json` reconciles
this ledger against source dimensions and actual DAG packets, including bpp=0.
Core coverage audits now calculate unequal-chunk reads/writes/communication
separately rather than assuming identical byte totals for every rank.

### Remaining regression round (20 cases)

From the workspace root, launch the remaining plan with:

```bash
systemd-inhibit --what=sleep:idle \
  /home/giulio/venv/wse/bin/python -u wrapper/profiling/validate_remaining.py \
  --campaign remaining_20261016
```

The default matrix runs three node byte-accounting regressions, nine small core
interaction/scope checks, five iteration-10 checks, then three full-model core
regressions (baseline, uneven SP=7, empty DP ranks). Full runs require their
relevant small cases to pass. Optional full FP8/multicast/iteration-10 extensions
are not included. The original 41-case and seven-case launchers are unchanged
in scope; this entry point cannot resume campaigns belonging to those plans.

Iteration-10 cases use `decode_last`, length 11 and simplified generation;
one additional case explicitly selects `decode10` from a complete length-12
generation. Model-layer selection remains independent of decode iteration.

Preview without launching: `python wrapper/profiling/validate_remaining.py --list`.
Use `--suite small` for only the 17 targeted checks, or `--only F2_full_uneven`
for that full case plus its small prerequisites. A subset is frozen at creation;
resuming it does not append the other cases.

Results and one-second memory/runtime profiling go under
`wrapper/profiling/remaining_20261016/`; each attempt has its own
`wrapper/run/remaining_20261016__<case>__aNN/<level>/` folder. Existing outputs are
never overwritten. The same resource limits, serial lock, packetization
preflight and interruption handling apply as above.

```bash
systemd-inhibit --what=sleep:idle \
  /home/giulio/venv/wse/bin/python -u wrapper/profiling/validate_remaining.py \
  --resume remaining_20261016
# Add --retry-failed to retry failed/blocked cases into new attempt folders.
```

Do not modify source files during the campaign or run another wrapper/simulator
job concurrently. Use tmux if the terminal may be closed; `systemd-inhibit`
prevents sleep, not termination when a terminal closes.

## Running each step individually

Every stage also works standalone, from its own repo. Paths below are relative
to the repos' parent folder (`DEV/`) and show the **defaults** (no extra flags):

| step | command | reads (inputs) | writes (outputs) |
|---|---|---|---|
| WSE WG | `cd wse-workload-generator`<br>`python -m src.generate_nodes --model_config configs/deepseekv3.json --system_config configs/system.json --bsz 8 --prefill_len 32 --decode_len 10 --dtype fp16 --outdir ./output` | `wse-workload-generator/configs/system.json`<br>`wse-workload-generator/configs/deepseekv3.json` | `wse-workload-generator/output/nodes/{prefill,decode}/*.csv`<br>`wse-workload-generator/output/graph/*.csv`<br>`wse-workload-generator/output/footprint.json` |
| Mapper | `cd integration`<br>`python topology_mapper.py` | `wse-workload-generator/configs/system.json` | `integration/mapping.csv` (WSE node → node of `Mesh <cols> <rows>`; pass it as `TraceProtocol`'s second argument) |
| Adapter | `cd integration`<br>`python node_schedule.py --iter decode0` | `wse-workload-generator/output/nodes/decode/*.csv`<br>`wse-workload-generator/output/graph/*.csv` | `integration/dag/wafer{num_nodes}_{iter}.dag` |
| Mapping optimizer | `cd integration`<br>`python mapping_optimizer.py` | `integration/dag/wafer56_decode0.dag` (default matches the adapter's standalone output)<br>`wse-workload-generator/configs/system.json` | `integration/results/map_opt/mapping.json`<br>`integration/results/map_opt/mapping.svg` |
| NoC sim | `cd noc-simulator`<br>`cmake --build build --config Release`<br>Windows: `.\build\Release\simulator.exe --config config.txt --data data --results-dir results\run1`<br>Linux: `./build/simulator --config config.txt --data data --results-dir results/run1` | a config file passed with `--config` (its graph line is the mesh, e.g. `Mesh 8 7`, and its `TraceProtocol` line at the DAG and mapping, e.g. `../../integration/dag/wafer56_decode0.dag ../../integration/mapping.csv`; relative paths resolve against `--data`) | `noc-simulator/results/run1/`: `statistics_*`, `trace_timing_*`, `heatmap_*`, `logs/`, graph dump, + a copy of the `config.txt` used |
| **Wrapper** | `cd wrapper`<br>`python run.py --config config.toml` | `wrapper/config.toml`<br>`wse-workload-generator/configs/<model>.json` (model config stays in the WG repo) | `wrapper/run/{model}_{iter}_{moe_comm}_bpp{B}/<level>/` with one subfolder per stage (`wse_wg/`, `map_opt/`, `mapper/`, `adapter/`, `noc_sim/`) — see Layout below |

## Layout

```
wrapper/
├── config.toml            # the single config (all legal values in comments)
├── run.py                 # the runner
├── examples/              # ready-made configs (decode alltoall/allgather, prefill, llama3)
└── run/<model>_<iter>_<moe_comm>_bpp<B>/     # one folder per run  [gitignored]
    ├── node_level/                 # [run].level picks ONE of the two subfolders
    │   └── (same stage subfolders as core_level, minus traces)
    └── core_level/
        ├── wse_wg/in/system.json   # input assembled by the wrapper
        ├── wse_wg/out/             # nodes/, graph/, traces/, footprint.json
        │   └── .wrapper_generation_manifest.json  # exact reusable-input provenance
        ├── adapter/*.dag           # dependency DAG for the TraceProtocol
        ├── map_opt/                # optimized node/core map + SVG
        ├── mapper/mapping.csv      # unit -> node of the simulator's Mesh <cols> <rows>
        ├── noc_sim/in/config.txt   # the sim config used
        ├── noc_sim/out/            # statistics_*, trace_timing_*, trace_validation_*, heatmap_*, logs/
        └── wrapper.log             # append-only, live console transcript
```

Same parameter tuple ⇒ same folder ⇒ previous stage artifacts are **cleared
before execution** (`bsz`/lengths are not in the folder name — set `run.name` to
keep two variants apart). Explicit skip settings preserve only the artifact
trees they are meant to reuse, while `wrapper.log` remains append-only. The
provenance manifest prevents `skip_generation=true` from silently reusing a
different variant even when two configurations resolve to the same folder.

## Notes & current limits

- [Node-level validation](profiling/node_level_validation.md): fresh full-model decode,
  reuse/cleanup checks and preservation of the existing core-level outputs.
- **core_level restrictions** (WG stage-2 envelope, enforced at config
  validation): `iteration` must be decode* (stage 2 hardcodes `nodes/decode/`
  input paths and asserts `seqlen_q == 1`); `model_config` must be
  `deepseekv3` (llama3 core-level tracing is broken — MHALayer);
  `parallelism.decode.moe_comm` must be alltoall|multicast (core-level
  AllGather is `NotImplementedError`). `dtype = "fp8"` is accepted (stage-2
  CLI supports it) but unverified at core level.
- **core_level DAG scale**: set `core_level.trace_layers` (default `"decode10"`)
  to `"all"` or a comma-separated list of WG uid prefixes. Use one
  representative layer for end-to-end validation. A measured bsz=8 all-layer
  run produced 228.8 million trace instructions and 14.22 GiB of CSVs. For
  `bytes_per_packet = 0`, `trace_schedule` performs a two-pass,
  one-core-at-a-time conversion and spools operations, dependencies, and barrier
  contributions to disk; packetized runs retain the legacy in-memory path. This
  removes the adapter's whole-model RAM expansion. The measured all-layer DAG
  was 11.70 GiB; NoC simulation peaked at 56.63 GiB RSS on a 62.43-GiB RAM
  machine, leaving 2.14 GiB available. `core_level.max_trace_gib` (default
  1 GiB) remains a preflight input-size gate, not a RAM limit. See
  `profiling/memory_report.md` before larger runs or NoC sweeps. The streaming adapter creates hidden
  `.trace_schedule_*` spools beside the requested DAG and atomically replaces the
  final output only after success; reserve several times the expected DAG size
  as temporary disk space. Normal exits clean the spools, while a hard machine
  stop may require removing a leftover spool directory manually.
- **large-run validation**: TraceProtocol audits its already-resident integer
  dependency graph after the run and writes `trace_validation_*`; the wrapper
  then compares DAG `OP` records with `trace_timing_*` sequentially and counts
  `DEP` edges without retaining them. The optional zero-latency ASAP lower bound
  is omitted in this bounded-memory mode. On the measured all-layer run, the old
  dictionary validator was OOM-killed near 60.3 GiB RSS; the replacement scanned
  139,470,918 ops and 412,784,897 edges in 185 seconds at 18 MiB peak RSS.
- `num_repeats` > 1 runs each combo that many times (repeat N ≥ 1 gets a
  `_Repeat<N>` filename suffix) — **bit-identical reruns today**, since no
  routing/arbiter uses randomization yet.
- `outdir` (WSE CSVs) defaults to the run-owned `run/<run>/wse_wg/out/` —
  `generate_nodes` **wipes** `<outdir>/nodes` and `<outdir>/graph` on startup.
  Reuse with `skip_generation` is allowed only when the outdir's manifest
  matches the workload/system/model inputs, relevant WG source fingerprints,
  and (at core level) trace iteration/layers and `tiling.json`. Adapter, mapping,
  and NoC knobs are intentionally excluded because they do not affect WSE outputs.
- Prefill at large `bsz × prefill_len` is heavy (single-threaded; ~90 min/node at 2M tokens,
  can exceed 16 GB RAM) — the wrapper warns when > 100k tokens.
- `pp` is fixed to 1 (forced by the generator's own constraints); `ep = num_nodes` is derived.
- `iteration`: `prefill | decode_first | decode_last | decode<N>` (decode<N> needs `simplified_decode=0`).
