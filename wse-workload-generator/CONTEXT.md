# CONTEXT.md — WSE Workload Generator

> **Comprehensive guide for AI agents and developers to understand this codebase quickly.**
>
> Read this before working on the repo.

---

## 1. What This Repo Does

The **WSE Workload Generator** simulates and analyzes parallelism strategies for large-scale AI models (LLMs) running on **Wafer-Scale Engines (WSE)** — a class of hardware where many processing nodes, each containing multiple cores and memory banks, are interconnected on a single wafer.

The tool takes a **model config** (e.g., DeepSeekv3, Llama3) and a **system config** (parallelism strategy + hardware layout), then produces:

1. **Node-level workload partitions** — CSV files detailing FLOPs, memory reads, and network communication per node for each inference step.
2. **Compute graphs** — dependency DAGs of operations per node, useful for scheduling and analysis.
3. **Core-level traces** — cycle-level instruction traces per core (READ, WRITE, GEMM, COPY, MULTICAST, BARRIER), modeling how computation tiles map to individual cores and memory banks.
4. **Data-movement visualizations** — PNG diagrams showing inter-core and inter-node traffic patterns.

**Maturity note:** the only path that runs end-to-end today is **DeepSeekv3 decode with `moe_comm` = `alltoall` or `multicast`**. The Llama core-level path is broken (see §12), prefill works at node level but cannot be traced, and core-level AllGather is not implemented.

---

## 2. High-Level Architecture: Three-Stage Pipeline

```
┌─────────────────────────────────────────────────────────────────────┐
│  STAGE 1: Node-Level Workload Partitioning                          │
│  src/generate_nodes.py  +  src/node_level/                          │
│                                                                     │
│  Input:  model_config.json  +  system_config.json  +  workload data │
│  Output: output/nodes/<prefill|decode>/node_<N>/<iter>.csv          │
│          output/graph/node_<N>/<iter>.csv   (compute graph)         │
│          output/footprint.json               (HBM memory per node)  │
└──────────────────────────────────┬──────────────────────────────────┘
                                   │ CSV files feed into...
                                   ▼
┌─────────────────────────────────────────────────────────────────────┐
│  STAGE 2: Core-Level Trace Generation                               │
│  src/generate_traces.py  +  src/core_level/                         │
│                                                                     │
│  Input:  output/nodes/  +  output/graph/  +  tiling config          │
│  Output: output/traces/decode/node_<N>/<iter>/core_<C>.csv           │
│          (instruction-level traces per core)                        │
└──────────────────────────────────┬──────────────────────────────────┘
                                   │ trace files feed into...
                                   ▼
┌─────────────────────────────────────────────────────────────────────┐
│  STAGE 3: Data Movement Visualization                               │
│  src/visualize_traces.py  +  src/visualize/                         │
│                                                                     │
│  Input:  output/traces/                                             │
│  Output: output/visuals/<i>_<layer>_<op>.png                       │
│          output/comm_matrices/<i>_<layer>_<op>.csv                 │
│          output/comm_matrices/<i>_<layer>_<op>_core.png            │
│          output/comm_matrices/<i>_<layer>_<op>_node.png            │
│          output/comm_matrices/total_<layer>_<op>.*                 │
└─────────────────────────────────────────────────────────────────────┘
```

---

## 3. Directory Structure

```
wse-workloads/
├── configs/                     # Model & system config (JSON); also a Python package (has __init__.py)
│   ├── deepseekv3.json          # DeepSeekv3 HF config (7168 hidden, 61 layers, 256 experts, MLA)
│   ├── llama3.json              # Llama3 HF config (8192 hidden, 80 layers, GQA)
│   ├── system.json              # Parallelism strategy + wafer grid dimensions
│   └── tiling.json              # Tile sizes for core-level attention ops (see §7.3 — Linear entries are dead)
│
├── scripts/                     # Quick-start shell scripts
│   ├── deepseekv3.sh            # End-to-end DeepSeekv3 workload generation
│   └── llama3.sh                # End-to-end Llama3 workload generation (stage 2 is broken, see §12)
│
├── src/
│   ├── generate_nodes.py        # [ENTRY POINT] Stage 1: Node-level partitioning
│   ├── generate_traces.py       # [ENTRY POINT] Stage 2: Core-level trace generation
│   ├── visualize_traces.py      # [ENTRY POINT] Stage 3: Visualization
│   │
│   ├── node_level/              # Stage 1 library
│   │   ├── generator.py         # Orchestrates prefill/decode iteration loops
│   │   ├── common/
│   │   │   ├── config.py        # SystemConfig: parallelism validation + comm group construction
│   │   │   ├── dist_info.py     # DistInfo: per-rank parallelism metadata, batch↔expert mapping
│   │   │   ├── compute_graph.py # ComputeGraph: DAG of operations with CSV export
│   │   │   ├── tensor.py        # Tensor + view ops (View, Transpose, Slice, Concat, Split)
│   │   │   ├── stats.py         # NodeStats: per-node FLOP/memory/network accounting → CSV
│   │   │   ├── workload.py      # MoEGateModel: expert routing simulation (3 workload models)
│   │   │   ├── logger.py        # Logging setup
│   │   │   └── utils.py         # Formatting helpers (byte_to_str, dtype_to_byte, intceil, etc.)
│   │   ├── layers/              # Node-level layer implementations (symbolic workload)
│   │   │   ├── decode.py        # DSv3DecodeLayer (MLA + MoE/FFN), LlamaDecodeLayer (GQA + FFN), MLABlock (prefill/decode dispatch)
│   │   │   ├── linear.py        # Linear (GEMM): symbolic cost model (FLOPs, memory, HBM reads)
│   │   │   ├── ffn.py           # FFN: up/gate/down projections + optional allreduce (TP)
│   │   │   ├── moe.py           # MoE: gate, dispatch (AG/A2A/MC), expert compute, combine, DP distribute
│   │   │   ├── mha.py           # Standard Multi-Head Attention (GQA)
│   │   │   ├── mha_block.py     # GQABlock: full MHA decode block (Q/K/V/O projections + attention)
│   │   │   ├── mla_naive.py     # MLA "naive" attention (prefill path — computes full attention)
│   │   │   ├── mla_absorb.py    # MLA "absorbed" attention (decode path — weights merged into projections)
│   │   │   ├── mla_naive_block.py  # MLANaiveBlock: Q/KV projections + MLA naive attention
│   │   │   ├── mla_absorb_block.py # MLAAbsorbBlock: absorbed Q/KV + MLA absorb attention
│   │   │   ├── grouped_linear.py   # GroupedLinear: batched GEMM (used for per-head KV projections in MLA)
│   │   │   ├── allreduce.py     # Allreduce: collective communication cost model (network data = vector size)
│   │   │   ├── unicast.py       # Point-to-point communication
│   │   │   ├── multicast.py     # One-to-many communication
│   │   │   ├── dist.py          # Distribution manager: allgather + alltoallv primitives
│   │   │   ├── add.py           # Element-wise addition operation
│   │   │   ├── sum.py           # Sum-reduce over an axis
│   │   │   ├── barrier.py       # Synchronization barrier (stats-only, no compute-graph node)
│   │   │   ├── lmhead.py        # LM Head: final vocabulary projection
│   │   │   └── view.py          # (empty — View ops are in common/tensor.py)
│   │   ├── models/              # Model definitions
│   │   │   ├── model.py         # Base Model class + build_model() factory + arch registry
│   │   │   ├── dsv3.py          # DeepSeekv3: 3 dense + 58 MoE layers, MLA attention
│   │   │   └── llama.py         # Llama: all dense layers, GQA attention
│   │   └── tests/               # Unit tests for node-level layers
│   │
│   ├── core_level/              # Stage 2 library
│   │   ├── common/
│   │   │   ├── wafer.py         # Wafer/Core/MemoryBank: hardware topology + instruction emission
│   │   │   ├── graph.py         # Graph: loads compute-graph CSVs, builds cross-node DAG, topological sort
│   │   │   ├── tensor.py        # Tensor: multi-dim array with FRACTAL_Z memory mapping + tiling
│   │   │   ├── tile.py          # Tile: sub-tensor view with physical address resolution + tiling config loader
│   │   │   ├── isa.py           # InstructionSet: READ/WRITE/GEMM/ADD/COPY/MULTICAST/BARRIER ISA
│   │   │   └── stats.py         # Stats: per-core reads/writes/FLOPs tracking + logging
│   │   ├── layers/              # Core-level layer implementations (produces instruction traces)
│   │   │   ├── linear.py        # LinearLayer: tile GEMM → TileGemmOp with split-K reduce + autotiler
│   │   │   ├── grouped_linear.py # GroupedLinearLayer: batched GEMM tiling
│   │   │   ├── mha.py           # MHALayer: self-attention tiling (Q×KV → softmax → ×V per tile) — BROKEN, see §12
│   │   │   ├── mla.py           # MLALayer: MLA attention tiling (Q×KV_absorbed)
│   │   │   ├── allreduce.py     # AllreduceLayer: ring allreduce trace generation
│   │   │   ├── alltoallv.py     # AlltoAllv: irregular all-to-all communication
│   │   │   ├── unicast.py       # UnicastLayer: point-to-point COPY instructions
│   │   │   ├── multicast.py     # MulticastLayer: one-to-many MULTICAST instructions
│   │   │   ├── reduce.py        # TileReduceOp + Sum: element-wise reduction of partial results (split-K, attention)
│   │   │   ├── barrier.py       # Barrier: cross-core synchronization barrier
│   │   │   ├── concat.py        # Concat: tensor concatenation (metadata op)
│   │   │   ├── slice.py         # Slice: tensor slicing (metadata op)
│   │   │   ├── split.py         # Split: tensor splitting (metadata op)
│   │   │   ├── transpose.py     # Transpose: tensor transpose (metadata op)
│   │   │   ├── view.py          # View: tensor reshape (metadata op)
│   │   │   └── remap.py         # Remap: tensor memory remapping (metadata op, see §12)
│   │   └── tests/               # Unit tests for core-level layers
│   │
│   └── visualize/               # Stage 3 library
│       ├── draw_wafer.py        # DrawWafer: wafer grid rendering + traffic arrow drawing + comm matrix heatmaps
│       └── visualize_linear.py  # Standalone dev/demo script for a single LinearLayer (not part of the pipeline)
│
├── data/
│   └── workload/
│       └── bincounts.json       # Empirical MMLU expert routing distribution (required by empirical_mmlu workload model);
│                                # 58 keys ("0".."57", one per DSv3 MoE layer) × 256 float token counts (one per expert)
│
├── output/                      # Generated output (created at runtime; nodes/ and graph/ are wiped by generate_nodes.py)
│   ├── nodes/                   # Node-level CSVs (prefill/ and decode/ subdirs)
│   ├── graph/                   # Compute graph CSVs
│   ├── traces/                  # Core-level instruction trace CSVs
│   ├── visuals/                 # Traffic visualization PNGs
│   └── comm_matrices/           # Communication matrix CSVs + heatmap PNGs
│
├── logs/                        # Runtime logs (gitignored, NOT created by the code — must mkdir manually, see §9)
│   └── core_level/              # Per-node core-level stats logs (must also be created manually)
│
├── setup.py                     # Package setup (numpy, matplotlib, networkx)
├── README.md                    # Quick-start guide
└── CONTEXT.md                   # This file
```

---

## 4. Key Concepts

### 4.1 Two-Level Simulation Hierarchy

| Level | What It Models | Output Granularity |
|-------|---------------|-------------------|
| **Node-Level** (`src/node_level/`) | Symbolic workload: FLOPs, HBM reads, network bytes per operation on each node | One CSV row per operation per node per iteration |
| **Core-Level** (`src/core_level/`) | Instruction traces: each operation is tiled across cores and memory banks, producing READ/WRITE/GEMM/COPY/MULTICAST/BARRIER instructions | One instruction trace line per core per iteration |

The node-level decides **what work exists**. The core-level decides **how that work maps to hardware**.

### 4.2 Parallelism Strategies

The `SystemConfig` in [configs/system.json](configs/system.json) defines seven parallelism dimensions:

| Symbol | Name | Meaning |
|--------|------|---------|
| `dp_attn` | Data Parallel (Attention) | Batch split across attention layers |
| `dp_ffn` | Data Parallel (FFN) | Batch split across FFN layers (currently unsupported: must be 1) |
| `tp_attn` | Tensor Parallel (Attention) | Weight matrix split across attention layers |
| `tp_ffn` | Tensor Parallel (FFN) | Weight matrix split across FFN layers |
| `pp` | Pipeline Parallel | Layers split across pipeline stages |
| `sp` | Sequence Parallel | KV-cache split across nodes |
| `ep` | Expert Parallel | Experts distributed across nodes (MoE only) |
| `n_redundant_shared_exp` | Redundant Shared Experts | Number of nodes that hold a full copy of the shared expert (reduces communication) |

**Constraints enforced by `SystemConfig.construct()` and `from_json()`:**
- `num_nodes == dp_attn × tp_attn × sp × pp` (attention blocks)
- `num_nodes == dp_ffn × tp_ffn × ep × pp` (FFN blocks)
- `num_nodes == node_grid[0] × node_grid[1]` (checked in `from_json()`)
- Every parallelism degree must divide `num_nodes` evenly
- `dp_ffn` must be 1 (not supported)
- If `ep > 1`, then `dp_ffn` and `tp_ffn` must both be 1
- Either full EP or full TP: `ep == num_nodes` or `tp_ffn == num_nodes`
- If `tp_ffn == num_nodes` (full TP), `n_redundant_shared_exp` must be 1
- Batch size must be ≥ `dp_attn` (stated requirement — the enforcing asserts are commented out in `model.py` and `dist_info.py`)

### 4.3 Communication Groups

The function `get_comm_groups()` in [src/node_level/common/config.py](src/node_level/common/config.py) builds hierarchical communication groups via a mixed-radix rank decomposition (dict order = nesting order, first key = innermost/fastest-varying rank dimension). Three hierarchies are built:

- **attention**: `tp_attn → sp → dp_attn → pp`
- **FFN**: `tp_ffn → ep → dp_ffn → pp`
- **dense** (dense layers + LM head): `tp_dense(= tp_attn × sp) → dp_attn → pp` — TP and SP are folded into one TP degree

For example, with 8 nodes and `tp=4, sp=2`:

```
rank 0: tp_group=[0,1,2,3], sp_group=[0,4]
rank 1: tp_group=[0,1,2,3], sp_group=[1,5]
...
```

Each node belongs to multiple communication groups simultaneously — one per parallelism dimension.

### 4.4 MoE (Mixture of Experts) Communication

Three communication modes for expert dispatch/combine (configured via `moe_comm`):

| Mode | Dispatch | Combine | Node-level | Core-level | When to Use |
|------|----------|---------|------------|------------|-------------|
| `alltoall` | Alltoallv (irregular) | Alltoallv (irregular) | ✅ | ✅ | Default; most network-efficient |
| `allgather` | Allgather (redundant) | Allgather (redundant) | ✅ | ❌ (`NotImplementedError`) | Simplifies index calculations |
| `multicast` | Multicast (selective send) | Unicast (point-to-point) | ✅ | ✅ | Alternative approach |

### 4.5 MoE Workload Models

Three models for how tokens are distributed across experts (in [src/node_level/common/workload.py](src/node_level/common/workload.py)):

| Model | Description |
|-------|-------------|
| `identical` | Every expert receives an identical number of tokens (perfectly balanced routing) |
| `uniform` | Every expert has equal routing probability (`1/n_routed_experts`); each token picks its experts uniformly at random |
| `empirical_mmlu` | Per-expert routing probabilities derived from real MMLU inference token counts (requires `data/workload/bincounts.json`) |

Notes:
- Sampling uses `torch.multinomial` (8 experts per token, without replacement); seeds are fixed at import (`np.random.seed(42)`, `torch.manual_seed(42)`), so routings are deterministic across runs.
- Routings are sampled **once per iteration** and shared by all rank-models through a process-global singleton — this is what makes per-node dispatch/combine matrices mutually consistent.
- For `empirical_mmlu`, the gate model indexes `bincounts.json` by the *enumeration index* of the MoE layer ids passed at construction (`"0"` for `decode3_moe`, …, `"57"` for `decode60_moe`); callers must pass MoE layer ids in model order.

### 4.6 Memory Mapping: FRACTAL_Z Layout

In the core-level, tensors are mapped to memory banks using a round-robin (FRACTAL_Z) layout. A tensor of dimensions `[M, K]` with tile size `[Tm, Tk]` is divided into tiles; tiles are enumerated **row-major** and assigned to banks sequentially, starting at `addr_offset` (default 0) and wrapping around when banks are exhausted. Edge tiles are clipped. This is implemented in `Tensor.map_to_memory()` in [src/core_level/common/tensor.py](src/core_level/common/tensor.py); `get_physical_address(index_range)` resolves any logical sub-range to per-bank byte counts and is the source of every READ/WRITE/COPY size in the traces.

### 4.7 Instruction Set Architecture (ISA)

The core-level emits a custom ISA defined in [src/core_level/common/isa.py](src/core_level/common/isa.py):

| Opcode | Args | Purpose |
|--------|------|---------|
| `READ` | bank_id, size | Read data from memory bank to core |
| `WRITE` | bank_id, size | Write data from core to memory bank |
| `GEMM` | M, K, N | Matrix multiplication on a core |
| `ADD` | dims... | Element-wise addition |
| `COPY` | src_bank, dst_bank, size | Bank-to-bank data copy |
| `MULTICAST` | src_bank, dst_banks..., size | One-to-many bank-to-bank data copy |
| `BARRIER` | hash | Synchronization barrier across cores |

Rendered trace line format:

```
<global_id> <OPCODE> <args...> [dep_ids]\t\t;<comment>
```

- Each tile-op numbers its own instructions contiguously from 0 (`local_id`, with `local_deps` pointing at producer instructions *within the same op*); `Core.add_instruction()` rebases them to core-wide global ids on append. Cross-op ordering is expressed only via BARRIERs, never deps.
- **The comment field carries the op uid** (e.g. `decode10_attn_absorb_wo`) — it is load-bearing: `Wafer.load_traces(filter_by_uid=...)` and the whole visualization stage filter on it.
- Bank ids in instructions are global (`node_id × num_banks_per_node + local_id`).

### 4.8 Cost Model Conventions

Node-level (`output/nodes/.../*.csv`):

- `num_ops` is in **MACs**, not FLOPs (multiply by 2 for FLOPs).
- `hbm_reads` counts **weights + KV-cache reads only** — activation traffic is not modeled at node level.
- `network_data` is **send-side** bytes per node. Simplifications: Allreduce = 1× tensor per node (not the ring 2(N−1)/N factor); Multicast = 1× tensor regardless of destination count; Unicast with src == dst = 0.
- Element-wise ops (`Add`, `Sum`) and activations (`silu`, the gate×up multiply) are **zero-cost** at node level.
- MoE experts with **zero routed tokens are skipped entirely** — no FLOPs and no weight reads — so routing imbalance from `empirical_mmlu` shows up as real per-node asymmetry.
- Attention `hbm_reads` = the full (local shard of the) KV cache per decode step; MLA's latent cache is `kv_lora_rank + qk_rope_head_dim = 576` values/token vs. `n_heads × (qk_head_dim + v_head_dim)` for naive — the MLA memory saving is captured.

Core-level (`Stats`, logged to `logs/core_level/node<N>.log`):

- Tracks `reads`/`writes`/`copy`/`multicast` bytes plus **per-core cube FLOPs** (GEMM) and **vector FLOPs** (ADD).
- `cube_occupancy = avg/max` per-core cube FLOPs (load-balance metric, 1.0 = perfect); `memory_overhead = (reads+writes) / expected(reads+writes)` (redundant-traffic metric).
- Communication ops (Unicast/Multicast/Allreduce/AlltoAllv) are all executed on **core 0 of the source node** (a DMA-engine abstraction); COPY instructions carry no deps and are ordered purely by barriers.

---

## 5. Model Support

### 5.1 DeepSeekv3 ([src/node_level/models/dsv3.py](src/node_level/models/dsv3.py))

- **Architecture**: 61 layers (3 dense + 58 MoE), 7168 hidden size, 128 attention heads
- **Attention**: MLA (Multi-Head Latent Attention) — uses `q_lora_rank=1536`, `kv_lora_rank=512`
  - **Prefill**: MLA-naive (full QKV computation with separate KV cache)
  - **Decode**: MLA-absorb (weights for KV projections absorbed into Q projections for efficiency). Absorbed per-head projections are `GroupedLinear` ops: `wkv_b1` (qk_nope 128 → kv_lora 512, i.e. absorbed W_UK) and `wkv_b2` (kv_lora 512 → v 128, i.e. absorbed W_UV). Latent KV cache = `kv_lora_rank + qk_rope_head_dim` = 512 + 64 values/token.
- **Layer ids are named `decode<l>` in both phases** — a single `DSv3DecodeLayer` class serves prefill and decode; its `MLABlock` dispatches to the naive (ctx_len == 0) or absorb block at forward time. This is why `--layers decode10` works for either phase (and why stage 2 gets away with hardcoded `decode` paths).
- **MoE**: 256 routed experts, 8 experts per token, 1 shared expert
- **Head dimensions**: `qk_nope_head_dim=128`, `qk_rope_head_dim=64`, `v_head_dim=128`
- Op uid convention: `decode<L>_attn_<naive|absorb>_<op>` and `decode<L>_<moe|dense>_<op>` — these names are what `configs/tiling.json` wildcards and `visualize_traces.py`'s hardcoded op lists match against.

### 5.2 Llama3 ([src/node_level/models/llama.py](src/node_level/models/llama.py))

- **Architecture**: 80 dense layers, 8192 hidden size, 64 attention heads, 8 KV heads (GQA)
- **Attention**: Standard GQA (Grouped Query Attention) via `GQABlock`
- **FFN**: All dense (no MoE) — the MoE-specific `system.json` settings (`ep`, `moe_comm`, `expert_workload_model`) are parsed but never used on this path
- **Core-level tracing is broken for Llama** (MHALayer, see §12).

---

## 6. Data Flow: Node-Level Details

### 6.1 Entry Point: `generate_nodes.py`

```
1. Parse args (model, system, batch size, sequence lengths, dtype, etc.)
2. Load model_config JSON
3. Delete (shutil.rmtree) and recreate output/nodes and output/graph — every run starts clean
4. For each mode (prefill, decode, controlled by `--only_prefill`/`--only_decode` flags):
   a. Load SystemConfig from system.json for that mode
   b. For each node (rank): build the model via build_model() factory
   c. Generator.prefill()/decode() drives the simulation: for each node it
      resets the compute graph, creates a Tensor("queries") as input, and
      calls model.forward(queries, ctx_len, iter_id)
   d. The forward pass records stats in NodeStats
   e. Write stats to CSV: output/nodes/<mode>/node_<N>/<iter>.csv
   f. Write compute graph to: output/graph/node_<N>/<iter>.csv
   g. (Decode only) Compute HBM memory footprints for all nodes → output/footprint.json
```

Iteration numbering: `Generator.decode()` passes 1-based `iter_id` to `forward()`, and `Model.forward()` writes files named `decode{iter_id-1}.csv` — **files are 0-based**, so `decode0.csv` is the first decode iteration (this is what `--iter decode0` refers to in stage 2). With `simplified_decode`, only iterations 0 and `decode_len-1` run, with `ctx_len = prefill_len + i` for each.

### 6.2 Model Forward Pass

The `Model.forward()` method (in [src/node_level/models/model.py](src/node_level/models/model.py)):
1. Calls `dist_info.batch_mapping(bsz)` (batch → DP-rank and batch → shared-expert-copy maps)
2. Calls `new_iter()` which resets the **tensor registry** (compute graph is reset separately by `Generator`) and samples MoE routings via `MoEGateModel.new_iter()` (MoE models only; cached per iteration and shared across ranks)
3. Slices the input to local batch IDs (`Slice` on the full-batch `queries` tensor)
4. Iterates through layers, calling `layer.forward(x, ctx_len, stats)`
5. Each layer records its FLOPs, HBM reads, and network data in `NodeStats`
6. Writes stats to CSV and dumps compute graph to CSV

### 6.3 Decode Layer Structure (DeepSeekv3)

```
DSv3DecodeLayer.forward(x):
  ├── MLABlock.forward(x):           # Attention
  │   ├── [prefill] MLANaiveBlock    # Full QKV computation + naive attention
  │   └── [decode]  MLAAbsorbBlock   # Absorbed KV projections + absorbed attention
  └── MoE.forward(x) or FFN.forward(x):  # FFN
      ├── [MoE]
      │   ├── Gate: Linear(x → n_experts)          # Expert routing scores
      │   ├── Dispatch (AG/A2A/MC)                  # Send tokens to expert nodes
      │   ├── Expert compute: FFN per expert        # Skipped for zero-token experts
      │   ├── Combine (AG/A2A/MC)                   # Send results back
      │   ├── Weighted sum of expert outputs        # Sum over 8 experts + shared
      │   └── DP distribute (multicast within DP cluster)
      └── [Dense FFN]
          ├── up/gate projections
          ├── SiLU activation (modeled as zero-cost element-wise Add)
          ├── down projection
          └── TP allreduce (if tp > 1)
```

Attention-block comm pattern (both GQA and MLA): SP-allreduce on the attention output, then TP-allreduce after the output projection.

---

## 7. Data Flow: Core-Level Details

### 7.1 Entry Point: `generate_traces.py`

```
1. Parse args (system config, layers, iteration, dtype)
2. Derive mode from --iter ("decode*" → decode); read node_grid/core_grid
   from that mode's section of system.json; create Wafer object
3. Load compute graph from output/graph/ (all nodes merged into one
   cross-node networkx DAG; validated: single root "queries" per node,
   full reachability, acyclic)
4. For each node:
   a. Read node-level CSV (output/nodes/decode/node_<N>/<iter>.csv — decode hardcoded)
   b. For each operation row, REGISTER the corresponding core-level layer
      in layer_attrs[node_id][uid] = {type, attrs} (deferred — nothing is
      instantiated during the CSV scan):
      - Linear → LinearLayer            (tile_size=None → always autotiled)
      - GroupedLinear → GroupedLinearLayer (tile_size=None → always autotiled)
      - MLAAbsorbAttention → MLALayer   (tile sizes from tiling.json: MLAQ/MLAKV)
      - SelfAttention → MHALayer        (tile sizes from tiling.json: MHAQ/MHAKV; BROKEN, see §12)
      - Multicast → MulticastLayer
      - Unicast → UnicastLayer
      - AllReduce → AllreduceLayer
      - AlltoAll → AlltoAllv
      - Sum → Sum (from reduce.py)
      - Add → AddLayer (tiled READ/ADD/WRITE; singleton-only shape views preserve input mappings)
      - Barrier → scheduling gate (stats-only rows, not tensor-graph operations)
      - View/Split/Transpose/Concat/Slice → metadata layers (no instructions emitted)
      - AllGather or any unknown operation → NotImplementedError with
        operation, UID, node, iteration, and source CSV context; fail during
        registration, before layer mapping/export. Layer filtering occurs
        first, so unsupported operations outside the selection stay excluded.
      The CSV "Dimensions" column is the stage-1→2 contract, with a different
      mini-format per op type (e.g. "[M, K] x [K, N] -> [M, N]" for Linear,
      "dims -> axis -> start:end" for Slice, "..., PE: [...]" for MLA).
5. Build a temporary synchronization overlay on the tensor DAG. Stage-1
   Barrier rows join all selected operations before each local CSV boundary
   and gate those after it, without chaining ordinary operations within a
   phase. Bind by (uid, sorted node group, occurrence); validate complete
   participant rows and acyclic ordering before emitting instructions.
   Walk this augmented DAG in topological order; instantiate each registered layer —
   instruction emission happens during layer __init__
   At each Stage-1 gate, emit one shared-hash BARRIER on ALL cores of the
   declared participating nodes, including idle cores. Disjoint groups with
   the same UID remain separate; repeated gates retain occurrence ordering.
   The overlay is released before mapping. Tensor lifetime accounting still
   uses only the original tensor graph; node export also waits for pending
   gates, including trailing gates on nodes with no further instructions.
6. Insert cross-layer barriers between instruction-producing layers during
   the topological traversal: before each such layer, a Barrier spanning
   ALL cores of that node (tracked per node). NOTE: MHALayer is missing
   from the instruction-producing set (see §12).
7. Finalize all core traces: output/traces/decode/node_<N>/<iter>/core_<C>.csv
```

**Buffered output update (2026-10-08):** Stage 2 defaults to `--trace_storage stream`.
`Core.add_instruction()` renders the same instructions but sends each line to
`common/trace_writer.py`, rather than retaining it in `Core.traces`. A shared
LRU cache holds at most 64 binary handles with 64-KiB buffers (4 MiB capacity),
reopening evicted files in append mode. Per-core IDs/dependencies, tiling,
barriers and tensor lifetime are unchanged. Completed nodes close their files;
idle cores receive empty files. The entire tree is staged under the actual
`outdir` and published only after all nodes and file closes succeed; handled
failures retain any old completed tree but invalidate its wrapper certificate.
Hard kills can leave hidden staging/backup directories, and replacement needs
space for old plus new traces. Publication is not a power-loss durability
guarantee. `--trace_storage memory` retains the comparison path; ordinary
`Wafer(...)` stays in-memory, and streamed `get_traces()` raises instead of
returning an empty result. Tensor-name history is not optimized by this change.
Paired decode10 alltoall/multicast runs produced byte-identical traces, adapter
DAGs and NoC outputs; see `../wrapper/tests/memory_report.md` for resource measurements.
The fresh full DeepSeekv3 alltoall `decode0` pair (all 61 layers plus LM head,
bsz=8, fp16, 56 nodes / 2,016 cores) also produced identical core traces and
node statistics: peak RSS **33.521 → 6.710 GiB**, wall **2h26m40s → 2h12m04s**.
These are measured native processes, not an object-size subtraction. The timing
is one unpinned pair, not a guaranteed speedup. Detailed allocation profiling:
[the consolidated memory report](../wrapper/tests/memory_report.md#wse-stage-2-full-model-investigation).

**Incremental registration update (2026-10-09):** Each selected operation now
uses `TensorRegistry.track_registrations()` around construction/statistics.
Successful registrations record only new names, including private tensors
and implicitly created collective-peer tensors. Drops during capture remember
preexisting names so drop/recreation does not incorrectly reset a birth layer.
After the unchanged consumer/layer-completion sweep, `take_surviving()` consumes
only captured names still in the registry. The two full-registry snapshots per
operation are gone; the layer-completion sweep itself remains. Exceptions
detach the capture, nesting is rejected, and a reset invalidates an active
capture. No tensor objects are retained by the tracker. Tensor lifetimes,
canary warnings, trace IDs/dependencies, banks and byte counts are unchanged.
History/canary compaction, integer-product and DEBUG optimizations are not part
of this change. Measurements and validation are recorded in
[`wrapper/tests/memory_report.md`](../wrapper/tests/memory_report.md).
Full DSv3 bsz=8 Stage-2 replay: **51m17.71s**, **6.686 GiB peak RSS**, versus
the historical streaming reference's 2h12m04s / 6.710 GiB. All 2,016 traces
and 56 node-stat files were byte-identical; zero warnings/canaries. The full
reference was unpinned and the candidate CPU-0-affined, so timing is not a
tightly controlled A/B measurement.

### 7.2 Layer → Tile → Instruction Flow

Using `LinearLayer` as an example:

```
LinearLayer.__init__(dims=[M,K,N], tile_size=[Tm,Tk,Tn]):
  1. Load input/output tensors from compute graph (must already be memory-mapped);
     create the weight tensor (uid "<node>:<uid>_weight")
  2. create_tiles():
     - Map input tensor to memory (FRACTAL_Z, tile [Tm,Tk])
     - Map weight tensor to memory (FRACTAL_Z, tile [Tk,Tn])
     - Map output tensor to memory (FRACTAL_Z, tile [Tm,Tn])
     - If K > Tk (split-K): create partial sum tensors, colocated with each
       producing core's bank (addr_offset = core_id)
  3. create_ops():
     - For each (m,k,n) tile triple: create TileGemmOp(input_tile, weight_tile, out_tile)
     - If split-K: also create TileReduceOp per (m,n)
  4. map_ops():
     - Map each TileGemmOp to the core that owns its weight tile (weight locality)
     - Insert barriers between GEMM and reduce phases for split-K
     - Map each TileReduceOp to the core that owns its output tile

TileGemmOp.get_traces():
  → [READ input_tile, READ weight_tile, GEMM(M,K,N) deps=reads, WRITE output_tile deps=gemm]

Core.add_instruction(tile_op):
  - Appends tile_op to instruction queue
  - Gets traces, rebases local IDs to global IDs, stores in self.traces
```

`MLALayer`/`MHALayer` follow the same shape with split-KV instead of split-K: one `TileAttnOp` per (batch, head, kv-split) emitting QK^T and AV GEMMs, plus a barrier-synchronized `TileReduceOp` epilogue. Softmax rescaling is **not** modeled — the reduce is a plain sum.

### 7.3 Auto-Tiling

`LinearLayer.autotile()` (and the GroupedLinear equivalent) searches over tile-size halvings (`range(6)` per dimension) to minimize a cost function:
- **Core occupancy** (higher = better load balance)
- **Memory overhead** (lower = less redundant data movement)
- **Cost** = mem_overhead / core_occupancy

**Tiling config caveat:** `configs/tiling.json` is consulted **only for attention ops** — the `MLAQ`/`MLAKV`/`MHAQ`/`MHAKV` keys, resolved via `load_tiling_config()` in `generate_traces.py` (wildcard matching like `decode*_attn_absorb_wkva` works; `null` entries mean "full dimension"). The `Linear`/`GroupedLinear` defaults **and the `decode*_attn_absorb_*` layer overrides are never read** — Linear and GroupedLinear layers always autotile, because `generate_traces.py` passes `tile_size=None` for them and their classes never call `load_tiling_config` (the import in `grouped_linear.py` is unused).

---

## 8. System Config File Format

[configs/system.json](configs/system.json) has separate `prefill` and `decode` sections (parallelism can differ between phases):

```json
{
  "prefill": {
    "num_nodes": 56,
    "node_grid": [7, 8],       // Physical arrangement: 7 rows × 8 cols
    "core_grid": [6, 6],       // Each node: 6×6 = 36 cores + 36 memory banks
    "dp_attn": 7, "dp_ffn": 1,
    "tp_attn": 2, "tp_ffn": 1,
    "pp": 1, "sp": 4, "ep": 56,
    "n_redundant_shared_exp": 4,
    "expert_workload_model": "empirical_mmlu",
    "moe_comm": "alltoall"
  },
  "decode": { /* tp_attn: 4, sp: 2, rest same */ }
}
```

*(Note: the `//` comments above are illustrative — the real file contains no comments.)*

The shipped config is a full-EP DSv3 setup on 56 nodes; decode trades SP for TP relative to prefill (sp 4→2, tp 2→4). All parallelism math checks out against the §4.2 constraints.

---

## 9. How to Run

### Prerequisites

```bash
pip install -e .                # Install package (numpy, matplotlib, networkx)
pip install pandas torch        # Undeclared but required (see §13)
mkdir -p logs/core_level        # Required! Nothing creates these directories;
                                # the loggers and generate_traces.py crash without them
```

All commands must be run **from the repo root** (imports are absolute: `from src.node_level...`).

### Quick Start
```bash
bash scripts/deepseekv3.sh      # End-to-end DeepSeekv3 workload generation (single decode layer)
```

### Step-by-Step
```bash
# Stage 1: Node-level partitioning
python src/generate_nodes.py \
    --model_config configs/deepseekv3.json \
    --system_config configs/system.json \
    --bsz 1024 --prefill_len 2048 --decode_len 10 \
    --only_decode 1 --simplified_decode 1 \
    --dtype fp16

# Stage 2: Core-level trace generation
python src/generate_traces.py \
    --system_config configs/system.json \
    --layers decode10 --iter decode0 --dtype fp16

# Stage 3: Visualization
python src/visualize_traces.py \
    --system_config configs/system.json \
    --layers decode10 --iter decode0
```

### Key CLI Arguments for `generate_nodes.py`
| Arg | Default | Description |
|-----|---------|-------------|
| `--model_config` | `configs/deepseekv3.json` | HF model config |
| `--system_config` | `configs/system.json` | System/parallelism config |
| `--bsz` | 1 | Global batch size |
| `--prefill_len` | 32 | Prefill sequence length |
| `--decode_len` | 10 | Number of decode iterations |
| `--only_decode` | 1 | Skip prefill (0 = run both) |
| `--only_prefill` | 0 | Skip decode (0 = run both) |
| `--simplified_decode` | 1 | Only first+last decode iteration (rest interpolated) |
| `--nodes` | `all` | Which nodes to simulate |
| `--layers` | `all` | Which layers to simulate (`decode0`, `decode0,decode5`, etc.; layers are named `decode<l>` even for prefill runs) |
| `--dtype` | `fp16` | Precision: `fp16` or `fp8` |
| `--spec_dec` | 0 | Speculative decoding length — makes `seqlen_q = 1 + spec_dec` (0 = disabled, standard decode). **Node-level only**: stage 2 asserts `seqlen_q == 1` |
| `--log` | `info` | Logging level: `debug`, `info`, `error` |

---

## 10. Testing

```bash
mkdir -p logs                   # tests log to logs/test.log — required once
pytest                          # Run all unit tests
```

Tests are organized into:

- **`src/node_level/tests/`** (12 files):
  - Op-level (`test_linear`, `test_grouped_linear`, `test_allreduce`, `test_mla_naive`, `test_mla_absorb`): one op, stats checked against analytic MAC/footprint/HBM formulas.
  - Block-level (`test_ffn`, `test_mla_naive_block`, `test_mla_absorb_block`, `test_moe`): verified against `calc_expected()`; `test_moe` runs 36 parametrized cases (3 comm modes × 12 configs: EP 1/8/56, redundant shared experts, uneven splits, fp8, seqlen > 1).
  - End-to-end (`test_dsv3_decode`, `test_dsv3_prefill`): full 61-layer runs over all ranks asserting summed MACs/HBM against hardcoded analytic totals — **30 decode cases** (3 comm modes × 10, incl. fp8 and spec-dec) and **12 prefill cases**. The decode e2e also round-trips the compute graph through the core-level `Graph` loader. Output goes to `/tmp/wse_workload_test`.
  - `test_scaling.py`: parallelism-invariance of global totals. `test_llama` is **disabled** (early `return` — its configs use `tp_ffn`/`dp_ffn` > 1, which current constraints forbid); only `test_deepseek` runs.
- **`src/core_level/tests/`**:
  - `test_tensor.py`: FRACTAL_Z placement — exact bank ids and byte sizes for partial tile intersections, offsets, rectangular tiles; squeeze/unsqueeze footprint preservation.
  - Metadata ops (`test_view/split/transpose/concat/slice`): exhaustive per-element address equality between input and output maps.
  - `test_linear`, `test_attention` (MLA), `test_allreduce`, `test_multicast`: traffic/flop totals against analytic formulas.
  - `test_allreduce_chunks.py`: ordered-group ring roles and logical chunk-content execution against a reference sum for singleton, offset, strided and reordered groups (including `[0, 4]`), fp16/fp8 placement, and a wrong-gather mutation control. This is not numerical execution of the bank-only ISA.
  - `test_add.py`: elementwise work and exact bank/byte addressing for 1-D to 4-D tensors, edge tiles, unequal input layouts, singleton shape views, fp16/fp8, empty inputs, and invalid operands. Inputs are not remapped; missing/unmapped operands fail explicitly.
  - `test_stage2_semantics.py`: tiny stage-1 CSV fixtures drive the stage-2 CLI and streaming adapter. Add, metadata, node-group Barrier, and unsupported-operation rejection controls pass without expected failures. Unknown operations (including MLANaiveAttention) and AllGather fail before mapping/export with input context, but remain ignored outside the selected layers. Optional already-built simulator runs check actual Add timing, slow-participant waits, subgroup independence, and All-to-All dispatch/combine packet delivery. This does not establish full-model fidelity.
  - `test_barrier_schedule.py`: synchronization-overlay validation, phase independence, canonical/disjoint groups, complete participant/occurrence audits, and cycle rejection.
  - **No tests for**: GroupedLinearLayer, UnicastLayer, AlltoAllv, Sum/TileReduceOp (standalone), Remap, or MHALayer — which is why the MHA bugs in §12 went unnoticed.

---

## 11. Limitations (from README, extended)

- `num_nodes` must equal `dp_attn × tp_attn × sp × pp` **and** `dp_ffn × tp_ffn × ep × pp`
- DP for FFN layers is not supported (`dp_ffn` must be 1)
- If `ep > 1`, `tp_ffn` must be 1
- Batch size must be ≥ `dp_attn`
- AllGather at the core level is not yet implemented
- Prefill phase: node-level generation works (with lighter test coverage than decode), but **core-level prefill tracing is impossible** as-is (stage 2 hardcodes decode paths, see §12.1)
- **Core level only supports the DSv3 decode path end-to-end** — MHALayer (Llama attention) is broken (see §12)
- `--spec_dec > 0` works at node level only; stage 2 asserts `seqlen_q == 1` (in `generate_traces.py` and the MLA/MHA layers)

---

## 12. Known Quirks & Bugs in Source Code

These are issues discovered during code review that may affect development:

1. **`generate_traces.py` hardcodes decode paths**: Both the input CSV read (`f"{args.outdir}/nodes/decode/node_{node_id}/{args.iter}.csv"`, line 61) and the trace export (`wafer.export_traces(args.iter, f"{args.outdir}/traces/decode")`, line 349) hardcode `decode`, so prefill iterations cannot be traced as-is. The visualization script correctly uses `traces/{mode}`. If prefill trace generation is ever enabled, both paths will need fixing.

2. **`config.py` stale error messages**: Both `construct()` (line 13) and `from_args()` (line 73) assert `moe_comm in ["alltoall", "allgather", "multicast"]` but the error message says `"moe_comm must be one of ['allgather', 'multicast']"` — omitting `"alltoall"` from the error string.

3. **`src/node_level/layers/view.py` is empty**: View, Transpose, Slice, Concat, and Split operations are all defined in `src/node_level/common/tensor.py`, not in separate layer files as the directory structure might suggest.

4. **Prefill generation is commented out, not removed — but it does have tests**: In `generate_nodes.py` line 64, `raise NotImplementedError("Prefill phase is not implemented yet...")` is commented out, so the prefill code path executes. There IS an end-to-end prefill test (`test_dsv3_prefill.py`, 12 parametrized cases) — but coverage is lighter than decode's (30 cases) and uses small configs, so treat prefill correctness as less certain than decode.

5. **`pandas` and `torch` not in `setup.py`**: These are imported at module level in `wafer.py`, `visualize_traces.py`, and `workload.py` respectively. If you run the scripts without installing them, you'll get `ModuleNotFoundError`. Install them manually: `pip install pandas torch`.

6. **Core-level AllGather not implemented**: `generate_traces.py` raises a contextual `NotImplementedError` during registration — only alltoall and multicast MoE communication are supported at the core level. `MLANaiveAttention` and all other unhandled operation labels also fail explicitly; they are never treated as implicit metadata no-ops.

7. **`get_dist_manager()` is not a true singleton**: In `src/node_level/layers/dist.py`, the module-level `dist_manager` variable is initialized to `None` but the `get_dist_manager()` function never assigns to it — it always returns a new `DistManager()` instance. The `register_op()` / `self.dist_ops` pattern is effectively dead code since no caller ever reads back from the registry. Functionally harmless but misleading.

8. **`MHALayer` (core-level) is broken in three ways** — Llama traces cannot be generated:
   - `mha.py`'s `TileAttnOp.get_traces()` calls `InstructionSet.READ/WRITE/GEMM` **without the required `local_id` argument** → `TypeError` on first use.
   - `MHALayer` is missing from `INSTRUCTION_PRODUCING_LAYERS` in `generate_traces.py` (line 305), so it would get no cross-layer barriers even if it emitted instructions.
   - GQA head mapping only works when Q and KV each fit in a single head tile (no real head→KV-head assignment).
   There is no test coverage for this layer.

9. **Resolved 2026-10-08 — trace output cleanup/publication:** The old script-directory-anchored cleanup missed the real relative `outdir`. Stage 2 now stages beneath the actual `outdir` and replaces the entire completed `traces/` tree; the wrapper no longer needs a pre-Stage-2 deletion workaround. See §7.1 for failure/recovery behavior.

10. **Node-level `TensorRegistry` membership checks are broken**: `is_exist()` (tensor.py line 27) does `return uid in cls._registry` — checking the top-level dict (whose keys are node ids) instead of `cls._registry[node_id]`; the `register()` duplicate-uid assert (line 11) has the same bug and is vacuous. Net effect: the `Tensor.__new__` dedup path never fires and duplicate uids silently overwrite each other. Harmless in practice because uid generation is deterministic, but the intended identity semantics don't hold. (The core-level registry does not have this bug.)

11. **`Remap` picks the wrong bank and emits no instructions**: In `core_level/layers/remap.py`, `copy()` computes `largest_bank` (the bank holding most data for the range, line 51) but then stores `list(physical_addresses.keys())[0]` — the *first* bank (line 58). Also, re-tiling emits no COPY instructions, so the data movement implied by a Remap is invisible in traces and stats (a cost-model gap; View/Split/Concat use Remap internally when tile sizes misalign).

12. **Core-level `Sum` swallows its `NotImplementedError`**: `reduce.py` `create_tiles()` has `else: NotImplementedError` — an expression statement, not a `raise`. Reduction over any axis other than 0 silently produces no ops. (MoE's weighted sum always uses axis 0, so this is latent.)

13. **`AllreduceLayer` group-rank chunk indexing (FIXED 2026-10-06)**: reduce-send, reduce-receive and gather-send now use `comm_group.index(node_id)` rather than the global node ID. Previously, strided groups such as `[0, 4]` could select identical chunks while byte-count tests still passed. New tests execute the constructed ring operations on distinguishable small arrays and compare every node with a reference sum; they also cover offset/reordered groups and an intentionally wrong gather. This establishes logical chunk routing for the tested divisible shapes, not numerical execution of the bank-only ISA or whole-model numerical fidelity.

    **Extended 2026-10-15:** uneven last dimensions now form exactly one
    quotient/remainder chunk per group member. The previous floor-width loop
    created an extra remainder chunk which the ring never visited (8192 over
    seven ranks left two last-axis elements unreduced). Zero-width chunks emit
    no arithmetic/transfers but retain round barriers. Expected work/bytes are
    rank-specific; the content interpreter now also checks uneven vectors,
    vectors smaller than the group, reordered/strided groups, and FP16/FP8.

14. **`AlltoAllv._create2d` has a typo**: references `self.output_tensor[d]` (missing `s`) — 2D inputs crash with `AttributeError`. MoE uses 3D tensors, so the bug is latent.

15. **Assorted smaller dead/misleading code**:
    - `logs/` and `logs/core_level/` are never created by the code — `init_logger` (file handler), `generate_traces.py` (`os.listdir("logs/core_level")`), and `Stats.log_stats` all assume them; a fresh clone crashes until you `mkdir -p logs/core_level` (see §9).
    - `generate_nodes.py`'s `nodes_to_simulate()` ignores its `nodes` parameter and reads the global `args.nodes` instead (works, but the signature lies).
    - Node-level `mha.py` has a duplicate `get_dims()` definition — the first (lines 45–59) references nonexistent attributes and is dead; the second wins.
    - Node-level `Allreduce.__init__` never stores its `dims` argument (network data is derived from the input tensor at forward time) — so `MLAAbsorbBlock` passing `n_local_heads * qk_rope_head_dim` there is misleading but harmless.
    - `utils.colored_text()` ignores its `color` argument and always returns green.
    - `wafer.py`'s `extract_traffic()` has a leftover `print()` of every parsed instruction — visualization runs are noisy.
    - `visualize_traces.py`: function name typo (`visaulize_traces`); the `total_*` output files are named after the loop's last `uid`; the op lists are DSv3-decode-specific and `moe_comm="allgather"` raises `ValueError`.

---

**Empty DP ranks (FIXED 2026-10-15):** Linear/GroupedLinear avoid autotiling
zero-sized outputs, retain mapped empty output tensors, and emit no work.
Tensor empty maps are canonical `{}` and empty physical slices return no banks;
View/Split/Transpose/Concat/Slice preserve empty metadata without descending into
nonexistent map entries. Empty AllReduce groups still emit their round barriers.
This fixes the zero-division seen for `[0,7168] x [7168,576]` in batch-1 and
batch-smaller-than-DP core runs. A nonempty output with zero GEMM reduction
dimension is explicitly unsupported rather than silently dropped.

**Adjacent-layer empty tensor reshape (FIXED 2026-10-27):** A zero-token
Multicast may register an unmapped `[0,1,H]` placeholder subsequently consumed
by a Linear expecting `[0,H]`. Tensor squeeze/unsqueeze now preserve `None`
mapping/tiling until the consumer maps it, and retain canonical `{}` for mapped
empty tensors instead of traversing nonexistent map branches. No instructions
are added; nonempty mapped tensor layout handling is unchanged. Regression
tests cover FP16/FP8, leading/interior singleton axes, round trips, rejection
of nonsingleton reshapes and the zero-byte Multicast-to-Linear chain. This
addresses the `C8_empty_scope` Stage-2 crash. Validation campaign
`wrapper/profiling/empty_reshape_20261027/` passed C4/C5/C6/C8 and the previously
blocked full-model F3 case, plus 328 prerequisites. F3 covered 20,626,756 DAG
operations and 10,687,898 delivered packets with zero coverage/protocol issues.
Stage 2 took 588.54 s (1.90 GiB sampled tree peak); the complete F3 validation
took approximately 16m40s and peaked at 2.18 GiB during NoC simulation. No
NoC-simulator source changes were needed.

## 13. Key Dependencies

| Package | Version | Required by setup.py? | Used For |
|---------|---------|----------------------|----------|
| `numpy` | ≥1.21.0 | ✅ Yes | Array operations, random sampling, expert routing |
| `matplotlib` | ≥3.4.0 | ✅ Yes | Wafer visualization, traffic diagrams, heatmaps |
| `networkx` | ≥2.6.3 | ✅ Yes | Compute graph DAG: topological sort, reachability checks |
| `pandas` | — | ❌ No (de facto required) | DataFrame construction, CSV I/O in `wafer.py` and `visualize_traces.py` |
| `torch` | — | ❌ No (de facto required for some MoE models) | `torch.multinomial` in `MoEGateModel` — needed for `uniform` and `empirical_mmlu` workload models |
| `pytest` | — | ❌ No (dev only) | Running unit tests |

---

## 14. License

Clear BSD License — Copyright (c) 2026 Huawei Technologies Co., Ltd.
