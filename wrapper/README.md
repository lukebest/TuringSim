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

The wrapper does not edit either source tree at runtime. It temporarily swaps
`noc-simulator/config.txt` with backup/restore, and generated files live under
`wrapper/run/<run>/<level>/`. The repository itself does contain documented,
user-authorized WG correctness/memory fixes and the approved NoC timing-type and
`TraceProtocol` fixes; see `CORE_INTEGRATION_PLAN.md` and `AI_CONTEXT.md`.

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
| map | node_level: `topology_mapper` (with `--mapping` when enabled) → `.../mapper/Wafer{num_nodes}`. core_level: the core-level `topology_mapper` → `.../mapper/Cores{num_nodes×36}` (writes only if changed) | `skip_mapper` |
| noc | auto-builds the simulator if missing/stale, composes `config.txt` (copy kept in `.../noc_sim/in/`), runs every routing × arbiter combo | — |
| validate | per combo: streams the DAG and timing rows in lockstep; checks UIDs, types, endpoints, COMPUTE/BARRIER timing, packet/cycle accounting, and the TraceProtocol dependency audit; memory stays bounded independently of DAG size | — |

Before executing the stages, the wrapper clears artifacts that the new
invocation will replace. `adapter/` and old NoC inputs/results are always cleared;
`wse_wg/`, `map_opt/`, and `mapper/` are retained only when their corresponding
reuse/skip setting requires them. Cleanup is confined to the selected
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
generation, not a `skip_generation` bypass. See [measured savings](tests/memory_report.md).
The matched full DeepSeekv3 decode run used **6.71 GiB** peak RAM with streaming
versus **33.52 GiB** with retained text; all 2,016 core files matched. See the
[full Stage-2 memory investigation](tests/memory_report.md#wse-stage-2-full-model-investigation) for scope,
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

## Where each stage reads/writes during a wrapper run

`<run>` = `{model}_{iter}_{moe_comm}_bpp{B}` (or `run.name` if set). Paths are
relative to the repos' parent folder (`DEV/`):

| step | reads (inputs) | writes (outputs) |
|---|---|---|
| WSE WG | `.../wse_wg/in/system.json` (assembled from `config.toml`)<br>`wse-workload-generator/configs/<model>.json` | `.../wse_wg/out/nodes/{decode,prefill}/*.csv`, `graph/*.csv`, `footprint.json`; core_level also writes the complete `traces/decode/node_*/<iter>/core_*.csv` tree; both write `.wrapper_generation_manifest.json` |
| Adapter | node_level: `.../wse_wg/out/{nodes,graph}/`; core_level: complete `.../wse_wg/out/traces/decode/node_*/<iter>/core_*.csv` tree | node_level: `.../adapter/wafer{num_nodes}_{iter}[_bpp{B}].dag`; core_level: `.../adapter/cores{num_nodes×36}_{iter}[_bpp{B}].dag` |
| Mapping optimizer | `.../adapter/*.dag` (traffic source)<br>`.../wse_wg/in/system.json`<br>`[mapping_opt]` params from `config.toml` | `.../map_opt/mapping.json` + `mapping.svg`; core JSON includes exact baseline/final costs, search statistics and provenance |
| Mapper | `.../wse_wg/in/system.json`<br>`.../map_opt/mapping.json` (when `mapping_opt.enabled`) | node_level: `.../mapper/Wafer{num_nodes}`; core_level: `.../mapper/Cores{num_nodes×36}` |
| NoC sim | `noc-simulator/config.txt` (temporarily composed with absolute graph/DAG paths) | `.../noc_sim/out/`: `statistics_*`, `trace_timing_*`, `heatmap_*`, graph dump, `logs/`<br>`.../noc_sim/in/config.txt` (traceability copy) |

Exceptions: `run.outdir` relocates the whole `wse_wg/out/` folder.
An override inside `wrapper/run/` must stay below the selected run's level
folder; cross-level/cross-run paths, parent folders, and symlink aliases are
rejected before cleanup. Separate external output directories remain supported;
do not share them between fresh runs. `run.name` must be a folder name, not a path.
`skip_generation` requires the colocated provenance manifest from a prior
successful wrapper generation; unverified legacy/repo CSV trees must be
regenerated once before they can be reused. `skip_mapper` / `skip_mapping`
reuse their corresponding artifacts. At core level, reuse verifies input/settings/
source hashes and artifact integrity; graph reuse also verifies the actual topology
against the current mapping. Old placeholder maps or graphs without a
`.mapping_manifest.json` sidecar must be regenerated once with both flags false.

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
python wrapper/tests/validate_core_mapping.py
```

Run from the workspace root using the WG Python environment. This opt-in script
executes alltoall and multicast, each with identity, node-only and hierarchical
placement (bsz 8, decode0, `trace_layers="decode10"`, bpp 0). It generates fresh
workloads once per mode and reuses their identical traces and original generation
logs for the other placements. Every variant gets a uniquely named
`wrapper/run/<validation-name>/core_level/` folder; your normal runs are untouched.
Runs are serial because the simulator config is shared and temporarily swapped.

Evidence/configs, per-stage profiling, one-second memory samples, independent
dependency/hop audits and Stage-1→Stage-2 semantic audits go under a new
`wrapper/profiling/core_mapping_phase6_*/` folder. Hierarchical simulations are
repeated to check byte-identical results. The summary compares packet-hops,
completion cycles, latency, injection delay, deflections and channel loads; only
packet-hop cost is guaranteed not to increase. This is not full-model validation.

To re-audit completed cases and resume an interrupted validation:

```bash
python wrapper/tests/validate_core_mapping.py --output-root wrapper/profiling/<validation-folder> --resume
```

Failed-attempt profiling/logs are archived before retrying their owned run folders.
Do not run another wrapper/simulator validation concurrently.

### Fresh full-model mapping validation (phase 7)

```bash
python wrapper/tests/validate_core_mapping_full.py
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

## Running each step individually

Every stage also works standalone, from its own repo. Paths below are relative
to the repos' parent folder (`DEV/`) and show the **defaults** (no extra flags):

| step | command | reads (inputs) | writes (outputs) |
|---|---|---|---|
| WSE WG | `cd wse-workload-generator`<br>`python -m src.generate_nodes --model_config configs/deepseekv3.json --system_config configs/system.json --bsz 8 --prefill_len 32 --decode_len 10 --dtype fp16 --outdir ./output` | `wse-workload-generator/configs/system.json`<br>`wse-workload-generator/configs/deepseekv3.json` | `wse-workload-generator/output/nodes/{prefill,decode}/*.csv`<br>`wse-workload-generator/output/graph/*.csv`<br>`wse-workload-generator/output/footprint.json` |
| Mapper | `cd integration`<br>`python topology_mapper.py` | `wse-workload-generator/configs/system.json` | `integration/graphs/Wafer{num_nodes}`<br>(pass `--out ../noc-simulator/data/Wafer{N}` to place it for a standalone sim run) |
| Adapter | `cd integration`<br>`python node_schedule.py --iter decode0` | `wse-workload-generator/output/nodes/decode/*.csv`<br>`wse-workload-generator/output/graph/*.csv` | `integration/dag/wafer{num_nodes}_{iter}.dag` |
| Mapping optimizer | `cd integration`<br>`python mapping_optimizer.py` | `integration/dag/wafer56_decode0.dag` (default matches the adapter's standalone output)<br>`wse-workload-generator/configs/system.json` | `integration/results/map_opt/mapping.json`<br>`integration/results/map_opt/mapping.svg` |
| NoC sim | `cd noc-simulator`<br>`cmake --build build --config Release`<br>Windows: `.\build\Release\simulator.exe --results-dir results\run1`<br>Linux: `./build/simulator --results-dir results/run1` | `noc-simulator/config.txt` (hardcoded path; its `Graph` line points at the mapper file, e.g. `data/Wafer56`, and `TraceProtocol` line at the DAG, e.g. `../integration/dag/wafer56_decode0.dag`) | `noc-simulator/results/run1/`: `statistics_*`, `trace_timing_*`, `heatmap_*`, `logs/`, graph dump, + a copy of the `config.txt` used |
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
        ├── mapper/Wafer{N} | Cores{N*36}   # topology graph (sim reads it via absolute path)
        ├── noc_sim/in/config.txt   # copy of the exact sim config used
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

- [Node-level validation](tests/node_level_validation.md): fresh full-model decode,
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
  `tests/memory_report.md` before larger runs or NoC sweeps. The streaming adapter creates hidden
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
