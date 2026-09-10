# Wrapper — one config, one command, full flow

Runs the complete WSE WG × NoC integration flow from a single config file:

```
config.toml → validate → system.json → WSE generation → mapper → adapter → NoC sweep → validation summary
```

Nothing in `wse-workload-generator/` or `noc-simulator/` is edited (the NoC
`config.txt` is swapped with backup/restore; the generated `system.json` lives here).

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
streamed to console and to `results\<run>\logs\build.log`), then runs the whole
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
| generate | writes `generated/system.json`, runs `generate_nodes` (streams progress to `results/<run>/logs/generation.log`) | `skip_generation` |
| map | runs `topology_mapper` → `noc-simulator/data/Wafer{num_nodes}` (writes only if changed) | `skip_mapper` |
| adapt | runs `node_schedule` → `generated/wafer{num_nodes}_{iter}.dag` | — |
| noc | auto-builds the simulator if missing/stale, composes `config.txt`, runs every routing × arbiter combo | — |
| validate | per combo: every DEP edge, COMPUTE durations, packet accounting, ASAP bound + summary table | — |

Exit codes: `0` all stages passed; `1` a stage failed (message + log tail); `2` invalid config.

Results land in `results\<run_name>\`: `statistics_*` (headline metrics),
`trace_timing_*` (per-op cycles), `heatmap_*`, the exact `config.txt` used, and
`logs\` (generation / build / simulator output).

## Layout

```
wrapper/
├── config.toml            # the single config (all legal values in comments)
├── run.py                 # the runner
├── examples/              # ready-made configs (decode alltoall/allgather, prefill, llama3)
├── generated/             # scratch: system.json, WSE CSVs (wse_output/), DAGs   [gitignored]
└── results/<run_name>/    # statistics/heatmap/trace_timing per combo + logs/    [gitignored]
```

## Notes & current limits

- `num_repeats` must be 1 (TraceProtocol output names have no repeat index; runs are deterministic anyway).
- `outdir` (WSE CSVs) defaults to the wrapper-owned `generated/wse_output/` —
  `generate_nodes` **wipes** `<outdir>/nodes` and `<outdir>/graph` on startup.
  Point it at `../wse-workload-generator/output` + `skip_generation` to reuse repo CSVs.
- Prefill at large `bsz × prefill_len` is heavy (single-threaded; ~90 min/node at 2M tokens,
  can exceed 16 GB RAM) — the wrapper warns when > 100k tokens.
- `pp` is fixed to 1 (forced by the generator's own constraints); `ep = num_nodes` is derived.
- `iteration`: `prefill | decode_first | decode_last | decode<N>` (decode<N> needs `simplified_decode=0`).
