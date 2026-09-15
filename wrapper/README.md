# Wrapper — one config, one command, full flow

Runs the complete WSE WG × NoC integration flow from a single config file:

```
config.toml → validate → system.json → WSE generation → mapper → adapter → NoC sweep → validation summary
```

Nothing in `wse-workload-generator/` or `noc-simulator/` is edited (the NoC
`config.txt` is swapped with backup/restore; every generated file lives under
`wrapper/run/<run>/`).

## Getting started (from zero)

You need, on the machine:

1. **Python 3.11+** (for `tomllib`)
2. **CMake** (`winget install Kitware.CMake`, or cmake.org — check "add to PATH")
3. **A C++ compiler** — Visual Studio / Build Tools with the
   "Desktop development with C++" workload
4. The three repos side by side under one parent folder:
   `wse-workload-generator/`, `integration/`, `noc-simulator/`, plus this `wrapper/`

Then, from the `wrapper/` folder:

```powershell
cd wrapper
python run.py --config examples\decode_alltoall.toml
```

The **first run builds the simulator for you** (CMake configure + Release build,
streamed to console and to `run\<run>\noc_sim\out\logs\build.log`), then runs the whole
flow. Later runs skip the build unless the exe is missing or the C++ sources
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

## What a run does

| stage | action | skip flag |
|---|---|---|
| validate | checks every config field (iteration validity matrix, `dp×tp×sp = grid product`, enum values, paths) before spending a minute | — |
| generate | writes `run/<run>/wse_wg/in/system.json`, runs `generate_nodes` (streams progress to `run/<run>/noc_sim/out/logs/generation.log`) | `skip_generation` |
| map | runs `topology_mapper` → `run/<run>/mapper/Wafer{num_nodes}` (writes only if changed) | `skip_mapper` |
| adapt | runs `node_schedule` → `run/<run>/adapter/wafer{num_nodes}_{iter}.dag` | — |
| noc | auto-builds the simulator if missing/stale, composes `config.txt` (copy kept in `run/<run>/noc_sim/in/`), runs every routing × arbiter combo | — |
| validate | per combo: every DEP edge, COMPUTE durations, packet accounting, ASAP bound + summary table | — |

Exit codes: `0` all stages passed; `1` a stage failed (message + log tail); `2` invalid config.

Results land in `run\<run>\noc_sim\out\`: `statistics_*` (headline metrics),
`trace_timing_*` (per-op cycles), `heatmap_*`, the exact `config.txt` used, and
`logs\` (generation / build / simulator output).

## Where each stage reads/writes during a wrapper run

`<run>` = `{model}_{iter}_{moe_comm}_bpp{B}` (or `run.name` if set). Paths are
relative to the repos' parent folder (`DEV/`):

| step | reads (inputs) | writes (outputs) |
|---|---|---|
| WSE WG | `wrapper/run/<run>/wse_wg/in/system.json` (assembled by the wrapper from `config.toml`)<br>`wse-workload-generator/configs/<model>.json` (model config stays in the WG repo) | `wrapper/run/<run>/wse_wg/out/nodes/{decode,prefill}/*.csv`<br>`wrapper/run/<run>/wse_wg/out/graph/*.csv`<br>`wrapper/run/<run>/wse_wg/out/footprint.json` |
| Mapper | `wrapper/run/<run>/wse_wg/in/system.json` | `wrapper/run/<run>/mapper/Wafer{num_nodes}` |
| Adapter | `wrapper/run/<run>/wse_wg/out/nodes/<phase>/*.csv` (`<phase>` = `decode` or `prefill`, follows the chosen iteration)<br>`wrapper/run/<run>/wse_wg/out/graph/*.csv` | `wrapper/run/<run>/adapter/wafer{num_nodes}_{iter}[_bpp{B}].dag` |
| NoC sim | `noc-simulator/config.txt` (hardcoded sim path — the wrapper swaps in its composed config with backup/restore; its `Graph` line carries the absolute path of `wrapper/run/<run>/mapper/Wafer{num_nodes}`, its `TraceProtocol` line the DAG `wrapper/run/<run>/adapter/*.dag`) | `wrapper/run/<run>/noc_sim/out/`: `statistics_*`, `trace_timing_*`, `heatmap_*`, graph dump, `logs/`<br>`wrapper/run/<run>/noc_sim/in/config.txt` (traceability copy of the composed config) |

Exceptions: `run.outdir` relocates the whole `wse_wg/out/` folder (e.g. to
reuse repo CSVs with `skip_generation`); `skip_generation` / `skip_mapper`
skip creating the corresponding folders.

## Running each step individually

Every stage also works standalone, from its own repo. Paths below are relative
to the repos' parent folder (`DEV/`) and show the **defaults** (no extra flags):

| step | command | reads (inputs) | writes (outputs) |
|---|---|---|---|
| WSE WG | `cd wse-workload-generator`<br>`python -m src.generate_nodes --model_config configs/deepseekv3.json --system_config configs/system.json --bsz 8 --prefill_len 32 --decode_len 10 --dtype fp16 --outdir ./output` | `wse-workload-generator/configs/system.json`<br>`wse-workload-generator/configs/deepseekv3.json` | `wse-workload-generator/output/nodes/{prefill,decode}/*.csv`<br>`wse-workload-generator/output/graph/*.csv`<br>`wse-workload-generator/output/footprint.json` |
| Mapper | `cd integration`<br>`python topology_mapper.py` | `wse-workload-generator/configs/system.json` | `integration/graphs/Wafer{num_nodes}`<br>(pass `--out ../noc-simulator/data/Wafer{N}` to place it for a standalone sim run) |
| Adapter | `cd integration`<br>`python node_schedule.py --iter decode0` | `wse-workload-generator/output/nodes/decode/*.csv`<br>`wse-workload-generator/output/graph/*.csv` | `integration/dag/wafer{num_nodes}_{iter}.dag` |
| NoC sim | `cd noc-simulator`<br>`cmake --build build --config Release`<br>`.\build\Release\simulator.exe --results-dir results\run1` | `noc-simulator/config.txt` (hardcoded path; its `Graph` line points at the mapper file, e.g. `data/Wafer56`, and `TraceProtocol` line at the DAG, e.g. `../integration/dag/wafer56_decode0.dag`) | `noc-simulator/results/run1/`: `statistics_*`, `trace_timing_*`, `heatmap_*`, `logs/`, graph dump, + a copy of the `config.txt` used |
| **Wrapper** | `cd wrapper`<br>`python run.py --config config.toml` | `wrapper/config.toml`<br>`wse-workload-generator/configs/<model>.json` (model config stays in the WG repo) | `wrapper/run/{model}_{iter}_{moe_comm}_bpp{B}/` with one subfolder per stage (`wse_wg/`, `mapper/`, `adapter/`, `noc_sim/`) — see Layout below |

## Layout

```
wrapper/
├── config.toml            # the single config (all legal values in comments)
├── run.py                 # the runner
├── examples/              # ready-made configs (decode alltoall/allgather, prefill, llama3)
└── run/<model>_<iter>_<moe_comm>_bpp<B>/     # one folder per run  [gitignored]
    ├── wse_wg/in/system.json       # input assembled by the wrapper
    ├── wse_wg/out/                 # WSE WG outdir: nodes/, graph/, footprint.json
    ├── mapper/Wafer{N}             # topology graph (sim reads it via absolute path)
    ├── adapter/*.dag               # dependency DAG for the TraceProtocol
    ├── noc_sim/in/config.txt       # copy of the exact sim config used
    └── noc_sim/out/                # statistics_*, trace_timing_*, heatmap_*, logs/
```

Same parameter tuple ⇒ same folder ⇒ **overwritten** (`bsz`/lengths are not in
the folder name — set `run.name` to keep two variants apart).

## Notes & current limits

- `num_repeats` > 1 runs each combo that many times (repeat N ≥ 1 gets a
  `_Repeat<N>` filename suffix) — **bit-identical reruns today**, since no
  routing/arbiter uses randomization yet.
- `outdir` (WSE CSVs) defaults to the run-owned `run/<run>/wse_wg/out/` —
  `generate_nodes` **wipes** `<outdir>/nodes` and `<outdir>/graph` on startup.
  Point it at `../wse-workload-generator/output` + `skip_generation` to reuse repo CSVs.
- Prefill at large `bsz × prefill_len` is heavy (single-threaded; ~90 min/node at 2M tokens,
  can exceed 16 GB RAM) — the wrapper warns when > 100k tokens.
- `pp` is fixed to 1 (forced by the generator's own constraints); `ep = num_nodes` is derived.
- `iteration`: `prefill | decode_first | decode_last | decode<N>` (decode<N> needs `simplified_decode=0`).
