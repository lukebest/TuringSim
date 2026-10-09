# End-to-end wrapper memory report

Updated: 2026-10-09. This is the consolidated report for **WSE WG Stage 2,
the adapter, NoC Sim/TraceProtocol, and wrapper validation**. It includes
measured memory/runtime, explanations of allocations, examples of implemented
optimizations, configuration sensitivity, and future opportunities.

## Current measured status

| Component / experiment | Peak process RAM | Wall time | Scope |
|---|---:|---:|---|
| WSE Stage 2, streaming + incremental registration | **6.686 GiB** | **51m 17.71s** | Fresh full Stage-2 mapping, all 61 layers + LM head, bsz=8, decode0; cached Stage 1 |
| Streaming before incremental registration | 6.710 GiB | 2h 12m 04s | Same full inputs/output; historical timing reference, **61.2% runtime reduction** |
| Retained-text reference before incremental registration | 33.521 GiB | 2h 26m 40s | Paired with the preceding streaming version: **26.811 GiB / 80%** peak saving |
| Numeric bpp=0 core adapter | 0.952 GiB | 15m 12.26s | Older saved 14.22-GiB trace tree |
| NoC with numeric dependencies | **13.641 GiB** | **4m 36.48s** | Older saved 139.47-million-op DAG; generation/mapping skipped |
| Independent streaming validation | Historically 18–22 MiB | About 3 minutes | Full named-DAG validations; numeric replay passed in 179.35s without an independent new RSS measurement |

These are **separate stage measurements, not one newly measured end-to-end
run with all latest changes**. The numeric NoC workload is slightly older than
the fresh Stage-2/semantic-regression workload; their operation counts and
timings must not be mixed into an exact same-input total. All peaks refer to
one large workload process unless explicitly labelled process-tree RSS.
Stages run sequentially, so their peaks are not added. Concurrent NoC
combinations can instead multiply the graph/packet footprint.

The largest *latest separately measured* component is now NoC execution,
not Stage-2 text storage. **Stage 2 remains the dominant runtime cost**.
Do not extrapolate these bsz=8 measurements to the default bsz=1024 configuration.

### Reading this report

- [Implemented optimizations and examples](#implemented-memory-optimizations-with-examples)
- [Stage-2 representative-layer validation](#wse-stage-2--buffered-instruction-output-2026-10-08)
- [Production incremental registration validation](#wse-stage-2-incremental-registration-2026-10-09)
- [Stage-2 runtime investigation and isolated prototypes](#wse-stage-2-runtime-investigation-2026-10-09)
- [Full Stage-2 memory/runtime investigation](#wse-stage-2-full-model-investigation)
- [Current numeric NoC replay and remaining breakdown](#numeric-dependency-ids--measured-saved-run-replay-2026-10-08)
- [Historical measurements and optimization checkpoints](#historical-measurements-and-optimization-checkpoints)

Profiling evidence under `wrapper/profiling/` is **local and gitignored**.
The report itself contains the measured results; its evidence files/figures
will not be present in a fresh clone unless copied separately. Temporary
`/tmp` paths and older run directories are measurement records, not promises
that those files still exist.

## Implemented memory optimizations, with examples

This section describes changes **already implemented**. Their detailed
measurements and correctness checks appear later. Bounding birth history,
compacting the dropped-name canary, earlier release of operator-private tensors,
and further NoC compression/recycling are **proposals, not implemented changes**.

### 1. WSE Stage 2: stop retaining emitted tile-operation objects

Previously a core's instruction queue could keep every tile operation and its
references to tiles/tensors alive even after instructions had been rendered.
Now `Core.add_instruction()` renders the operation without appending it to
that unused queue.

Example: after a GEMM emits its READ/GEMM/WRITE instructions, the core no longer
keeps the GEMM Python object merely as an execution history. The current layer
can still own it while needed; this change removes the extra persistent owner.
The full diagnostic replay observed **zero queued operations**. No isolated
paired GiB saving was measured for this earlier fix; it predates the streaming
comparison and is not an extra saving to add to its 26.81 GiB.

### 2. WSE Stage 2: safe last-consumer release and bounded completed-node state

The generator counts graph-declared consumers and releases eligible tensors
only after their birth layer has completed too. The additional layer gate
protects implicit collective peer accesses that are absent from graph edges.

Example: if tensor `x` feeds operations A and B, finishing A is not enough.
Even after B finishes, a peer's same-layer AllReduce may still need `x`.
The generator waits for that layer's completion before dropping it.
A dropped-name canary catches accidental later recreation. **The canary and
birth histories still accumulate names**; they have not yet been compacted.

Completed-node export also releases trace-building lists/debug tile history
and that node's selected-operation attributes, while keeping shared tensors
until the safe layer gate. The diagnostic replay's live tensor count returned
to **zero** by final completion. Its live MoE metadata frontier was roughly
**1 GiB**, rather than all layers' layouts being retained together. No isolated
before/after saving is available for these earlier lifetime changes.

### 3. WSE Stage 2: buffered instruction-text streaming

Before, every rendered line remained in `Core.traces` until node export.
Now lines go directly to buffered files, using at most **64 handles × 64 KiB =
4 MiB** of buffer capacity, with bounded handle eviction/reopening.

Example: a line such as `12 GEMM 8 1024 64 ...` is written and its temporary
string can be discarded; the next instruction still receives ID 13 and the
same dependencies. Reopening a file appends in the original per-core order.
The completed trace tree is staged and published only after successful closes.

Measured full-size peak: **33.521 → 6.710 GiB**, saving **26.811 GiB**.
All 2,016 traces and 56 node statistics were byte-identical. This changes
text storage, not tiling, tensor lifetimes, addresses, barriers or instructions.

### 4. Core adapter: one-core processing and disk-spooled merging

For `bytes_per_packet=0`, the adapter scans metadata, builds one core's
dependency state at a time, and spools regular operations and shared-barrier
contributions to disk. External merging assembles the final DAG without
rebuilding the entire Python graph.

Example: after converting core 0, its local lookup can be discarded before
core 1 is read. Both can contribute predecessors to a shared barrier through
disk records instead of remaining resident together.

A 100,250-operation differential test measured **119 → 24 MiB** with identical
DAG content. Full saved conversion remains around **1 GiB**. Global barrier
metadata and the largest individual core still matter. The trade-off is
temporary disk space/I/O; positive-bpp paths retain the older materializing
implementation. This fix was already present at the 56-GiB NoC baseline.

### 5. TraceProtocol fix 1: resolve dependency text while scanning

Previously, dependency lines were retained as strings for the entire model
before conversion into integer graph edges. The loader now rereads the unchanged
seekable DAG and resolves each current line without keeping its text globally.

Example: `DEP c0_i12 c0_i7 c1_i8` becomes target ID 12 and predecessor IDs 7
and 8 (illustrative IDs); the textual line is then discarded. Forward references
remain valid because all operation IDs are known before dependency resolution.

Full semantic-regression peak: **56.658 → 31.786 GiB**, a **24.872-GiB**
whole-process saving. Additional scanning is the I/O/runtime trade-off.

### 6. TraceProtocol fix 2: one contiguous successor graph (CSR)

Millions of separate successor vectors are replaced by one flat ID array
and an offset array.

Example: `offsets=[0,2,2,3]`, `successors=[2,1,1]` means operation 0 releases
[2,1], operation 1 releases none, and operation 2 releases [1].
Original insertion order and duplicates remain unchanged. IDs are 32-bit;
offsets and loading insertion cursors are 64-bit. Cursors are freed after load.

This avoids per-vector headers, allocations and spare capacity. Its measured
saving is shared with fix 3 below, not separately isolated.

### 7. TraceProtocol fix 3: smaller operation records

Each operation record shrank from **72 to 32 bytes** on this machine.
The embedded successor vector disappeared, and mutually exclusive fields
share an eight-byte payload.

Example: COMM needs source/destination IDs; COMPUTE needs a duration. An
operation is not both, so it need not reserve separate storage for both.
Start/end cycles and COMPUTE durations remain **64-bit**.

Operation-record payload fell from **9.362 to 4.161 GiB** for the semantic
regression. Fixes 2+3 together measured **31.786 → 22.235 GiB**, saving
**9.552 GiB**. Removing the successor-vector header is already part of the
record shrinkage: do not count it twice.

### 8. TraceProtocol fix 4: packed names and non-owning lookup keys

Persistent names occupy one character array and offsets, not a separate
`std::string` object/allocation for every operation.

Example: names `a`, `aa`, `b` become bytes `aaab` with offsets
`[0,1,3,4]`. Exact lengths/names are recoverable without terminators.
Legacy named-dependency lookup uses `string_view` keys into the completed,
stable array rather than copying those characters again.

Full semantic-regression peak: **22.235 → 17.947 GiB**, saving **4.288 GiB**.
Original names and equality checks remain exact; this is not shortening names
or relying on collision-prone hashes as identities.

### 9. Adapter + TraceProtocol: numeric dependency references

The adapter emits dense numeric IDs in unchanged OP-record order:

```text
DAG_IDS 1
OP c0_i7 COMPUTE 4
OP c0_i12 COMM 0 1
DEPID 1 0
```

Here ID 1 depends on ID 0; the original names remain diagnostic/output labels.
TraceProtocol reads these integers directly and needs **no global name→ID
lookup**. Adapter translation retains only the current core's lookup and
disk-spooled gate contributions, not a full-model Python conversion table.
IDs are emitted OP positions, not original instruction numbers; dropped
instructions and multicast fan-out retain their dependency semantics.

The older saved workload's paired NoC peak was **17.928 → 13.641 GiB**,
saving **4.287 GiB**. The removed lookup allocated **7.355 GiB**, but execution
became the new peak, so whole-process saving is smaller. The numeric adapter
used **0.952 GiB**; it did not inherit the model-wide lookup. This mode is
selected for core-level bpp=0; legacy named input remains supported.

### 10. Wrapper validation: stream rows instead of duplicating the graph

Previously Python validation could materialize the full DAG and timing table
after NoC had finished, causing a separate OOM near 60.3 GiB. TraceProtocol now
audits dependencies, roots, completion and packet/cycle accounting using its
already-resident graph and exports a small audit summary. The wrapper streams
OP/timing rows and counts dependencies, without building full Python tables.

Example: compare operation 0's DAG row with timing row 0, update counters, then
discard both before reading operation 1. Cross-operation runtime dependency
checks use the simulator audit rather than another Python edge graph.

Full independent validation has measured **18–22 MiB** and roughly **3 minutes**.
This prevents a post-simulation memory spike; it is not a reduction to NoC's
own process peak.

### 11. WSE Stage 2: incremental tensor-registration discovery

Before and after every operation, the generator copied all live tensor names
into sets and computed their difference. It now records successful new
registrations as they happen, then checks only those names after cleanup.

Example: with 500,000 live tensors and a constructor creating 100 tensors,
discovery records/checks those 100 names instead of copying 500,000 names twice.
Preexisting-name drop/recreation is tracked separately to preserve the old
snapshot-difference result. The original layer-completion lifetime sweep and
birth/canary histories remain unchanged; no tensor objects are retained.

The full native replay took **2h12m04s → 51m17.71s**, a **61.2% runtime
reduction** against a historical unpinned reference. Peak RSS changed only
**6.710 → 6.686 GiB** (23.82 MiB): this mainly removes repeated scanning,
not the persistent tensor/history storage. All traces/statistics matched.

### Measured NoC progression and boundaries

| Semantic-regression checkpoint | Peak RSS |
|---|---:|
| Original loader | 56.658 GiB |
| Dependency-text streaming | 31.786 GiB |
| CSR + compact records | 22.235 GiB |
| Packed names/views | 17.947 GiB |

These four steps replayed the same 139,616,822-operation workload; the original
baseline was a saved successful run. Numeric-ID measurements then used a
slightly older 139,470,918-operation workload, with a paired **17.928 → 13.641
GiB** result. The approximate 56.66-to-13.64-GiB progression is **not** a single
same-input before/after experiment. Tests/counts belong to their dated checkpoints.

## WSE Stage 2 — buffered instruction output, 2026-10-08

Stage 2 now streams rendered instruction text instead of accumulating all
`Core.traces` lists. This change is deliberately limited to text storage:
tensor mappings, retained tensor-name history, scheduling, tiling, instruction
IDs, dependencies and synchronization are unchanged. No NoC source was changed
for this optimization.

### Paired representative-layer measurements

Before editing, the old source was copied into an isolated directory. Old and
new generators then processed the same retained Stage-1 inputs for each mode:
DeepSeekv3, `decode0`, selected layer `decode10`, fp16, bsz=8, 56 nodes and
2,016 cores. Stage-1 generation was reused, not remeasured. Each Stage-2 process
ran under GNU time with INFO logs, `OMP_NUM_THREADS=1`, and fresh output paths.
There were no other heavy runs during these Stage-2 measurements; short tests
overlapped part of the streaming multicast run, so the timings are indicative,
not a controlled microbenchmark.

| Stage-2 case | Old peak RSS | Streaming peak RSS | Saved | Old time | Streaming time |
|---|---:|---:|---:|---:|---:|
| Alltoall, decode10 | 2.323 GiB | 1.895 GiB | **0.428 GiB / 18.44%** | 127.75 s | 129.18 s |
| Multicast, decode10 | 1.954 GiB | 1.540 GiB | **0.414 GiB / 21.18%** | 117.21 s | 120.85 s |

Exact old/new peaks: alltoall **2,436,224 / 1,987,016 KiB**; multicast
**2,048,916 / 1,615,032 KiB**. These are measured whole-process peaks, not
isolated writer allocations. The communication modes use their respective
Stage-1 inputs; the causal comparison is old versus streaming within each row.
Runtime is approximately unchanged on these cases; streaming is primarily a
memory optimization, not a promise to shorten the two-hour full-model mapping.

### Correctness and resource-bound checks

- Every core file matched the preserved old implementation byte-for-byte:
  **2,016/2,016 files for each mode**, including comments, IDs and dependencies.
- Paired numeric-bpp=0 adapters emitted identical DAG bytes. Six non-config NoC
  result files per case also matched byte-for-byte. Wrapper timing/dependency/
  packet accounting validation passed for all four paired simulator runs.
- Alltoall: **2,310,589 DAG operations, 6,822,751 dependency edges,
  1,208,902 packets, 14,912 cycles**. Multicast: **2,310,548 operations,
  6,731,659 edges, 1,208,902 packets, 15,041 cycles**.
- Stage-1 → Stage-2 coverage audits passed in both modes, with no issues or
  unattributed instructions, checking arithmetic totals, communication bytes,
  barrier membership and selected-operation runtime dependencies. INFO logs
  contained no warnings, unsupported-operation messages or tensor CANARYs.
- A fresh small wrapper run also passed the complete generation → adaptation →
  placeholder optimization → mapping → NoC → validation flow: 4 nodes,
  144 cores, bsz=8, fp16, alltoall, selected layer `decode10`. It produced
  1,255,744 trace instructions, 769,833 DAG operations and 2,279,503 edges;
  all 381,062 packets were delivered, with a 67,964-cycle makespan. The wrapper
  ran from 15:47:40 to 15:48:13 local time (33 seconds); no per-stage RSS was
  measured for this smoke test. Only the artifact root was redirected to `/tmp`;
  the actual wrapper stage functions were used. Its expected large-DAG advisory
  was informational, and Stage-2 logs contained no warnings or CANARYs.
- **239 core tests passed** (known-broken Llama/MHA attention test excluded),
  **77 wrapper tests passed**, and integration had **10 suites pass / 2 legacy
  real-artifact suites skip**. The latter were supplemented by the paired real
  layer runs above. Semantic CLI tests run both memory and streaming modes.
- Writer tests cover one-byte buffers, handle eviction/reopen, empty cores,
  leading/trailing/repeated barriers via semantic tests, write/open/flush/close
  failures, interrupted generation, output rollback, certificate invalidation,
  and cleanup errors that must not hide the original failure.
- A tracemalloc test increased history from 1,000 to 100,000 instructions across
  12 cores with a four-handle cache; retained allocation growth stayed below
  128 KiB. File-handle usage never exceeded its configured limit.

The implementation writes through at most **64 × 64-KiB buffers = 4 MiB**,
plus small per-handle/per-core sets and transient rendered/encoded lines.
Eviction closes/flushed files and later writes append in the same per-core order.
Thus writer memory scales with the configured buffer budget and number of cores,
**not accumulated instruction count**. This does not bound all Stage-2 RAM:
layer/tensor structures, graph metadata and historical tensor names remain.

### Full-model follow-up

The complete three-run investigation, including object/allocator attribution,
runtime hotspots and future proposals, is consolidated in the
[full-model Stage-2 section below](#wse-stage-2-full-model-investigation).
Tensor birth/canary history was **not** optimized during that investigation.

Outputs are staged in hidden `.traces-stage2-*` directories under the real
`outdir`. Completed traces are published only after all core files finalize and
close successfully. Handled failures remove staging and preserve any previous
completed tree; a previous wrapper certificate is invalidated before mapping.
Replacing existing output needs temporary space for **both** trace trees. A
hard kill may leave hidden staging/backup directories; a power loss is not
covered by an fsync durability guarantee. Wrapper startup cleanup still applies
independently. Old provenance fingerprints require regeneration after this
source change, even though the paired trace contents match.

Raw paired logs, resource measurements, hashes, DAGs, NoC results and audit JSON
are under `/tmp/wse-streaming.W92RlY/` (temporary, not durable). No validation
artifacts were added to `wrapper/run/` or `wrapper/examples/`.

## WSE Stage 2: incremental registration, 2026-10-09

Status: production implementation, partial validation and full-model
validation complete. This implements **only registration discovery**, not integer-product,
logging, address-caching or tensor-history optimizations. The historical
prototype timings below are not measurements of this new production version.

`src/core_level/common/tensor.py` provides operation-scoped captures, and
`src/generate_traces.py` uses them around layer construction and statistics.
Successful registrations add existing UID references to a per-operation set;
ordinary existing-tensor lookups add nothing. This also observes private
partials/weights and peer tensors created inside collective constructors.
After the original lifetime sweep, the generator filters those names against
the live registry and performs the original birth-layer/drop bookkeeping.
Neither tensor objects nor a full-registry snapshot are kept by the capture.

Example: if A/B already exist and a layer creates D/E, discovery records D/E
directly. If cleanup drops E, the birth bookkeeping processes only D. If an
existing A is dropped/re-created inside construction, an exceptional-path
set records its initial presence and excludes it from the new-name result,
matching the old snapshot difference. Missing-name drops do not exclude a
later genuine creation. Canary behavior is unchanged. `drop_node` routes its
deletions through the same tracking-aware drop method. Reset invalidates an
active capture, nesting/reuse is rejected, and exceptions release global
tracking state without masking the original error. Outside capture, the
registry carries only a disabled-tracking branch, not accumulated records.

The production tracker uses a **set**, rather than the diagnostic prototype's
list, to deduplicate new names and support recreation handling. Its set table
can cost tens of bytes per registration, plus a second usually empty set for
preexisting drops. It scales with **one operation's changed names**, not all
live tensors or the entire run. Filtering consumes/clears the creation set.
The two large snapshot sets disappear; precise net RAM saving is measured
below rather than inferred from the earlier 8-byte list-pointer model.

The consumer counts, layer-completion sweep, implicit-peer protection,
completed-node export and dropped-name history are unchanged. The retained
birth/canary histories still grow; this is principally a runtime change.

Tests cover snapshot-difference equivalence, 200 deterministic randomized
mutation sequences, new/preexisting-name recreation, peer/private registrations,
node drops, duplicate registration failures, constructor/statistics exceptions,
reset/nesting behavior, absence of tensor-object retention, operation-bounded
records and an explicit registry that rejects iteration/key snapshots.
Profiling helpers support the new path; the runtime driver also offers an
explicit diagnostic `snapshot` reference for small differential tests.
Cross-version comparison requires the exact reviewed source hash pair and
still checks Python, inputs, system, tiling, scope, every trace/stat file and
memory checkpoints. It never has a generic source-validation bypass.

### Production partial-run results

All cases use cached DSv3 bsz=8 Stage-1 inputs, decode0/fp16/INFO/stream,
56 nodes and 2,016 cores. Native children run on CPU 0; verification tests
ran separately, with incidental concurrent test work early in the campaign.
The dense/alltoall controls are the preserved CPU-0 native runs above; the
multicast control is a fresh native replay of the same frozen old source.
Only `src/core_level/common/tensor.py` and `src/generate_traces.py` differ
between the frozen old/new production sources. Hash pair:
`506221539397055f0a5ddb344118f27e9ca3057679ba2fcd2f598d827449c1c6` →
`839098ba35d6984ce8cffb93af2d76d9cb672443705c60a8bddb54fcc4a512a3`.

| Native partial case | Before wall | After wall | Reduction | Before peak RSS | After peak RSS |
|---|---:|---:|---:|---:|---:|
| Alltoall MoE `decode10` | 134.15 s | **51.01 s** | **62.0%** | 1.896 GiB | **1.863 GiB** |
| Alltoall dense `decode0` | 89.66 s | **47.28 s** | **47.3%** | 1.820 GiB | **1.786 GiB** |
| Multicast MoE `decode10` | 125.38 s | **52.76 s** | **57.9%** | 1.530 GiB | **1.496 GiB** |

Each candidate matched **all 2,016 traces and 56 node-stat files**, including
two checkpoints for MoE and one for dense. Instruction counts respectively
3,801,104 / 3,534,752 / 3,797,900; all 58 candidate logs were audited with
zero warnings/canaries/errors, and sampled child swap was zero. Net peak
savings were **34.03 / 35.26 / 34.88 MiB**, not a large GiB reduction.
Core-level tests: **264 passed**, including the 21 new capture tests.
Node-level tests: **121 passed**. Wrapper tests: **101 passed**.

### Production full-model result

The full-model native candidate used the same frozen inputs as the earlier
full streaming reference: all 61 DSv3 layers plus LM head, bsz=8, fp16 decode0,
56 nodes and 2,016 cores. Only Stage 2 ran; Stage 1, adapter, mapping and NoC
were not rerun in this campaign.

| Native full Stage 2 | Before | After | Change |
|---|---:|---:|---:|
| Wall time | 2h 12m 04s | **51m 17.71s** | **80m 46.29s / 61.16% shorter** |
| Peak RSS, GNU time | 6.7096 GiB | **6.6864 GiB** | **23.82 MiB lower** |
| Instructions | 229,758,768 | 229,758,768 | Identical |
| Trace bytes | 15,329,788,588 | 15,329,788,588 | Identical |

The generator exited successfully. **All 2,016 core traces and 56 node-stat
files were byte-identical**, and all **143** progress checkpoints matched
instruction/live-tensor counts. All 58 candidate logs were audited: zero
warnings, canaries or errors. Once-second sampling observed one child thread,
at most 70 file descriptors and zero child swap. Sampled RAM reached roughly
6.6866 GiB near `lm_head_head` at 3,071.5 seconds; it closely agrees with GNU
time's peak (the tiny difference is OS accounting). The checkpoint labels are
progress context, not fine-grained allocation attribution.

The reference was unpinned whereas this candidate was CPU-0-affined. The
timing comparison is a **historical replay, not a tightly controlled full A/B
benchmark**; three representative native partial comparisons also support the
speedup. Inputs/tiling/output comparisons remain strict. Parity demonstrates
unchanged Stage-2 output for this workload, not independent proof of every
hardware-model assumption or validation of a new downstream NoC run.

This optimization saves repeated discovery work, not persistent histories.
The existing layer-completion sweep still scans live tensors. Integer-product
evaluation, suppressed DEBUG formatting, tile/address work, and retained
birth/dropped-name histories remain potential next targets; none was changed
in production by this campaign.

Isolated validation campaign: `/tmp/wse-stage2-registration.eTzJt2/`.
Durable local evidence (gitignored):
[`profiling/wse_stage2_registration_20261009/measurements.json`](profiling/wse_stage2_registration_20261009/measurements.json),
with once-second samples, GNU-time results, frozen sources and trace hashes.
Saved wrapper run/examples, NoC and adapter code/configurations are untouched.
Production WG source changes alter wrapper provenance fingerprints. Existing
saved manifests are intentionally not rewritten/blessed by these direct
Stage-2 experiments; normal wrapper regeneration is required before reusing
an old run with `skip_generation=true` under the changed source fingerprint.

## WSE Stage 2: runtime investigation, 2026-10-09

Historical diagnostic results before production incremental registration was
implemented; see the production validation section above for current status.

**Result: the main measured slowdown is repeatedly scanning all live tensor
names, not numerical GEMM execution or waiting for trace files to reach disk.**
Native MoE-layer generation took **132–134 seconds**. A registration-tracking
prototype took **51.46 seconds**; adding integer products took **34–35 seconds**;
also avoiding suppressed DEBUG work took **28.53 seconds**. These are isolated,
in-memory counterfactuals, **not changes to production Stage 2** and not a
guaranteed full-model speedup. No full-model generation was launched for this
investigation.

### Scope and measurement method

Eleven successful partial runs reused the frozen, previously validated full
DSv3 Stage-1 graphs: **bsz=8, decode0, fp16, alltoall, 56 nodes, 36 cores/node**.
Each maps either the single `decode10` prefix (MoE) or `decode0` prefix (dense),
not all 61 model layers. All runs used the same production Python-source hash,
112 input-file hashes, system configuration and tiling configuration, with
INFO logging and buffered trace streaming. Frozen source hash (test directories
and bytecode caches excluded):
`506221539397055f0a5ddb344118f27e9ca3057679ba2fcd2f598d827449c1c6`.
The frozen tiling file declares Linear defaults `[16, 1024, 64]` and
GroupedLinear `[1, 16, 128, 64]`, but these entries and the Linear-specific
overrides are not consumed by the current mapper: it passes `tile_size=None`
and those classes autotile. MLAQ/MLAKV attention tiling is read from the file.
The same tiling file and actual autotiling behavior were used for every pair.

Runs were sequential and pinned to **CPU 0** of this i7-14700, using Python
3.12.3 and `OMP_NUM_THREADS=1`. GNU time measures child-process wall time and
peak RSS; external sampling once a second records RAM, swap, CPU and I/O.
Launcher input hashing, trace comparison and sampling tail are excluded from
the reported child times. Page caches were warm; CPU frequency and Python
hash seeds were not experimentally fixed. Native controls bracket the main
prototype comparisons; their 1.46% difference gives an indication of drift,
not a statistical confidence interval.

### Native and counterfactual results

| Selected prefix / algorithm | Child wall time | Peak RSS | Core instructions | What changed in the isolated process |
|---|---:|---:|---:|---|
| MoE `decode10`, native first | 134.15 s | 1.896 GiB | 3,801,104 | Nothing |
| MoE `decode10`, native repeat | 132.19 s | 1.896 GiB | 3,801,104 | Nothing |
| MoE, incremental registration | **51.46 s** | 1.866 GiB | 3,801,104 | Per-operation registration list instead of two registry snapshots |
| MoE, integer products only | **116.40 s** | 1.904 GiB | 3,801,104 | Targeted `eval` dimension products replaced with `math.prod` |
| MoE, both prototypes | **34.78 s** | 1.864 GiB | 3,801,104 | Both changes above |
| MoE, both prototypes repeat | **34.19 s** | 1.866 GiB | 3,801,104 | Repeated combined test |
| MoE, both + no suppressed DEBUG work | **28.53 s** | 1.864 GiB | 3,801,104 | INFO-only removal of selected DEBUG calls and their argument formatting |
| Dense `decode0`, native | 89.66 s | 1.820 GiB | 3,534,752 | Nothing |

Relative to the mean native MoE control (**133.17 s**), registration alone
reduced wall time **61.4%**, products alone **12.6%**, both together **74.1%**
(mean 34.485 s), and the DEBUG counterfactual **78.6%**. Removing DEBUG work
saved a further **5.96 s / 17.3%** relative to the combined-prototype mean.
These savings overlap; **do not add percentages**. Snapshot elimination also
changes allocation, teardown and cache behavior, so its measured end-to-end
saving need not equal the isolated phase timer exactly. This primarily saves
time: removing snapshots lowered peak memory by only about **31 MiB** here.

### Non-cProfile time breakdown: where native time goes

A separate baseline-algorithm run with scalar phase timers took **132.63 s**
and 1.897 GiB. It also produced identical output. Unlike the older full-run
diagnostic, this observer never materializes `locals()` or retains a preceding
layer for object walks. Constructor time includes release of the preceding
layer on assignment; that teardown is also present in native execution.

| Timed phase | Seconds | Share of child wall time |
|---|---:|---:|
| First full-registry key snapshot | 29.56 | 22.3% |
| Second key snapshot + set difference | 41.70 | 31.4% |
| Constructor + previous-layer teardown | 52.61 | 39.7% |
| Cross-operation barriers | 1.18 | 0.9% |
| Lifetime / birth / input / finish bookkeeping | 0.66 | 0.5% |
| Per-operation statistics calls | 0.095 | 0.07% |
| Other child time outside these brackets | 6.83 | 5.2% |

The final row includes imports, whole-graph loading/filtering/topological
ordering, Stage-1 gates, export and shutdown; it is not a separately timed
single function. The phase brackets total 125.80 s. Of the 52.61 s constructor
boundary, ordinary Linear accounts for **36.86 s** and GroupedLinear **11.53 s**,
together **92%**. Statistics file logging itself is small, not an 8-minute
full-model bottleneck: the older `locals()` observer shifted layer/set teardown
into its statistics boundary, as documented in the historical diagnostic below.

### Bottleneck 1: rediscovering new tensors by scanning every tensor

At `src/generate_traces.py:507` and `:536`, the current generator does the
equivalent of:

```python
before = set(TensorRegistry._registry.keys())
layer = layer_class(**layer_params)
# Consumer/layer completion bookkeeping and eligible drops happen here.
new_names = set(TensorRegistry._registry.keys()) - before
```

For the MoE prefix, **2,373 mapped graph operations** copy
**757,455,180 + 757,455,181 = 1,514,910,361 keys**. A cheap Slice creating
one output still scans the complete live frontier twice. Views, splits,
transposes, concatenations and slices together spent **42.30 s** on discovery
versus only **2.92 s** in their constructors. Slice alone: **15.16 s** discovery
versus **0.26 s** construction. These operations may emit no instructions but
still pay this generator bookkeeping cost.

The relevant scaling is approximately **sum of live-frontier sizes over
mapped operations**, not just final trace bytes. With A operations and typical
R live names, discovery is roughly O(A × R), plus set difference/allocation
costs. The old full-model diagnostic counted **93.54 billion copied keys**.

The prototype hooks `TensorRegistry.register`, collects registrations only
during the current operation and filters them against the surviving registry
after the existing lifetime sweep. It **does not shorten tensor lifetimes**,
remove checks or ignore implicitly created peer tensors. Work then follows
new registrations instead of the whole frontier. The current constructors do
not drop registry entries; general equivalence would additionally need tests
for preexisting-name drop/recreation and exceptional paths before production
adoption. It is not a substitute for the separate canary/history memory fix.

A synthetic, warm-hash microbenchmark illustrates the algorithmic problem:
two snapshots + difference + teardown took **1.47 ms** at 10,000 live names,
**18.58 ms** at 100,000 and **129.05 ms** at 550,000, even when only **one**
name was new. Filtering 1,024 new names stayed about **25–43 microseconds**
across these sizes. This primitive excludes the new registration callback and
list-append cost; it is not a prediction of whole-stage time.

### Bottleneck 2: repeated address/layout work and string-based arithmetic

Call-level profiling of the unchanged MoE run found:

| Hot path | Calls for this one prefix | Meaning |
|---|---:|---|
| `Tensor.get_physical_address` | **3,467,472** | Recompute the bank-to-byte-count dictionary for a requested tile range |
| `eval` | **3,991,735** | Predominantly compile/evaluate textual dimension products in size checks |
| `Tensor.map_to_memory` | 550,576 | Materialize bank layouts, especially split-K private partial tensors |
| `Tensor.slice` | 1,198,496 | Create tile descriptors |
| Root `logging.debug` | **7,772,579** | Suppressed dispatch still runs at INFO; argument formatting happens first |
| `Instruction.render` / `TraceWriter.write` | **3,801,104 each** | Format and submit every emitted line |

Address resolution in `src/core_level/common/tensor.py:278` intersects a tile
range with bank blocks, clips each dimension, accumulates bytes by bank, then
asserts that the byte total matches the requested range. For example,
`eval("*".join(map(str, [8, 1024])))` constructs `"8*1024"`, compiles it and
evaluates it just to obtain 8192. `math.prod([8, 1024])` performs integer
arithmetic directly; the bounds and byte-total assertion can remain intact.
About **3.47 million** profiled eval calls originate in the address helpers,
and another **502,800** in reduction instruction generation. The isolated
product prototype retains assertions; it does not run Python with `-O`.
It rewrites only the exact dimension-product pattern, not arbitrary eval or
the separate View/Transpose list-comprehension expressions. Valid integer,
nonempty dimensions are an important equivalence precondition.

Weight addresses are recomputed in Linear `create_tiles`, again in `map_ops`
to choose the core, and again while generating READ instructions. Input tiles
are reused across output-column tiles too. `Tile.get_physical_address` simply
delegates to its parent, without a cache. A **bounded operator-local** reuse
scheme or direct regular-layout arithmetic could remove work. It must account
for remapping/aliasing and avoid turning millions of address dictionaries into
a persistent memory cache. No address-caching prototype was tested here.

The cProfile address path took 39.06 s inclusive and eval 18.48 s inclusive;
those times **overlap**, include profiler overhead and are not native seconds
to subtract. A separate primitive product test was 53–61× faster, while the
actual products-only stage improvement was only 12.6%, because other work
remains.

### Bottleneck 3: building DEBUG messages that will never be displayed

Code such as `logging.debug("Read {} bytes from bank {}".format(size, bank))`
formats the message **before** logging checks whether DEBUG is enabled.
This repeats in instruction factories, tile creation, mapping and barriers.
Group formatting can be expensive too. Separately, repeated barrier-group
hashing stringifies participating cores; the profile records **11.72 million
`Core.__str__` calls**. These are not all DEBUG-formatting calls. Root and
Logger DEBUG timings are nested, so they must not be added.

The INFO-only counterfactual removes selected `logging.debug` statements from
source-backed, closure-free core methods in memory, avoiding both argument
formatting and suppressed dispatch. Its extra 5.96-second saving is measured,
not a claim that all logging time disappears. A real implementation should
use lazy logging arguments and guard expensive group formatting, **retaining
DEBUG behavior when enabled**. Warning/error/canary logging must stay intact.

### What is not the main cause, and what changes the cost

- **Numerical inference:** Stage 2 models work by generating metadata and
  instructions. The tile GEMMs are not numerical GPU/CPU matrix multiplications.
- **Disk writes:** native controls used about 97–99% of one CPU, under 1 second
  of kernel CPU and zero major page faults/child swap. The profiled buffered
  file-write method itself used 0.55 s; the full Python writer path used 7.78 s
  inclusive. Formatting, encoding and per-line bookkeeping can be improved,
  but disk waiting did not dominate these warm-cache local-disk experiments.
  Slow remote storage or synchronous durability requirements can change this.
- **Autotile search:** profiled Linear + GroupedLinear autotiling totalled
  0.79 s inclusive, versus expensive tile/layout materialization and emission.
  The earlier full diagnostic likewise measured only 14.55 s of autotiling.
- **Instruction count alone:** the dense prefix emits just 7.0% fewer
  instructions relative to MoE, but maps only **1,568 vs 2,373** operations
  and copies **791 million vs 1,515 million** registry keys. Its 89.66-second
  native time versus 132–134 seconds reflects substantially different
  bookkeeping, not just fewer output lines. These prefixes also differ in
  fixed/preamble work; this is an observation, not an isolated MoE causal test.

Configuration sensitivity follows the actual tensor decomposition. For a
Linear of local dimensions M × K × N with tile sizes Tm/Tk/Tn, tile GEMMs
number approximately `ceil(M/Tm) * ceil(K/Tk) * ceil(N/Tn)`. When split-K is
used, that is also the private-partial tensor count. More tiles increase
construction, address queries, instructions **and** the live registry scanned
by later metadata operations. GroupedLinear sums this work over groups/experts.

`bsz`, hidden/expert dimensions, attention sequence/context length, selected
layers/iteration, DP/TP/SP/EP partitioning, routed expert occupancy, communication
mode and active MLAQ/MLAKV settings in `configs/tiling.json` affect these counts.
Changing the currently unused Linear/GroupedLinear defaults in that file does
not change their autotiled decomposition. Increasing batch size
may initially remain within the same ceil-based tile count, then jump at tile
boundaries. Reducing Tk can multiply partials/address work; its effect on the
global frontier can amplify registry scanning too. More nodes split some work
but also duplicate weights/control operations and expand collective groups:
they do not automatically speed this single Python mapper. `gemm_rate`,
`elem_rate`, `bytes_per_packet` and NoC routing affect downstream stages, **not
this Stage-2 generator's tile-emission throughput**. Memory pressure/swapping
can amplify runtime, but neither explains these measured runs.

### Recommended implementation order and validation boundary

1. **Incremental registration discovery:** largest demonstrated benefit.
   Preserve the existing layer/last-consumer gate and canary; test implicit
   collective peer creation, UID reuse, duplicate/recreated names and failures.
2. **Integer dimension products:** small, localized change with a separately
   measured benefit. Preserve bounds/byte checks and reject invalid dimensions;
   cover empty/zero dimensions, ragged boundaries and supported integer types.
3. **Lazy/guarded DEBUG work:** measured additional saving; test INFO and DEBUG
   output separately, with warnings/canaries unchanged.
4. **Bounded address-result reuse / regular layout descriptors:** likely the
   next construction hotspot, but no native isolated saving quantified yet.
   Preserve bank ordering, byte counts, aliasing and invalidation on remap.
5. **Reduce short-lived instruction/container work and repeated barrier-group
   hashing:** lower-priority candidates after the above. Share only safe,
   bounded data; do not restore full-run instruction retention or alter IDs,
   dependencies, barrier membership or output order.

All eleven measured cases completed without warning-like lines across
**58 audited logs per case** and without child swap. Every MoE prototype,
control repeat and observer matched **all 2,016 trace hashes, all 56 node-stat
files and both 1,000-operation checkpoints** against the native reference.
The dense profiler matched its own dense native reference and checkpoint.
Tiny add/view/alltoall/subgroup fixtures also matched across variants; the
wrapper test suite passed **101 tests**. This is output equivalence on sampled
inputs, not a proof for every workload or independent numerical accuracy.
Before adopting production changes, repeat multicast/late-peer/recreation
tests and fresh full-model parity/performance validation. Selecting one layer
changes barrier/preamble context; do not concatenate these outputs or promise
the full run will also be 4.7× faster.

Raw isolated runs: `/tmp/wse-stage2-runtime.mztnZB/`. Durable local/gitignored
evidence: `wrapper/profiling/wse_stage2_runtime_20261009/measurements.json`,
with frozen drivers, metadata/input hashes, GNU time, 1-second sample CSVs,
trace inventories, primitive benchmark and raw `.pstats`/call summaries.
Reproducible helpers: `wrapper/tests/profile_stage2_runtime.py` and
`wrapper/tests/summarize_stage2_runtime.py`, using the existing isolated
`profile_stage2.py` launcher. Saved wrapper runs/examples and production WG
source were not edited.

**Profiler limitations:** cProfile jobs took 205.00/155.45 s and peaked at
5.637/5.270 GiB for MoE/dense, versus native 132–134/89.66 s and
1.896/1.820 GiB. Retained dynamic eval code objects and profiler bookkeeping
inflate memory; profile export also adds post-generation time. Equal
`<string>:1` eval-code keys collide in pstats export, so reported total calls
and total self time are not an exhaustive accounting partition. Named hot-path
counts, non-cProfile scalar timers and native A/B controls are the reliable
quantitative evidence used above; inclusive profile times only identify paths.

## WSE Stage 2: full-model investigation

Status: completed. Three full-size runs, 2026-10-08–09 (Europe/Zurich).

**Main result:** buffered streaming saved **26.81 GiB (80%)** of peak RAM.
The remaining memory growth is mostly retained tensor-name history, not
instruction buffers. The largest measured runtime opportunity is eliminating
repeated full-registry discovery scans.

### Scope

DeepSeekv3, fp16, batch size 8, `decode0`, **all 61 transformer layers plus
the LM head**, 56 WSE nodes
(`7 × 8`) and 2,016 cores (`6 × 6` per node), alltoall MoE communication.
This is one full decode iteration, not all ten autoregressive iterations.
Stage 1 is reused; neither the adapter nor NoC simulation is part of this
measurement. No further memory optimization is being implemented here.
This is the retained `ref_core_small` workload with **bsz=8**, not the
`wrapper/config.toml` default **bsz=1024**. The measured 6.71-GiB peak must not
be used as a budget for that much larger default workload.

The Stage-1 inputs were copied into an isolated experiment directory and
matched against all 112 original input hashes. Generator source is frozen per
run. Original wrapper traces, results and generation manifests are untouched.

### Experiment design

1. Native buffered-streaming run: unmodified generator, external sampling only.
2. Native in-memory reference: same generator/input, `--trace_storage memory`.
   This is the retained-text reference for a paired full-size comparison.
3. Diagnostic streaming replay: hooks compiled in memory, bounded counters,
   operation-phase timers, statistical stack samples and a few deep object walks.
   Its observer-inflated peak will not be treated as a native memory measurement.

Runs are sequential to avoid contention between the large workload processes.
Short diagnostic-helper tests may overlap a native run; timings are operational
measurements, not a controlled CPU-frequency benchmark.

External sampling every 0.5 seconds records RSS, kernel RSS high-water mark,
PSS, anonymous/private pages, swap, machine headroom, CPU time, file descriptors,
output growth and the latest mapping operation. GNU time separately records
each child process's peak RSS and user/system/wall time. Output hashes and
instruction counts are calculated after child timing has stopped.

RSS, Python object payload and disk/file-cache use are different metrics.
Payload estimates will not be presented as exact physical-RSS partitions.

### Results

Both native full-size runs completed successfully. All **2,016 core files**
and **56 per-node statistics files** are byte-identical, and all **143**
1,000-operation checkpoints match in layer, live tensors, instruction count
and export progress. The diagnostic streaming replay also completed and
matched all the same outputs and checkpoints. The warning audit checked
58 console/per-node log files per run: **zero warning-like lines**, including
unsupported operations and tensor-recreation canaries. All three exited 0.

| Full Stage-2 mode | Peak child RSS (GNU time) | Child wall duration |
|---|---:|---:|
| Retained instruction text (`memory`) | 33.520851 GiB | 2h 26m 40s |
| Buffered instruction streaming (`stream`) | 6.709641 GiB | 2h 12m 04s |
| Difference in this matched pair | **26.811211 GiB / 79.984% less** | **14m 36s / 9.955% shorter** |

The diagnostic replay took **2h 21m 24s**, with an observer-inflated peak of
**7.809 GiB**. Deep object walks alone took 64.74 s and temporarily built large
visited-ID sets. This is not the production peak: use **6.710 GiB** for native
streaming. The diagnostic replay also used no observed child swap.

![Measured native memory curves](profiling/wse_stage2_full_20261008/native_memory_curves.png)

The memory result directly compares the two storage modes on identical inputs
and generator source. This is one sequential timing pair, not a pinned-CPU
benchmark or a guarantee of a 10% speedup on other runs. CPUs were not pinned;
the external sampler also has small, RSS-dependent overhead. The in-memory
reference's user/system time was 8,659.57 / 15.75 s. Neither native process
used observed swap. Minimum host `MemAvailable` was 24.82 GiB for the reference
and 51.72 GiB for streaming, on this 62.43-GiB machine.

| Native streaming measurement | Result |
|---|---:|
| GNU time wall duration | 2h 12m 04s |
| GNU time peak child RSS | 7,035,568 KiB / 6.709641 GiB |
| Externally observed RSS high-water mark | 7,037,308 KiB / 6.711300 GiB |
| Trace files | 2,016 |
| Instructions | 229,758,768 |
| Trace bytes | 15,329,788,588 / 14.276978 GiB |
| Observed child swap | 0 |
| Warning-like lines | 0 |
| Maximum observed open file descriptors | 70 |
| Maximum observed child threads | 1 |

RSS was sampled every 0.5 seconds. The small difference between GNU time and
procfs high-water marks is about 1.7 MiB, not a meaningful memory change;
use GNU time consistently for the paired result. Peak sampling occurred near
the final decode60/LM-head transition. Short step-and-settle peaks occurred
around layers 10, 19, 20, 37 and 40; the diagnostic replay attributes these to
history-container resizing, as described below. The native generator spent 7,895.07 s in user code and 20.58 s in the
kernel, versus 7,924 s wall time. File accounting/hashing took another 12.35 s
outside that child timing.

#### Accounting for the removed instruction text

A post-run scan of every instruction verified ASCII text, complete newlines,
line counts and file sizes. On this CPython 3.12 build, an ASCII string has
a 41-byte header; a rendered instruction does not retain the export newline.

| Former retained allocation | Full-run allocation model |
|---|---:|
| Instruction strings, raw `sys.getsizeof` | 22.836 GiB |
| Instruction strings, rounded to 16-byte allocation blocks | 24.553 GiB |
| Per-core instruction lists, including append spare capacity | 1.811 GiB |
| Rounded strings + lists | **26.364 GiB** |
| Actual paired peak-RSS reduction | **26.811 GiB** |

All instruction strings fit within the 512-byte small-object threshold.
The model is consistent with the measured saving, but is not an exact RSS
subtraction: allocator pools, fragmentation and the timing of releases differ
between storage modes. The older roughly 26-GiB *total Stage-2* recording was
a different historical measurement. On the current matched workload, retained
text mode peaks at 33.52 GiB; **26.81 GiB is the saving**, not its total peak.

### Remaining memory: measured object checkpoints

These are full-run object checkpoints, not additional native peak benchmarks.
Object sizes exclude allocator rounding/spare pages unless explicitly stated.

#### Setup and live frontier

The unique source-graph payload is **599.52 MiB**. Selected-operation
attributes add **113.77 MiB**, consumer counters **29.33 MiB**, and the
topological traversal list **1.42 MiB**, after shared objects are counted once.
The synchronization overlay is already discarded by production code after
building the traversal; deleting it again is not an optimization opportunity.
Setup RSS before the diagnostic walk is approximately **0.95 GiB**.

| Before the layer-completion sweep | decode0: dense | decode3: MoE | decode30: MoE | decode60: MoE |
|---|---:|---:|---:|---:|
| Live tensors | 515,632 | 560,058 | 566,234 | 554,301 |
| Private partial tensors | 507,904 | 541,952 | 548,096 | 541,440 |
| Weight tensors | 504 | 569 | 575 | 569 |
| Total live non-string metadata, including registry table | 932.43 MiB | 998.33 MiB | 1,008.24 MiB | 996.42 MiB |
| Partial-tensor metadata | 585.25 MiB | 622.14 MiB | 628.79 MiB | 621.58 MiB |
| Weight-tensor metadata | 246.14 MiB | 261.32 MiB | 264.30 MiB | 261.07 MiB |
| Other tensor metadata | 86.38 MiB | 100.21 MiB | 100.49 MiB | 99.10 MiB |

For decode3, dictionaries account for approximately **605 MiB**, lists
**176 MiB** and coordinate tuples **146 MiB**. Tensor object headers themselves
account for only **26 MiB**. There are about 3.15 million dictionaries and
2.74 million tuples in this live frontier. Shared non-string objects are charged
once to the first encountered category, so category attribution is approximate;
the unique total is order-independent. Weight tensors are only about 0.1% of
the object count but about a quarter of the payload: each describes many
bank-layout blocks. Counting tensors alone is therefore not a memory model.

After the decode0 sweep, live tensors drop from 515,632 to **5,432**, while
the birth dictionary retains **515,632** names and the canary **510,200**.
RSS remains around **1.94 GiB**. This is not proof of a live-object leak:
Python can retain freed pools for reuse, and surviving names can pin arenas.
The final cleanup/allocator snapshots quantify this further below. The diagnostic
deep walks themselves temporarily allocate large visited-ID sets; their peaks
are explicitly labelled and are not the native streaming peak.

The largest operation-end live count was **578,552 tensors** at decode35
dispatch. These few deep checkpoints are not exhaustive maxima of every
metadata type. They establish that the approximately 1-GiB live frontier is
similar early, midway and late in the run, while RSS continues to climb.
The LM-head frontier is much smaller: **57,512 tensors / 107.41 MiB**.
At final mapping completion the live tensor count is **zero**. Streaming
checkpoints contain zero retained instruction strings, zero queued operations
and zero bank-debug tile history; the empty per-core trace lists total 110 KiB.

#### Retained tensor-name history: the main remaining growth

The complete replay recorded **33,833,640 unique tensor births**, including
**33,080,864 private partial sums (97.78%)**, 34,663 weights and 718,113 other
tensors. Both the birth dictionary and dropped-name canary retain all these
identities at the end, despite the live registry being empty.

| Final history component | Size/model |
|---|---:|
| Unique name strings, raw payload | 2.743 GiB |
| Same strings, rounded allocation blocks | 2.994 GiB |
| `birth_layer` dictionary table | 0.917 GiB |
| `TensorRegistry._dropped` set table | 1.000 GiB |
| Rounded names + the two tables | **4.911 GiB** |

Names are shared between these containers: **do not count them twice**.
The average here is approximately **156 bytes per created name**, including
its share of the two final tables. This coefficient is workload/CPython-specific;
container resizing makes its scaling stepwise. It explains most of the 6.71-GiB
native peak. The setup graph/control payload is about **0.727 GiB**, while live
layouts contribute roughly **0.9–1.0 GiB** at the measured MoE frontiers.
These are differently timed object/allocation measurements, with some shared
names and additional allocator overhead; they are **not an additive exact RSS
pie chart**.

#### Short peaks: table resizing

History-capacity events and phase-labelled high-water marks now explain the
major short peaks in the native memory curve:

| Mapping point | Growing container | Old → new capacity | Temporary old table |
|---|---|---:|---:|
| decode10 attention `wkvb1` | Birth dictionary | 117.33 → 234.67 MiB | 117.33 MiB |
| decode18 MoE completion | Dropped-name set | 256 → 512 MiB | 256 MiB |
| decode20 attention `wkvb1` | Birth dictionary | 234.67 → 469.33 MiB | 234.67 MiB |
| decode36 MoE completion | Dropped-name set | 512 → 1,024 MiB | 512 MiB |
| decode40 attention `wkvb2` | Birth dictionary | 469.33 → 938.67 MiB | 469.33 MiB |

Old and new tables coexist while entries are moved. Canary growth is recorded
in the layer-sweep lifetime phase; birth-dictionary growth in birth bookkeeping.
For example, the decode36 resize reaches **5.67 GiB** in the diagnostic process
then settles to **5.17 GiB**; decode40 reaches **6.22 GiB** then **5.76 GiB**.
These are diagnostic event readings, not replacements for the native benchmark.
The native curve has the same approximately half-GiB and 0.46-GiB transients.
Its latest printed operation can already be in the following layer, hence the
apparent layer19/layer37 labels for the decode18/decode36 completion sweeps.

#### Allocator spare memory and end-of-run release

Just before the final LM-head sweep, the diagnostic process has **6.732 GiB
RSS**. CPython's small-object arenas account for **4.604 GiB**, of which
**3.664 GiB** is allocated blocks and **0.882 GiB** is available blocks/unused
pools. The birth/canary tables add **1.917 GiB** outside that arena accounting.
Other libc allocations, interpreter/import state and mappings explain the
remaining difference. The allocated-block figure already contains strings,
graph objects and layouts: it must not be added to those payload estimates.

| Diagnostic cleanup boundary | Current RSS |
|---|---:|
| Mapping complete; zero live tensors, histories retained | 6.732 GiB |
| After registry/canary reset; birth history still retained | 5.732 GiB |
| After generator function returns; birth/control locals released | 3.011 GiB |
| After explicit cyclic GC | 2.983 GiB |
| After libc `malloc_trim(0)` | 2.868 GiB |
| After global source graph release + GC + trim | 2.316 GiB |

The approximately 1-GiB first reduction matches the dropped-set table; its
strings remain referenced by the birth dictionary. Returning releases that
dictionary and many strings. Ordinary GC then saves only about **30 MiB**;
libc trimming saves another **118 MiB**, not the multi-GiB live histories.

After graph release, CPython still owns **2.271 GiB** of small-object arenas,
but only **44.16 MiB** of allocated blocks; **2.132 GiB** is unused pools.
Sparse surviving allocations can prevent otherwise mostly empty arenas from
being returned. This is real allocator retention in the diagnostic process,
not evidence that millions of tensor objects remain live. The observer affects
allocation history, so its precise cleanup RSS is not a native prediction.
Process exit releases these pages; routine trimming is not a substitute for
fixing intentionally retained histories.

### Remaining runtime: full diagnostic totals

There are **143,149 mapped graph operations**, plus **522 Stage-1 barrier
gates**, expanded into 229.76 million core instructions. A graph operation is
not one emitted instruction: a tiled GEMM generates many reads, compute steps,
partial-sum operations and synchronization instructions.

| Timed mapping phase | Diagnostic wall time | Share of timed phases |
|---|---:|---:|
| First full-registry key snapshot | 22m 25s | 16.17% |
| Second key snapshot + set difference | 42m 56s | 30.97% |
| Operator construction: tiling/layout/op creation/emission | 60m 20s | 43.52% |
| Statistics boundary, including shifted teardown | 8m 29s | 6.12% |
| Cross-operation barriers + Stage-1 gates | 3m 06s | 2.24% |
| Lifetime/birth/input/export bookkeeping | 1m 22s | 0.99% |
| Total timed mapping phases | **138m 37s** | 100% |

Setup, explicit deep walks and observer work outside those phases account for
the rest of the 141m 24s diagnostic job. These phase times include instrumentation
overhead and should not be subtracted directly from the 132m native duration.

#### Repeated registry discovery

Production code builds `set(TensorRegistry._registry.keys())` before every
processable graph operation, then builds it again to discover new tensors.
The replay counts **46,768,261,219 + 46,768,264,636 = 93,536,525,855 copied
keys**, or approximately **653,421 per mapped operation** across both snapshots.
Set difference performs additional membership work beyond this copied-key count.
This discovery takes **65m 20s / 47.14%** of timed mapping phases.

Even cheap metadata operations pay for scanning the large global frontier:

| Operator kind | Constructor time | Registry discovery time |
|---|---:|---:|
| View | 109 s | 456 s |
| Transpose | 59 s | 228 s |
| Concat | 72 s | 717 s |
| Slice | 31 s | 807 s |

An incremental per-operation registration list could replace these scans.
It must observe implicit peer registrations as well as ordinary outputs.
The two snapshot sets are approximately **16 MiB each** near a large frontier:
this is primarily a **runtime** opportunity, not several GiB of direct RAM.

#### Operator construction and addressing

Linear constructors take **2,420 s** and grouped-linear constructors **784 s**.
Within their method timings, linear `create_tiles`/`map_ops` take
**1,016 / 1,267 s**, and grouped linear **282 / 436 s**. Method timings are
inclusive; do not add them to constructor totals or blindly sum nested methods.
Together these two constructor kinds account for approximately **89%** of
constructor time. Creating tiles materializes private partial tensors and
bank layouts; mapping operations repeatedly resolves addresses and formats
the hundreds of millions of emitted instructions.

Autotiling is **not the dominant cost here**: measured linear/grouped
`autotile` methods together take only **14.55 s**. This conclusion is specific
to the measured decode configuration; different tiling searches can differ.

Statistical stacks identify repeated address calculations, including the
string-building `eval("*".join(...))` bounds/accounting assertions in
`tensor.py`. Their percentages are not exact CPU shares: delayed GIL-bound
samples often land on a diagnostic probe just after a long set operation.
Explicit phase timers are the quantitative source; stack locations support
source-level explanations.

There is an additional phase-boundary limitation: diagnostic `locals()` calls
materialize a frame dictionary. On this CPython version, that dictionary can
hold the preceding `registry_before` set/layer until the next refresh. A small
destructor probe confirms the delayed release. Thus some teardown cost moves
from the snapshot/constructor assignment into the statistics boundary. Do not
interpret the diagnostic `stats` phase as pure file-logging time, or its small
retained-reference overhead as native generator RAM. Snapshot/discovery versus
construction/teardown remains the useful broad runtime split; the exact copied
key counts and object/table sizes are unaffected. Native processes contain no
such hooks and supply the reported peaks and total runtimes.

### Recommended next work (not implemented in this investigation)

| Priority | Change | Main opportunity and safety requirements |
|---|---|---|
| 1: memory | Bound birth history and compact the dropped-name canary | Targets most of the **4.91-GiB** history allocation. Pruning birth records alone primarily removes its **0.92-GiB** table because the canary still holds the strings. Compact exact private identities and prune births together; retain recreation detection. |
| 2: runtime | Incremental registration tracking | Targets the **47%** registry-discovery phase; replacement is not free, so this is an opportunity, not a guaranteed speedup. Capture implicit collective-peer allocations too. Direct set memory saving is only tens of MiB. |
| 3: memory + runtime | Release proven operator-private partials and weights after mapping/statistics | Targets roughly **0.85–0.90 GiB** of live partial/weight payload at MoE checkpoints and reduces later registry scans. Preserve public tensors until all explicit and implicit collective users finish. RSS saving depends on allocator reuse. |
| 4: memory + runtime | Compact regular bank layouts; use affine descriptors where valid | Dictionaries/lists/coordinate tuples dominate the roughly 1-GiB frontier. Keep explicit representations for irregular or aliased layouts; preserve all bank/address/byte semantics. |
| 5: runtime | Replace string-building `eval` products with integer arithmetic; hoist repeated calculations | Address-resolution stacks show frequent bounds/byte assertions. Use `math.prod` or equivalent, retaining the checks; benchmark separately rather than inferring a precise speedup from biased stacks. |
| 6: smaller baseline | Reduce duplicate graph/control metadata | Approximately 0.73-GiB setup payload is a lower priority than cumulative histories. The barrier overlay is already freed. |

For priority 1, deleting dictionary entries only at the end will not solve peak
memory; deletion also need not shrink a table immediately. Keep live history
bounded continuously and measure table capacity. A new string→ID dictionary
or a Python tuple per dead tensor could simply move the problem. Private
operator completion flags, packed IDs or exact bitmaps are candidates, provided
UID recreation still triggers the same correctness protection.

Priorities 2 and 3 have overlapping runtime benefits; **do not add their
estimated savings**. More aggressive lifetimes must first distinguish private
partials/weights from public tensors fetched implicitly by communication layers.

Before accepting any change: preserve tiny add/view/alltoall/multicast/subgroup
and late-peer tests, test intentional dropped-tensor recreation detection,
check layout bounds/byte totals, then compare all **2,016 full traces** and
**56 node statistics** plus memory/runtime. If output semantics change, adapter
and NoC validations are required too. Byte parity here validates the streaming
change against retained-text mode; it is not an independent proof of numerical
model or hardware accuracy.

### What these allocations represent

Stage 2 does not execute numerical inference or allocate dense model-weight
arrays. It constructs Python objects describing tensors, their tile-to-bank
layouts and the instructions a future simulator will execute. A tensor with
a large numerical shape can therefore have little metadata, whereas a heavily
tiled tensor can require many dictionaries, lists and small coordinate objects.

The streaming change removes the growing lists of rendered instruction text.
It still formats and emits every instruction; it does not remove the mapping,
address calculation, synchronization or tensor-lifetime work needed to produce
that instruction. Its direct bounded buffer budget is 64 handles × 64 KiB,
or 4 MiB, rather than a buffer proportional to the whole model.

Two different tensor populations need to be distinguished:

- **Live tensors and layouts:** objects still needed by a later operator or
  by an implicit peer access inside a collective. These should grow and shrink.
- **Retained tensor-name history:** `birth_layer` remembers where names were
  created, while `TensorRegistry._dropped` remembers names that were released
  so an accidental recreation produces a canary warning. The current code
  retains both histories until the generator finishes, even after the tensor
  and its layout have been freed.

A split-K linear operator is particularly important. With tensor dimensions
`M × K` and `K × N`, and tile dimensions `Tm × Tk × Tn`, the current split-K
path creates approximately

`ceil(M/Tm) × ceil(K/Tk) × ceil(N/Tn)`

private partial-sum tensors. Grouped linear also multiplies by `ceil(B/Tb)`.
This formula applies when K is actually split, not to the unsplit path. Each
partial has a Python identity and layout; its name can outlive those objects
in both history structures. Shared string objects must be counted once, not
once per container that references them.
Here `B` is the grouped operator's dimension; it can describe heads/groups
rather than being identical to the workload's global request batch size.

### Interpreting configuration sensitivity

- More selected layers increase cumulative instructions and created-name
  history. They need not multiply the *live* frontier by the same amount.
- Batch size, sequence length, expert routing and DP/TP/SP change per-node
  shapes. Tile counts involve ceilings, so memory changes can be discontinuous.
- Smaller tiles, especially splitting K into more pieces, can create many more
  partial tensors and metadata entries even if the numerical model is unchanged.
- Node/core grids influence sharding, placement and barrier participation.
  More cores are not automatically a host-RAM saving: fragmentation and
  instruction/collective counts also change.
- fp8 does not halve Python-object overhead. It can change tiling and modeled
  traffic, but metadata size depends mainly on object counts and layouts.
- `bytes_per_packet`, `gemm_rate`, `elem_rate` and `max_trace_gib` are downstream
  adapter/wrapper controls, not knobs that reduce Stage-2 tensor metadata.
  For fresh generation the wrapper checks the trace-size cap **after** Stage 2
  completes; it cannot prevent a Stage-2 RAM failure.
- Selected-layer runs still load the complete Stage-1 graph, so there is a
  graph/import baseline even when few layers are mapped.
- `trace_layers = "all"` means all model layers in the selected iteration,
  not all autoregressive decode iterations. Increasing `decode_len` does not
  automatically multiply this one `--iter decode0` Stage-2 job by that count;
  another selected iteration can nevertheless have different attention shapes.

Stage 2 and NoC simulation execute sequentially in the wrapper: their peaks
should not be added as though both large processes ran concurrently. The
machine's physical RAM is also distinct from the virtual WSE's memory banks.

### Evidence and reproduction

Durable evidence: [profiling/wse_stage2_full_20261008/measurements.json](profiling/wse_stage2_full_20261008/measurements.json).
The same directory includes all three input/source metadata files, GNU time
records, the common 2,016-file hash/line/byte inventory, native 5-second-max
memory curves, per-layer summaries, text allocation model and the exact frozen
diagnostic driver/instrumented function. Detailed checkpoints, phase/method
totals, allocator snapshots, bounded operation summaries and stack locations
are included in `measurements.json`.

Raw 0.5-second samples, operation-level timings, frozen inputs/source, logs
and generated traces remain in `/tmp/wse-stage2-full.KfB731/`.
This raw directory is temporary and may not survive machine cleanup/reboot;
the durable directory contains the compact evidence needed for this report.

Native run progress: `stream_native/progress.json`.
Continuous samples: `stream_native/samples.csv`.
Full generator log: `stream_native/stage2.log`.
Completed reference/replay cases: `memory_native/` and `stream_diagnostic/`.

Profiler: `wrapper/tests/profile_stage2.py`.
Diagnostic driver: `wrapper/tests/diagnostic_stage2.py`.
Helper regressions: `python -m pytest wrapper/tests/test_profile_stage2.py -q`.
The complete wrapper test suite passed **89 tests**, including the new profiling
helpers and four tiny native-vs-diagnostic parity runs. A monitor-only procfs
permission race on child exit is handled and counted; its regression assertion
allows additional genuine exit races. No generator defect or semantic mismatch
was observed in these three full jobs, and no additional production optimization
was made. No Stage-1/adapter/NoC full run was performed for this investigation.

Example isolated measurement (use a new output directory):

```bash
python wrapper/tests/profile_stage2.py \
  --inputs wrapper/run/deepseekv3_decode0_alltoall_bpp0/core_level/wse_wg \
  --output /tmp/my-new-stage2-profile --storage stream --layers all
```

Use `--storage memory` for the retained-text comparison and
`--driver wrapper/tests/diagnostic_stage2.py` for the diagnostic replay. Inputs must have
the retained `decode0` Stage-1 node/graph files. The profiler freezes source,
uses a private working directory, and does not replace wrapper outputs.

## Numeric dependency IDs — measured saved-run replay, 2026-10-08

The core bpp=0 adapter can now write **numeric dependency references** while
retaining original OP names and order. TraceProtocol reads these IDs directly,
without building its model-wide name-to-ID dictionary. The wrapper selects this
path automatically for `core_level` and `bytes_per_packet=0`; standalone users
can pass `--numeric_ids`. Named input remains supported, including node-level
and positive-bpp paths. Only TraceProtocol was changed inside NoC Sim; engine,
packet storage, routing, arbitration, and cycle widths were not changed.

### Paired full-size NoC measurements

Generation, placement optimization, and topology mapping were skipped. The
numeric adapter reread the saved **14.22-GiB / 2,016-file** trace tree into a
separate directory; the original DAG/results were preserved. Both replays use
the same Cores2016 topology, DijkstraRouting, MinimumAverageArbiter, one repeat,
and `OMP_NUM_THREADS=1`. This is the older saved DeepSeek workload: **139,470,918
operations, 412,784,897 edges, 73,098,681 packets, 794,006 cycles**. It is not the
later 139,616,822-operation semantic-regression generation.

| Measurement | Named dependencies, pre-change binary | Numeric dependencies |
|---|---:|---:|
| NoC process peak RSS, GNU time | **17.927830 GiB** | **13.640701 GiB** |
| Exact peak RSS | 18,798,692 KiB | 14,303,312 KiB |
| NoC wall time | 509.07 s / 8m29.07s | 276.48 s / 4m36.48s |
| Simulator swap | 0 | 0 |
| DAG size | 11.699679 GiB | 9.221398 GiB |

**Measured whole-process saving: 4.287128 GiB / 23.91%.** The input DAG also
shrinks by **2.478281 GiB / 21.18%**. The observed runtime improvement is not a
controlled CPU/I/O benchmark: the named replay overlapped adapter conversion,
whereas numeric simulation began after conversion. Phase measurements still
show that dependency loading is substantially cheaper.

| NoC phase | Named approximate duration | Numeric approximate duration | Named peak RAM | Numeric peak RAM |
|---|---:|---:|---:|---:|
| Construction/loading | 340.4 s | 130.3 s | 17.93 GiB | about 10.71 GiB |
| Simulation execution | 148.6 s | 129.4 s | 15.77 GiB | **13.64 GiB** |
| Export/destruction | 20.1 s | 16.8 s | 13.19 GiB | 13.19 GiB |

Durations use externally observed log boundaries, approximately accurate to one
sample interval. The sampler targets 0.5 seconds and records RSS/PSS plus
`VmHWM`. Short reallocations were missed by instantaneous RSS samples:
numeric loading sampled at most 10.605 GiB but recorded a 10.712-GiB high-water
mark; execution sampled at most 13.189 GiB but its high-water mark rose to
13.641 GiB, matching GNU time. The kernel whole-process peak is authoritative.
Export RAM is the sampled peak before destruction, not the final teardown RSS.

### The lookup was removed, not moved into Python

The adapter counts emitted regular operations in its existing metadata scan.
It assigns dense IDs in the unchanged OP order and reserves the final ID range
for shared barrier gates. During construction it translates references using
**only the current core's lookup**, then spools numeric gate contributions for
external merging. Dropped instructions inherit their predecessors; multicast
maps to every emitted packet operation. No full-model Python UID dictionary is
created. Existing global barrier metadata is still needed.

Measured standalone adapter peak was **998,548 KiB / 0.952290 GiB**, with zero
swap: it remains around the previous one-GiB envelope. This is not a paired
adapter-memory benchmark, but it directly rules out moving the 7.36-GiB lookup
into Python for this workload. Memory still depends on barrier metadata and the
largest individual core trace, so highly skewed traces need separate profiling.

Numeric conversion took **912.26 s / 15m12.26s**: metadata scan 223.1 s, build
611.7 s, gate-cycle check 5.6 s, and remaining merge/export/cleanup approximately
72 s. The historical same-input named conversion took 703.1 s; counting emitted
transfers and translating/spooling IDs add adapter work. Do not infer a guaranteed
whole-wrapper speedup from the NoC-only timing improvement. The unchanged
large-DAG advisory was emitted; it is not a parsing or correctness failure.

### New NoC memory bottlenecks

The previous measured **7.355456-GiB name lookup allocation is absent**;
the numeric loader reports `name lookup entries: 0`. The whole-process peak
does not decrease by that full amount because execution now sets the peak.

| Remaining component | Payload for this workload | Scaling |
|---|---:|---|
| Operation records, 32 bytes each | **4.156557 GiB** | `32N` |
| Dependency CSR: successor IDs and 64-bit offsets | **2.576883 GiB** | `4E + 8(N+1)` |
| Original name bytes and 64-bit offsets | **2.553947 GiB** | `S + 8(N+1)` |
| **Persistent graph/name subtotal** | **9.287387 GiB** | `48N + 4E + S + 16` |
| Retained packet history, including protocol pid→op mapping | **3.540079 GiB** | `52P` |
| Loading-only insertion cursors | **1.039139 GiB** | `8N`; freed before execution |

These are live payload calculations using unchanged type widths and verified
counts, not isolated physical-RSS measurements of each component. The name-byte
count comes from the preceding diagnostic measurement; byte-identical timing
output confirms the same names/order. At export, graph/name and packet payload
sum to **12.827467 GiB**, against **13.192478 GiB** sampled RSS. The remaining
approximately **0.365012 GiB** includes routing/topology/process state, allocator
effects, and resident spare capacity.

The earlier **13.640701-GiB execution high-water mark** also includes a transient
allocation peak. Packet arrays grow by vector reallocation and retain delivered
packet history; their old/new buffers can coexist briefly. This is consistent
with the observed short high-water increase, but the precise allocation that
set it was not separately instrumented. Do not subtract the final packet
payload from an earlier peak and call the difference an exact breakdown.

The strongest remaining targets are:

1. **Disk-backed original names:** numeric dependencies no longer need names
   for lookup. A bounded-memory sidecar/export design could remove up to
   **2.55 GiB** of persistent name payload while preserving original output.
2. **Checked adaptive offsets:** this workload's edge and name-byte counts fit
   unsigned 32-bit offsets. This can remove **1.04 GiB persistent**, with
   automatic 64-bit fallback for larger inputs. Cycle timestamps stay 64-bit.
   Name-offset savings overlap disk-backed names.
3. **Operation layout and edge compression:** eliminating record padding offers
   about **0.39 GiB**; successor compression averaging 2 bytes per edge would
   save about **0.77 GiB**, but the achievable encoding/CPU cost remains unmeasured.
4. **Packet retirement/recycling:** up to **3.54 GiB of historical payload**,
   minus live/queued state, is potentially avoidable. This requires separate
   approval for Simulator/all-consuming-protocol changes; it was not implemented.
5. **Cursor reuse or prebuilt CSR:** approximately **1.04 GiB loading-only**.
   Loading is no longer the limiting phase for this input, so this is now less
   valuable for reducing the overall peak than persistent/runtime reductions.

Savings overlap and can move the peak again. The current Stage-2 streaming
pair independently measured 6.710 GiB, but no fresh end-to-end run with every
latest optimization enabled was profiled. The 13.64-GiB NoC result is a
single-combination, saved-input measurement, not a universal wrapper RAM budget.

### Correctness and evidence

- All six non-config result files are **byte-identical**: timings, dependency
  audit, statistics, heatmap, animation, and the topology dump. `config.txt`
  intentionally differs only in the DAG path; all other settings match.
- TraceProtocol reports PASS, all six violation counters zero, and all
  73,098,681 packets delivered. No simulator warnings/errors or swap occurred.
- Small regression coverage: **76 wrapper tests**, **36 loader cases** (each
  successful case also replayed numerically with byte-identical outputs), the
  **23 named-only cases on the pre-change binary**, **9 protocol error cases**,
  legacy adapter mini/corner batteries, and the 64-bit-cycle/32-byte-Op probe.
  Numeric producer tests cover dropped/zero-byte operations, multicast fan-out,
  shared/repeated gates, empty cores, exact dependency restoration, actual
  adapter→simulator replay, malformed IDs/header versions, and format mixing.
- The independent full streaming validator **passed** all 139,470,918
  operations and 412,784,897 dependency edges in **179.35 s**. Its result is
  retained in `validation.json` alongside its progress log.

Durable evidence is under
`wrapper/run/deepseekv3_decode0_alltoall_bpp0/core_level/numeric_ids_20261008_fgFhOK/`:

- `adapter.log`, `adapter.time`, and `adapter/cores2016_decode0.dag`.
- `baseline/` and `numeric/`: exact configs, binary fingerprints, GNU time,
  0.5-second samples, summaries, simulator logs, and results.
- `comparison.json`, `validation.json`, `verification.log`, and recomputable
  `measurement.json` / `analyze.py`.
- `baseline_input/`: a hard link retaining the original named DAG and a copied
  topology, so ordinary future wrapper cleanup cannot remove the replay input.
  Avoid modifying that hard-linked DAG in place.
- `replay_baseline_config.txt` and `replay_numeric_config.txt` target retained
  inputs. Either format can be replayed with the current binary using
  `wrapper/tests/profile_noc_memory.py`; choose a new output directory.

Format and compatibility details: [numeric DAG format](../integration/core_level/NUMERIC_DAG.md).

## Historical measurements and optimization checkpoints

The following dated records preserve the original inputs, resource evidence,
validation coverage and trade-offs. **They are historical, not current sizing
guidance.** In particular, statements that Stage 2 still retains trace lists,
that NoC retains textual dependencies, or that 72–80 GiB is needed for the
baseline refer to the older implementations measured at those dates.
Use the current measurements and full Stage-2 analysis above for latest results.
The SP-AllReduce issue noted in the 2026-10-05 record was fixed in later
semantic regressions; it is not a newly outstanding bug.

### Saved-run NoC memory verification — 2026-10-07

Replayed the existing `deepseekv3_decode0_alltoall_bpp0/core_level` DAG and
topology directly, skipping generation, adaptation, optimization, and mapping.
Existing outputs were preserved. This older saved DAG has **139,470,918 ops /
412,784,897 edges / 73,098,681 packets / 794,006 cycles**, slightly smaller
than the later semantic-regression DAG in the fix-4 section below. This replay
does not revalidate current WG generation semantics.

The **unmodified production simulator** completed in **469.91 s / 7m49.91s**,
exit 0. GNU time recorded **18,799,272 KiB / 17.928383 GiB** peak RSS.
External `/proc` sampling targeted 0.5-s intervals, with some sampling jitter:

| Phase | Approximate duration | Sampled peak RSS |
|---|---:|---:|
| Construction/loading | 320 s | 17.929 GiB |
| Execution until first metrics file | 133 s | 15.769 GiB |
| Remaining export/destruction | 17 s | 13.191 GiB |

Phase boundaries are log observations, not internal timers. Peaks are not
additive. Loading reached the global peak before packet generation. No warning
lines or simulator swap were observed. All packets were delivered; all six
internal violation counters are zero. All seven files are byte-identical to
the original saved results. The independent streaming validator also passed:
**177.71 s / 17.97 MiB**, separate from simulator measurements.

A second, temporary diagnostic executable added checkpoints only to a copied
TraceProtocol source outside the production tree. It measured vector counts,
type widths, resident array pages, and allocator-counter deltas around lookup
reservation/insertion. All seven outputs are byte-identical to production.

| Loading component | Memory accounting |
|---|---:|
| Operation records, 32 bytes each | 4.156557 GiB |
| Successor IDs, 4 bytes per edge | 1.537744 GiB |
| Successor offsets, 8 bytes each | 1.039139 GiB |
| Packed name characters | 1.514808 GiB |
| Name offsets, 8 bytes each | 1.039139 GiB |
| **Persistent graph/name payload** | **9.287387 GiB** |
| Temporary insertion cursors | 1.039139 GiB |
| Temporary lookup entries, measured arena-allocation increase | 6.234836 GiB |
| Temporary lookup buckets, measured mmap-allocation increase | 1.120621 GiB |
| Routing/topology/metrics/process baseline RSS before loading | 0.247105 GiB |

Resident array pages + measured lookup allocations + baseline account for
**17.929103 GiB**, versus **17.931114 GiB** diagnostic loading-checkpoint RSS:
approximately **2.06 MiB** residual. Lookup allocation bytes are not separate
physical-RSS measurements, so this is close attribution, not byte-exact heap
ownership. Array resident pages agree with payload sizes to page rounding.

Lookup entries contain 40-byte node objects; allocator accounting measured
approximately **48 allocated bytes per entry**. There are **150,406,843
8-byte bucket pointers**. Lookup storage is **7.355456 GiB**, refining the
previous combined 7.61-GiB lookup/overhead estimate. Name views share the packed
characters; there is no copied name payload or global textual dependency list.
After loading, about **6.237 GiB** was free in the allocator's arena but still
contributed to RSS: freeing data does not guarantee immediate RAM release.

Packet-array counts and verified element widths confirm **52 bytes per packet /
3.540079 GiB** of raw retained packet-related data. The Packet struct alone is
12 bytes / **0.816941 GiB**. At production export, raw graph/names plus packet
payload total **12.827467 GiB**; sampled RSS is **13.190613 GiB**. The remaining
**0.363146 GiB** includes baseline state, resident spare capacity, allocator
overhead/retention, and small runtime state; those were not individually
isolated in the production executable.

**Measurement caveat:** diagnostic scratch/log allocations changed allocator
reuse, producing approximately **16.316 GiB** execution/export RSS instead of
production's 15.769/13.191-GiB peaks. Do not use diagnostic resident-capacity
totals as production component RSS. Production phase measurements are
authoritative; runtime payload sizes use measured counts and verified widths.

Full methodology, packet table, evidence, and reproduction command:
[saved-run measurement report](run/deepseekv3_decode0_alltoall_bpp0/core_level/noc_sim/memory_profile_20261007_GtKdX6/report.md).
The reusable external sampler is `wrapper/tests/profile_noc_memory.py`.
No production NoC source, executable, standalone config, or previous run
artifacts were changed by this profiling task.

### TraceProtocol memory fix 4 — 2026-10-07

**Implemented and validated.** UID/name storage is now compact inside
`TraceProtocol.h` and `TraceProtocol.cpp`; no other NoC source was changed for
this fix. Original UID
bytes, operation/dependency order, packet behavior, and all cycle widths are
preserved. Names are not shortened, hashed into replacement IDs, or regenerated.

#### Representation and lifetime safety

Previously there was a persistent `std::string` object per operation and an
owning string key per temporary UID-lookup entry. Each object is 32 bytes on
this machine, with a separate allocation for names longer than small-string
storage. The new persistent storage is one concatenated byte array plus
**64-bit offsets**, one per operation and a final end offset. For instance,
names `a`, `aa`, `b` become bytes `aaab` and offsets `[0, 1, 3, 4]`. Adjacent
offset differences give exact lengths; no terminators or per-name allocations
are needed, and UTF-8/embedded NUL bytes are preserved.

The loading-time `unordered_map<string_view, int>` refers to those same bytes:
a view is 16 bytes on this machine and owns no characters. Keys still use full
name equality, not only a hash, so hash collisions cannot merge operations.
Buckets are reserved once using the known operation count. The map remains
temporary and is destroyed after the dependency scans.

Pass 1 collects operations and packs all names **without creating any views**.
Only after packing finishes is the lookup built and duplicate names checked.
The byte array is then unchanged for the entire protocol lifetime. This avoids
dangling keys if vector growth moves the array. Dependency resolution still
uses the existing second/third scans; there is no extra file scan. Duplicates,
unknown references, and allocation-size errors fail during construction before
any packets are generated. Timing export/errors reconstruct views from offsets,
with an owning string allocated only when an error message needs it.

Let `S` be the sum of UID byte lengths, `N` operations, and `E` edges:

- Persistent UID payload: **`S + 8*(N+1)` bytes**, instead of `32*N` string
  object bytes plus separately allocated long-name payloads.
- Persistent graph plus UID payload: **`48*N + 4*E + S + 16` bytes**.
- Loading additionally retains lookup nodes/buckets and `8*N` insertion cursor
  bytes. Runtime additionally retains packet histories, routing/metrics state,
  and allocator overhead. Vector capacity/growth and allocator retention mean
  these payload formulas are not whole-process peak RSS predictions.

Read-only byte accounting of the saved full DAG gives `N=139,616,822`,
`S=1,628,324,694` UID bytes, a maximum UID length of 20 bytes, and 3,164,256
names longer than 15 bytes. The new raw name storage is **1.517 GiB of characters
and 1.040 GiB of offsets = 2.557 GiB**, compared with **4.161 GiB** for the old
persistent string objects alone, before their long-name allocations. Graph
plus name payload is now approximately **9.297 GiB**. These figures exclude
the lookup, packet histories, spare capacity, and allocation overhead.

#### Measurements and validation

The saved workloads were replayed with the same inputs/configuration as the
fix-2/3 checkpoint: `bytes_per_packet=0`, one Dijkstra/MinimumAverage combination,
`OMP_NUM_THREADS=1`. GNU time records simulator-process peak RSS and total wall
time, including loading, execution, metrics export, and destruction. WSE Stage
1/2 and adapter generation were not repeated.

| Saved workload | Fix-2/3 peak RSS | Fix-4 peak RSS | Fix-2/3 wall | Fix-4 wall |
|---|---:|---:|---:|---:|
| Core decode10, alltoall | 0.608 GiB | 0.536 GiB | 9.54 s | 8.98 s |
| Core decode10, multicast | 0.607 GiB | 0.535 GiB | 9.49 s | 8.53 s |
| Node fixture decode0 | 19.29 MiB | 12.95 MiB | 0.95 s | 0.83 s |
| Full-model core alltoall | **22.235 GiB** | **17.947 GiB** | **563.88 s** | **465.94 s** |

All seven result files for each small replay are byte-identical to fix 2/3.
The wrapper streaming validator passes all three, and the independent node
checker passes 60,266 ops / 165,032 edges / 11,781,381 cycles. No warnings were
found.

The full-model replay exited 0, and all **seven** result artifacts (including
the complete timing table and copied configuration) are byte-identical to the
fix-2/3 replay. It delivered **73,124,586 / 73,124,586 packets**, retaining
**139,616,822 operations / 413,094,540 edges / 904,834 cycles**, with all six
audit violation counters zero. No warnings appeared; sampled simulator swap
and GNU time's swap count were both zero. The timing file retains SHA-256
`cdbc0204199c3596265b5be07c7f26eac8fbaeb04fb978565bb6d1503a0f3223`.

The independent wrapper validator also passed the full DAG/timing/audit/
statistics checks: **176.54 s**, **21,792 KiB / 21.28 MiB** peak RSS, exit 0.
This separate validation time is not included in the simulator timing above.

The exact new peak is **18,818,292 KiB**: **4.288 GiB / 19.3%** lower than
fix 2/3. All four fixes together reduce the original **56.658-GiB** simulator
peak by **68.3%**. Runtime fell by **97.94 s / 17.4%** compared with fix 2/3.
Removing string allocations/copies and hash-table growth contributes to the
improvement; these separate measurements also reflect cache/system conditions,
so neither the memory ratio nor the speedup should be treated as universal.

Approximate 0.5-second log samples put construction/loading at **316 s**,
execution up to the first metrics file at **134 s**, and remaining export/
destruction at **16 s**. These are not internal `run()`/`writeMetrics()` timers.
The peak occurred during the third loading scan; the sampled execution peak
was **15.79 GiB** and metrics/export peak **13.20 GiB**. Map release and
allocator reuse/retention influence the RSS profile beyond raw payload sizes.

The expanded **23 loader cases pass on both binaries and under ASan/UBSan with
leak detection**. New cases cover many packed-buffer reallocations, offsets
above 64 KiB, a 70,000-byte name, adjacent prefix-like names, 15/16-byte name
boundaries, UTF-8, embedded NULs, duplicates after buffer growth, and unknown
names that are prefixes of valid names. Existing forward-reference, insertion
order, duplicate-edge, CSR-boundary, and negative/cycle cases still pass.
Core suite: **10 passed / 2 absent-artifact skips / 0 failed**. Wrapper:
**67 tests passed**. Node protocol: **11 synthetic + 9 negative cases passed**.
The unrelated legacy node fixture problems from fix 1 remain unchanged.

Evidence is in `/tmp/traceprotocol-fix4.MZZ96W/`: before/after binaries and source
snapshots, sanitizer build, configs/results, GNU time reports, and 0.5-second
`/proc` memory/file-position samples. Saved inputs in Desktop Trash were only
read. No files were added to `wrapper/run/` or `wrapper/examples/`.
The standalone `noc-simulator/config.txt` is byte-identical to the pre-fix file
(SHA-256 `699ceb39c43e622d2898669e78ee9aa1b5c368ca01b25731b588885f7c3c65d9`).

This reduces TraceProtocol's memory only. WSE Stage 2 still has its independently
measured approximately 33.5-GiB peak; packetization, topology/routing tables, and
concurrent NoC combinations can still increase requirements substantially.
No config cap or machine-specific safety threshold was changed.

### TraceProtocol memory fixes 2 and 3 — 2026-10-07 (historical checkpoint)

**Implemented and validated.** The NoC source changes are confined to
`TraceProtocol.h` and `TraceProtocol.cpp`. Simulator packet histories, routing, arbitration,
injection, compute scheduling, and the DAG/timing formats are unchanged.
The saved full-model DAG was replayed successfully; workload generation and
adaptation did not need repeating for these TraceProtocol-only changes.

#### Representation and memory scaling

Fix 2 replaces every operation's separate successor vector with one contiguous
array of 32-bit operation IDs. A 64-bit offset array identifies each operation's
section: successors of operation `i` occupy `[offset[i], offset[i + 1])`.
For example, `offset = [0, 2, 2, 3]` and `successors = [2, 1, 1]` represent
`0 -> [2, 1]`, `1 -> []`, and `2 -> [1]`. This removes millions of small
allocations, their allocator overhead, and each vector's spare capacity.
Offsets are deliberately 64-bit: total edges may exceed 2^32 even when
individual operation IDs still fit in a signed 32-bit integer.

Fix 3 reduces `sizeof(Op)` from **72 to 32 bytes on this machine**. Each record
contains two signed 64-bit timestamps, one shared 8-byte payload (COMM's two
32-bit endpoints **or** COMPUTE's signed 64-bit duration), a 32-bit pending
predecessor count, a 1-byte type, and 3 padding bytes. BARRIER needs no payload.
Timing output still reports `-1 -1` endpoints for non-COMM operations; no cycle
field was narrowed. A size guard and a runtime union-copy probe protect this
layout, including durations/timestamps greater than INT_MAX.

For `N` operations and `E` dependency edges, the new raw graph arrays occupy
approximately **`40*N + 4*E + 8` bytes**: `32*N` operation bytes, `8*(N+1)`
offset bytes, and `4*E` successor bytes. This is not the whole process RSS:
UID strings, the loading-time UID lookup, packet histories, routing tables,
allocation overhead, vector-growth transients, and allocator retention remain.
Do not count the removed 24-byte successor vector twice: it was already part
of the old 72-byte record. UID packing/name storage (fix 4) was still pending
at this checkpoint.

For the saved full graph (`N=139,616,822`, `E=413,094,540`):

| Raw array | Size |
|---|---:|
| Compact operation records | 4.161 GiB, previously 9.362 GiB |
| 64-bit successor offsets | 1.040 GiB |
| 32-bit successor IDs | 1.539 GiB |
| Combined persistent graph arrays | **6.740 GiB** |
| Temporary insertion cursors during loading | 1.040 GiB |

The loader now scans the same unchanged, seekable DAG **three times**:
collect operations/UID IDs; count outgoing edges and pending predecessors;
allocate the CSR arrays and fill each section. The UID lookup remains live
through both dependency scans, but no model-wide textual dependencies are
retained. The insertion cursors are released when loading finishes. Extra
parsing/I/O is the trade-off for predictable compact storage.

OP encounter order, forward references, repeated DEP records, duplicate edges,
and successor insertion order are preserved. No sorting/deduplication occurs.
Overflow/allocation-size guards reject oversized integer-ID/count arrays;
cursor bounds and final section lengths check for inconsistent edge counts
between scans. The input must not be edited while loading.

#### Measurements and validation

GNU time measured simulator-process peak RSS and wall time, including loading,
execution, metrics export, and destruction, with `OMP_NUM_THREADS=1`, one
Dijkstra/MinimumAverage combination, and `bytes_per_packet=0`. Inputs were
replayed directly; WSE generation and adaptation were not repeated.

| Saved workload | Fix-1 peak RSS | Fix-2/3 peak RSS | Fix-1 wall | Fix-2/3 wall |
|---|---:|---:|---:|---:|
| Core decode10, alltoall | 0.737 GiB | 0.608 GiB | 8.39 s | 9.54 s |
| Core decode10, multicast | 0.738 GiB | 0.607 GiB | 8.16 s | 9.49 s |
| Node fixture decode0 | 23.13 MiB | 19.29 MiB | 0.91 s | 0.95 s |
| Full-model core alltoall | **31.786 GiB** | **22.235 GiB** | **456.07 s** | **563.88 s** |

For each small replay, all seven output files (including copied configuration)
are byte-identical to the preserved fix-1 results. The wrapper's streaming
validator passed all three; the independent node timing checker passed
60,266 operations / 165,032 edges / 11,781,381 cycles. No warnings were found
in their simulator logs.

The full replay also exited 0 and all **seven** result files are byte-identical
to the fix-1 replay, including the complete timing table, statistics, heatmap,
validation summary, animation, graph dump, and copied configuration. Its audit
reports **139,616,822 operations / 413,094,540 dependency edges / 73,124,586
delivered packets / 904,834 cycles**, with all six violation counters zero.
No warnings appeared, no simulator swap was observed in the samples, and
GNU time reported zero swaps.

The wrapper's independent bounded-memory validation also passed the entire
full DAG/timing/audit/statistics comparison: **174.79 s**, **22,072 KiB / 21.55 MiB**
peak RSS, exit 0. This validation is separate from, and not included in, the
563.88-second simulator measurement above.

The exact new peak is **23,314,756 KiB**: a further **9.552 GiB / 30.0%**
reduction from fix 1. Together, fixes 1–3 reduce the original 56.658-GiB peak
by **60.8%**. The new full replay took **107.81 s / 23.6%** longer than fix 1.
An additional dependency scan accounts for extra parsing/I/O; these separate
measurements also reflect cache/system conditions and are not a universal
runtime factor. Sampled phase transitions put protocol construction/loading
at approximately 385 s, execution up to the first metrics file at 162 s, and
remaining export/destruction at 17 s. These boundaries are approximate
0.5-second log samples, not instrumentation inside `run()`/`writeMetrics()`.
The sampled peak occurred during the third loading scan; execution RSS stayed
near 19.7 GiB. Names/lookup storage and allocation transients remain important,
even though the raw graph arrays now need only 6.740 GiB.

The full timing file retains SHA-256
`cdbc0204199c3596265b5be07c7f26eac8fbaeb04fb978565bb6d1503a0f3223`.

The expanded **18 loader cases pass against the fix-1 binary and the rebuilt
binary**, including empty graphs, no-edge mixed operation types, first/last
CSR sections, nested zero-duration barriers, wide fan-in/fan-out, duplicate
edges, forward references, malformed references, and injection-sensitive
ordering. All 18 also pass under AddressSanitizer/UndefinedBehaviorSanitizer
with leak detection enabled. The compact-payload probe checks vector copies
of both union alternatives and 5/6/11-billion-cycle values. Core integration:
**10 suites passed / 2 skipped / 0 failed**; skips are absent real-artifact
paths, compensated by isolated saved-workload replays. Wrapper: **67 tests
passed**. Node protocol: **11 synthetic + 9 error cases passed**; unrelated
legacy node fixture problems documented in the fix-1 section were not changed.

Evidence is retained in `/tmp/traceprotocol-fix23.ONj8rw/`: preserved fix-1 and
compact binaries, source snapshots, `{small_alltoall,small_multicast,node,full}/`
configs/results, GNU time reports, and 0.5-second `/proc` memory/file-position
samples. Saved inputs in Desktop Trash were only read, not restored or changed.
No validation files were added to `wrapper/run/` or `wrapper/examples/`.
`noc-simulator/config.txt` remains unchanged (SHA-256
`699ceb39c43e622d2898669e78ee9aa1b5c368ca01b25731b588885f7c3c65d9`).

These changes do not reduce WSE Stage 2's separately measured approximately
33.5-GiB peak and do not establish a safe `max_trace_gib` for other batches,
packetization, topologies, or concurrent NoC combinations.

### TraceProtocol memory fix 1 — 2026-10-07 (historical checkpoint)

**Implemented and validated.** Only `noc-simulator/src/protocols/TraceProtocol.cpp`
changed in the NoC source for this fix. `loadDag()` now reads the same seekable,
unchanged input file twice: pass 1 creates operations and their UID lookup;
pass 2 resolves each DEP target/predecessor directly into integer edges.
No model-wide textual dependency records or predecessor-string lists remain.
Dependencies before their OP definitions, repeated DEP lines, duplicate edges,
OP output order, and successor insertion order retain their previous behavior.
I/O and rewind failures abort construction explicitly.

The UID lookup is still needed during loading and is released on return.
Operation records, successor vectors, UID storage, packet histories, and all
execution logic were unchanged at this checkpoint. Fixes 2–4 (compact adjacency,
compact records, packed names) had **not yet** been implemented. No routing,
arbitration, injection, Simulator, packet, generator, adapter, or wrapper
behavior changed.

#### Measurements and equivalence

All measurements below are GNU time's exact **simulator-process peak RSS**,
including DAG loading, execution, metrics export, and destruction; they are
not whole-wrapper process-tree peaks. Runs used one Dijkstra/MinimumAverage
combination with `OMP_NUM_THREADS=1` and `bytes_per_packet=0`.

| Saved workload | Before peak RSS | After peak RSS | Before wall time | After wall time |
|---|---:|---:|---:|---:|
| Core decode10, alltoall: 2,310,589 ops / 6,822,751 edges | 1.175 GiB | 0.737 GiB | 7.75 s | 8.39 s |
| Core decode10, multicast: 2,310,548 ops / 6,731,659 edges | 1.166 GiB | 0.738 GiB | 7.67 s | 8.16 s |
| Node fixture decode0: 60,266 ops / 165,032 edges | 41.45 MiB | 23.13 MiB | 0.81 s | 0.91 s |
| Full-model core alltoall: 139,616,822 ops / 413,094,540 edges | **56.658 GiB** | **31.786 GiB** | **394.40 s** | **456.07 s** |

The three small cases were run against both a preserved pre-change binary and
the rebuilt binary with the same input/configuration. All seven output files
(including the copied configuration) were byte-identical for each pair.
The node fixture was adapted into an isolated temporary DAG, rather than using
the absent real-workload DAGs expected by the legacy node test suite.

The full-model baseline is the saved successful 2026-10-06 SP-AllReduce-fixed
run, not a newly repeated old-binary simulation. Its DAG and topology were
replayed directly; no workload generation or adaptation was repeated. The
new run exited 0 and delivered **73,124,586 / 73,124,586 packets**, with
**904,834 cycles** and zero timing/dependency/root/packet/cycle/completion
violations. SHA-256 comparisons matched the complete timing, statistics,
heatmap, validation, animation, and graph-dump files. The copied configuration
differs only because input/output paths point to isolated temporary locations.

For this full graph, fix 1 saved **24.872 GiB / 43.9%** of peak RSS. Wall time
increased by **61.67 s / 15.6%** in this comparison. The loader performs an extra
file scan; separate-run cache/system conditions also affect wall time, so this
is an observed trade-off, not a universal slowdown factor. No simulator swap
was observed in sampled `/proc` checks; GNU time reported zero swaps.

The approximately 28.5-GiB textual representation is eliminated, but the measured
peak does not fall by exactly that amount: vector-growth transients, allocation
reuse, and later packet allocations contribute to the new peak. The remaining
31.8-GiB requirement still does not establish a safe maximum for different
batch sizes, packetization, topologies, or concurrent combinations. WSE Stage 2
was not rerun and retains its separately measured approximately 33.5-GiB peak.
The older loader-specific figures below describe historical code and are
superseded by this section for the current implementation.

#### Regression checks and evidence

- Release rebuild succeeded. The 13 new loader cases pass against **both**
  binaries, covering forward references, interleaving, repeated DEP lines,
  duplicate predecessors, empty predecessor lists, CRLF/no final newline,
  long names, injection-sensitive successor order, unknown references, and
  cycles. Registered in `integration/core_level/tests/run_all.py`.
- Core integration: **10 suites passed / 2 skipped / 0 failed**. Skips refer to
  absent real-artifact paths; isolated small/full core replays above provide
  actual workload validation instead. Wrapper: **67 tests passed**.
- Broad node integration: **8 suites passed / 2 failed**. The failures are
  existing fixture issues: identity graph byte comparison differs from the
  checked-in fixture, and all three expected `integration/node_level/dag/`
  files are absent. The missing-DAG failure was reproduced with the pre-change
  binary; the mapping-only test does not use TraceProtocol. Neither was changed
  as part of this fix. The isolated node replay above passed the independent
  timing checker and was byte-identical to the old binary.
- `noc-simulator/config.txt` remained byte-identical; its SHA-256 is
  `699ceb39c43e622d2898669e78ee9aa1b5c368ca01b25731b588885f7c3c65d9`.

Measurements/new outputs are retained in `/tmp/traceprotocol-fix1.QTMyfm/`:
`{small_alltoall,small_multicast,node}/{before,after}.time`, corresponding
result directories, and `full/after.time` + `full/after/`. Baseline full-model
artifacts were read from Desktop Trash after the requested validation-folder
cleanup; they were not restored or modified. The before peak of 59,410,352 KiB
and 394.40 s are from its `monitor/child_05.time`; the new peak is
33,330,372 KiB. Temporary evidence can be removed independently of this report.
No files were added to `wrapper/run/` or `wrapper/examples/`.

The full-model timing file's matching SHA-256 is
`cdbc0204199c3596265b5be07c7f26eac8fbaeb04fb978565bb6d1503a0f3223`.

### Fresh full-model run before memory optimizations — 2026-10-05

The wrapper completed with **exit code 0** in **2h 44m 48s** (9,888.143 s),
from 15:02:05 to 17:46:54 CEST. No stages were skipped. Configuration:
DeepSeekV3 fp16, bsz=8, all 61 model layers plus LM head for **decode0**,
alltoall, 56 WSE nodes / 2,016 NoC endpoints, `bytes_per_packet=0`,
gemm/element rates 1024/64, identity mapping placeholder, one
DijkstraRouting / MinimumAverageArbiter run. This is one complete model
iteration, not simulation of all ten autoregressive decode iterations.

| Stage | Wall time | Peak sampled process-tree RSS |
|---|---:|---:|
| Artifact preparation | 0.493 ms | 19.45 MiB |
| WSE Stage 1: node graphs / CSVs | 31.37 s | 0.743 GiB |
| WSE Stage 2: core traces | **2h 22m 43.42s** | **33.535 GiB** |
| Generation postflight / provenance | 12.33 ms | 19.96 MiB |
| Core adapter, bpp=0 | 11m 44.47s | 0.976 GiB |
| Mapping placeholder | 30.69 ms | 20.04 MiB* |
| Topology mapper | 24.77 ms | 20.23 MiB* |
| NoC, including DAG loading and output export | **6m 47.52s** | **56.678 GiB** |
| Wrapper streaming validation | 3m 1.28s | 19.85 MiB |

Tree RSS was sampled every 0.5 s from the start; GNU time separately captured
each child process's kernel high-water mark. The dominant exact child peaks
were 33.513 GiB for Stage 2, 0.954 GiB for the adapter, and 56.659 GiB for
NoC. These are different metrics, not values to add together.

\* The two short mapper commands finish between samples. Their exact child
peaks were 14.75 and 15.48 MiB, respectively; the sampled tree figures mostly
capture the roughly 20-MiB wrapper/profiler baseline and can miss the true
simultaneous tree peak. Mapping here is an identity placeholder, so these
figures say nothing about a future optimization algorithm.

#### Bottlenecks and machine headroom

- **Time: Stage 2 took 86.6% of the wrapper wall time.** Its user+system CPU
  time was 8,562.44 s against 8,563.40 s child wall time: approximately one
  fully occupied CPU core. The adapter and NoC likewise used about one core.
- **RAM: NoC peaked during DAG construction.** `TraceProtocol::loadDag()`
  retains the UID lookup, operation/UID arrays, temporary textual dependencies,
  and integer successor graph at the same time. RSS then fell to about
  47.9 GiB after construction, illustrating the temporary loading spike.
- **The adapter remained bounded-memory.** Its temporary spools reached
  roughly 13 GiB on disk while RAM stayed below 1 GiB; normal completion
  removed the spool directory. Validation did not rebuild the graph in Python.
- The machine had 62.43 GiB RAM and 58.28 GiB initially available. Minimum
  available RAM was **1.430 GiB**, during NoC loading. The workload process
  tree used **zero swap**. Machine-wide swap briefly reached only 1,112 KiB
  (about 1.09 MiB), outside the observed workload tree. No OOM kill or kernel
  crash was found in the run's kernel-journal window.
- The service's cgroup memory high-water mark, including charged cache and
  kernel allocations, was 57.202 GiB. It is not a second RSS measurement;
  file cache is reclaimable and explains differences from process RSS.

This configuration fits, but **the headroom is small**. `max_trace_gib=15`
admitted the measured 14.277-GiB input; it does not guarantee that every
15-GiB trace, a larger batch, packetization, or concurrent runs will fit.
Other applications and the DAG's operation/dependency mix also matter.

#### Workload size and observed scaling

Fresh generation wrote 2,016 core files containing **229,758,768 instructions**
(14.277 GiB). The adapter wrote an 11.711-GiB DAG with **139,616,822 ops**,
**413,094,540 edges**, and **3,083,340 barrier gates**. The runtime audit
reported PASS: **73,124,586 / 73,124,586 packets delivered**, a makespan of
**904,834 cycles**, and zero timing/dependency/root/packet/cycle/completion
violations. The original NoC configuration was restored byte-for-byte.

Useful one-point normalizations for this exact workload are:

| Stage | Observed peak normalization | Main size driver |
|---|---:|---|
| Stage 2 | 156.7 RSS bytes / trace instruction | Retained instruction objects plus live mapping/tensor state |
| bpp=0 adapter | 339.9 RSS bytes / barrier gate | Global gate metadata and current-core processing |
| NoC | 435.9 RSS bytes / DAG op, **or** 147.3 bytes / dependency edge | Full graph, textual loading intermediates, packet histories |

These normalize whole-stage peaks, not isolated allocations. In particular,
the two NoC ratios describe the **same** peak and must not be added. Layer
selection, batch/context dimensions, dp/tp/sp, tiling and MoE routing affect
the instruction/graph volume; their effects are not universally linear in
`bsz`. Compute rates primarily change simulated cycle counts, not DAG size.
Positive `bytes_per_packet` values can multiply COMM ops and leave the
bounded-memory bpp=0 path, so these measurements do not establish their safety.

#### Warnings, coverage, and evidence

Exactly two warning-like lines were recorded: the adapter's large-DAG advisory
and the profiler's below-2-GiB available-memory warning. Neither was a functional
failure. There were no unrecognized-operation, tensor-lifetime CANARY, or
unsupported-operation messages in the fresh generator logs.

The independent full-model Stage-1 → Stage-2 coverage audit **passed with
zero issues**: 152,949 rows / 143,205 graph operations across all 14 types;
3,621 Stage-1 Adds represented; all 522 Stage-1 shared gates and their members
present; zero unattributed instructions; exactly matching 436,765,458,432 MACs
and 379,530,240 remote bytes; and 66,340 source-graph timing checks passed.
Metadata-only operations remain instruction-free by design. The 6,639
instruction-free communication rows had no arithmetic or remote payload.

This extra audit took **7m 58.48s** and **3.124 GiB exact child peak RSS**.
It retains source-operation counters, ownership intervals and barrier
membership, unlike the much smaller wrapper streaming validator. Its runtime
is not included in the wrapper timings above. Results and GNU time evidence
are in `coverage_audit.json` and `coverage_resources.txt` in the run directory.

A timing/coverage PASS is not numerical model validation: the previously
identified SP AllReduce global-node-ID versus group-rank bug remains.
Source-derived checks of this run's Stage-1 groups identify 1,708
affected node-operation rows and 1,708 collective events, with 5,124 wrong
chunk-role choices among 45,696 role checks. This is an analysis of the current
source formulas against the fresh groups, **not** a full instrumented replay
or a numerical execution of those tensors.

Run evidence is under
[`run/validation_core_all_fresh_retry_20261005/core_level/`](run/validation_core_all_fresh_retry_20261005/core_level/):
[`resource_summary.md`](run/validation_core_all_fresh_retry_20261005/core_level/resource_summary.md),
[`monitor/stage_resources.json`](run/validation_core_all_fresh_retry_20261005/core_level/monitor/stage_resources.json),
`monitor/samples.csv`, `monitor/child_*.time`, `wrapper.log`, and the NoC
validation/statistics files. Profiling used `tests/profile_run.py` and an
independent user service; no production simulator, adapter, or generator
source was changed for this run. All 65 wrapper tests passed.

### Historical baseline — 2026-10-02

The remainder of this report describes the earlier `examples/ref_core_small.toml`
run, which reused traces and predates the latest Add/barrier fixes. Its exact
counts and timing belong to that earlier invocation, not the fresh run above.

#### Result

The full core-level run completed successfully with exit code 0:

```text
start: 2026-10-02T10:57:14+02:00
end:   2026-10-02T11:18:38+02:00
wall:  21 minutes 24 seconds
```

The run used the existing, provenance-checked WSE output because
`skip_generation=true`. All later stages ran: adapter, placeholder mapping,
topology mapper, NoC simulation, and validation.

The final runtime audit passed:

```text
status                 PASS
operations             139,470,918
dependency edges       412,784,897
COMM operations         73,098,681
COMPUTE operations      63,293,040
BARRIER operations       3,079,197
delivered packets       73,098,681 / 73,098,681
makespan                    794,006 cycles
timing violations                 0
dependency violations             0
root violations                   0
packet-count violations           0
cycle-count violations            0
completion violations             0
```

The durable console record is in
`run/deepseekv3_decode0_alltoall_bpp0/core_level/wrapper.log`. The corresponding
`trace_validation_*`, `trace_timing_*`, statistics, and heatmap files are in
the run's `core_level/noc_sim/out` directory.

#### Test configuration and machine

The parameters that define this measurement were:

```text
model                         deepseekv3, fp16
batch size                    8
prefill length                32
decode length                 10
selected iteration            decode0 (decode_first)
simplified decode             enabled
node grid                     7 x 8 = 56 WSE nodes
decode dp/tp/sp               7 / 4 / 2
decode MoE communication      alltoall
cores per WSE node            6 x 6 = 36
NoC endpoints                 56 x 36 = 2,016
trace layers                  all
bytes per packet              0
routing / arbiter             DijkstraRouting / MinimumAverageArbiter
NoC combinations              1
```

The machine exposed 16 logical CPUs, 65,457,552 KiB (62.43 GiB) of physical
RAM, and 8 GiB of swap. The wrapper process tree used no swap during the test.
The system already had other memory and about 3 GiB of swap in use; those were
not caused by this run.

#### Measured stage peaks

RSS is resident process memory. The process-tree values below sum the wrapper
and its current child once per second. `MemAvailable` is the kernel's estimate
of memory that the whole machine can still allocate without swapping.

| Stage | Peak process-tree RSS | Measured duration | Important observation |
|---|---:|---:|---|
| WSE stage 1 | not measured | skipped | Existing node CSVs were reused. |
| WSE stage 2 | largest prior logged sample: 33.26 GiB | skipped | The same all-layer trace generation previously logged 34,062 MiB RSS near its end. This is a logged sample, not a separately measured high-water mark. |
| Core adapter, `bpp=0` | 1,003 MiB | 703.1 s | Bounded-memory conversion worked. The adapter's own high-water report was 981 MiB; the difference is the wrapper and sampling/accounting. |
| Mapping + topology mapper | no measurable rise at 1 s resolution | less than one sample | Core mapping is currently an identity placeholder. |
| NoC simulation | **56.63 GiB** | about 397.6 s | Dominant bottleneck. Machine-wide `MemAvailable` fell to 2.14 GiB. |
| Streaming validation | 21.75 MiB | about 179.6 s | Memory is effectively constant with DAG size; runtime and file I/O still scale. |

GNU `time` independently reported a maximum child RSS of 59,359,140 KiB. The
one-second process-tree monitor saw 59,382,016 KiB (56.63 GiB), so the two
measurements agree.

The monitor began about 65 seconds after the wrapper started. It still caught
the adapter maximum, and the adapter's internal high-water measurement confirms
it. The adapter duration above comes from its own full-stage timer.

#### Where the memory goes

##### WSE workload generation

Stage 2 creates instruction traces on the simulated cores. Although tensors
are now released after their last safe consumer, rendered core traces remain
resident until a node can be exported. Consequently, all-layer generation can
still retain hundreds of millions of Python trace objects.

For the artifacts reused by this run, the last and largest logged sample was:

```text
processed operations          139,000
current model layer           decode60
resident memory               34,062 MiB (33.26 GiB)
retained trace instructions   227,993,620
```

As a rough normalization, that is about 157 resident bytes per retained trace
instruction. This is not a universal per-instruction constant: Python object
overhead, live tensors, collective implementation, and when nodes become
exportable all contribute. It is useful only for comparing similar DeepSeekV3
configurations.

This stage was skipped during the measured end-to-end run, so 33.26 GiB must
not be presented as a peak recorded by that invocation. A future non-skipped
run should be profiled separately if an exact generator high-water mark is
needed.

##### Core adapter with `bytes_per_packet=0`

The streaming adapter scanned 2,016 files containing 228,787,356 instructions
and produced:

```text
operations              139,470,918
dependency edges        412,784,897
barrier gates             3,079,197
packets / COMM ops       73,098,681
```

It does not retain the whole input or final DAG in Python. Its important live
objects are global barrier metadata, compact barrier-graph arrays, and the
current core's schedule. Regular OP and DEP text is spooled to disk. Therefore
adapter RAM is approximately driven by:

```text
barrier-gate count + barrier-order edges + largest individual core trace
```

rather than by all 228.8 million input instructions at once. For reference,
the measured peak corresponds to either 4.60 bytes per input instruction or
342 bytes per barrier gate. These are alternative normalizations of the same
peak, not coefficients that should be added together.

The cost moved from RAM to temporary disk. Spot checks caught approximately
13 GiB of component spools. During the final 3.3-second concatenation, those
spools coexist briefly with the growing 11.70 GiB final DAG. Capacity planning
should therefore reserve approximately:

```text
trace input + component spools + final DAG
```

not just the final DAG. If the process is killed, a hidden
`adapter/.trace_schedule_*` directory can remain and should be inspected before
rerunning. Normal completion removes it automatically.

##### NoC simulation and TraceProtocol

This is the limiting stage. Memory rose while `TraceProtocol::loadDag()` parsed
the 11.70 GiB text DAG and peaked before `CREATED PROTOCOL` at 56.63 GiB.

The parser currently holds several representations simultaneously:

- an `unordered_map<string, int>` from every operation UID to its integer ID;
- one persistent UID string per operation;
- one persistent `Op` object per operation;
- a temporary `rawDeps` graph containing textual operation and predecessor
  UIDs for all DEP lines and all 412.8 million edges;
- the final integer successor vectors and predecessor counters;
- Dijkstra routing tables.

The temporary textual dependency representation is the main construction
spike. After construction, RSS fell from 56.63 GiB to about 47.80 GiB, a visible
8.83 GiB decrease. The live graph is still very large, and a C++ allocator may
retain some freed arenas in the process RSS, so 47.80 GiB is not a clean sum of
only logically live objects.

During simulation, memory climbed to about 51.08 GiB as packets were generated.
For every generated packet the current code retains, at minimum:

```text
Packet                         12 bytes
current node                    4 bytes
generation/injection/delivery  24 bytes (three 64-bit cycles)
deflection count                4 bytes
injection-queue packet ID       4 bytes
TraceProtocol packet-to-op ID   4 bytes
                               --------
approximately                  52 bytes/packet
```

That raw payload is about 3.54 GiB for 73,098,681 packets, before vector spare
capacity, allocator overhead, and active hash sets. An observed runtime rise
normalized by the final packet count was 48.2 bytes/packet, but it is a lower
estimate because some packets had already been allocated at the selected
baseline and other allocations changed concurrently. Use 52 bytes/packet plus
overhead for planning.

`DijkstraRouting` also allocates routing tables proportional to the square of
the NoC endpoint count. At 2,016 endpoints, its integer payload alone is about
77.5 MiB, plus a particularly allocation-heavy nested-vector layout. It is not
the dominant term in this run, but quadratic topology growth eventually makes
it important.

Three alternative one-point normalizations of the measured NoC peak are:

```text
436 bytes per DAG operation
147 bytes per dependency edge
832 bytes per COMM operation / packet
```

They describe the same 56.63 GiB and must not be added. A prediction based on
only one of them assumes that average UID length, dependency degree, operation
mix, and packet ratio remain similar to this run.

##### Validation

Validation now reads the DAG and `trace_timing_*` file in lockstep and consumes
the simulator's small `trace_validation_*` audit. It does not construct Python
dictionaries for all operations and timings. Its measured peak was 21.75 MiB
while checking all 139.5 million operations and 412.8 million dependency
edges.

Its RAM is approximately constant with workload size, but its time and disk
reads remain linear in the DAG and timing file sizes. The approximately
three-minute duration is therefore expected, not a hang.

#### Scaling model

The following symbols make the important dependencies explicit:

```text
N = node_grid[0] * node_grid[1]                 WSE nodes
V = 36 * N                                      core-level NoC endpoints
T = input core-trace instructions
G = distinct barrier gates
P = emitted COMM operations / simulator packets
O = total DAG operations = COMPUTE + BARRIER + P
E = dependency edges
C = concurrently executing NoC combinations
```

For this measurement:

```text
N = 56                 V = 2,016
T = 228,787,356        G = 3,079,197
P = 73,098,681         O = 139,470,918
E = 412,784,897        E/O = 2.96
C = 1
```

The useful first-order relationships are:

```text
WSE stage-2 RAM       approximately proportional to retained T, plus live tensors
bpp=0 adapter RAM     approximately proportional to G and barrier edges,
                      plus the largest one-core trace
adapter disk          proportional to textual O + E and UID lengths
TraceProtocol load    proportional to O + E and UID text/allocation overhead
packet runtime RAM    at least approximately 52 * P bytes, plus overhead
Dijkstra RAM          O(V^2)
streaming validation  O(1) RAM; O(O + E) time and input bytes
```

If a new configuration scales `O`, `E`, and `P` together by a factor `s`, while
keeping UID lengths and dependency/operation mix similar, the best available
single-point estimate is approximately `s * 56.63 GiB` for one NoC run. This
is an empirical planning estimate, not a bound. Changes that affect only one
dimension should use the more specific relationships above.

##### Multiple NoC combinations

The simulator's cartesian product is:

```text
len(noc.routing) * len(noc.arbiters) * noc.num_repeats
```

The C++ main loop is OpenMP-parallel, so different combinations may construct
independent copies of the routing tables and TraceProtocol graph concurrently.
With 16 available threads, `C` can be as large as the smaller of 16 and the
number of combinations. Peak memory can consequently approach `C` times the
single-combination footprint; it is not safe to assume that combinations run
one after another. For an all-layer DAG of this size, keep exactly one
routing/arbiter/repeat combination per wrapper invocation.

#### Effect of `config.toml` parameters

| Parameter | Memory effect |
|---|---|
| `run.level` | Selects entirely different adapters and topologies. The measurements in this report apply to `core_level`. |
| `run.skip_generation` | Avoids generator RAM and time, but does not make reused traces or any downstream stage smaller. The manifest prevents accidental reuse of a mismatched workload. |
| `workload.model_config` | Model layer count, hidden dimensions, and expert structure change `T`, `G`, `O`, `E`, and `P`; this is a major lever. |
| `workload.bsz` | Larger batches change tensor tiling, compute, and communication. Trace counts and transfer sizes can grow, sometimes nonlinearly at tiling boundaries. |
| `workload.prefill_len` | Matters for a selected prefill run; it has no direct effect on this `only_decode=1`, `decode0` measurement. |
| `workload.decode_len` | Controls how many autoregressive iterations are generated and which `decode_last` means. The wrapper adapts only the selected iteration, so it is not automatically a multiplier on one selected DAG. |
| `only_decode`, `only_prefill`, `simplified_decode`, `iteration` | Determine which phases/iterations are generated and which one is adapted. Generating unused phases costs generator time/disk even though only one selected iteration reaches the adapter. |
| `dtype` | Changes communicated byte counts. With `bytes_per_packet=0`, every positive transfer is still one packet, so dtype usually changes cycles/metadata more than packet cardinality. With packetization enabled it directly changes `P`. |
| `parallelism.node_grid` | `N` is its product and core-level `V=36N`. It changes the number of trace files, total work, communication, and the quadratic Dijkstra term. |
| `dp_attn`, `tp_attn`, `sp` | Must match the node count product. They change tensor partitioning and collective group shapes, so their effect is through `T`, `G`, `O`, `E`, and `P`, not merely through their product. |
| `moe_comm` | `alltoall`, `multicast`, and `allgather` produce different fanout and dependency patterns; this can substantially change `P` and `E`. |
| `adapter.bytes_per_packet=0` | Emits one packet per positive, non-self transfer and selects the bounded-memory adapter. This is the mode measured here. |
| `adapter.bytes_per_packet>0` | For a transfer of `B` bytes, emits approximately `ceil(B / bytes_per_packet)` packets. Smaller packets can multiply `P`, `O`, `E`, DAG size, and simulator RAM. It also currently selects the older materializing adapter path, so this report does not establish that such a run is safe. |
| `core_level.trace_layers` | The strongest direct size control for core-level experiments. `all` generated model-layer traces through `decode60`; selecting one representative prefix removes most layers, although fixed setup/final layers and barriers prevent an exact `1/61` rule. |
| `core_level.max_trace_gib` | A preflight safety gate only. Raising it does not allocate RAM and does not make the adapter, TraceProtocol, or machine capable of handling the accepted data. |
| `core_level.gemm_rate`, `core_level.elem_rate` | Change COMPUTE durations and makespan, not the number of DAG operations. They can change concurrency and simulation time, but cardinality-driven memory should remain close. |
| `adapter.mac_rate`, `adapter.elem_rate` | Equivalent compute-rate controls for node level; they do not control the core-level adapter. |
| `[mapping_opt]` | Core-level mapping is currently an identity placeholder and had no material peak here. Node-level beam/annealing settings require a separate profile. |
| `noc.routing` | Dijkstra carries `O(V^2)` tables; other algorithms have different state. Each configured entry also adds a possible concurrent NoC combination. |
| `noc.arbiters` | Can change traffic evolution and adds a possible concurrent combination. It does not change the source DAG. |
| `noc.num_repeats` | Adds full NoC runs. Under OpenMP they may overlap in memory; current deterministic components also make repeated results identical. |

`trace_layers` refers to internal model-layer UID prefixes. It is distinct from
`workload.iteration=decode0`, which selects an autoregressive decoding
iteration.

#### Machine capacity and practical limits

This exact run fit on 62.43 GiB of physical RAM, but only narrowly:

```text
peak wrapper process tree      56.63 GiB
minimum system MemAvailable     2.14 GiB
wrapper-process swap               0 GiB
```

The difference between installed RAM and process RSS is needed by the kernel,
desktop, other processes, allocator behavior, and file cache. A machine with
only 56-58 GiB available to the workload should be expected to fail. The
observed machine is close to the practical minimum for this exact DAG.

For repeatable runs, use at least 72-80 GiB of physical RAM or reduce the trace
before simulation. Close other memory-heavy programs and keep one NoC
combination. Swap is not a good substitute: loading and traversing hundreds of
millions of small graph objects would become extremely slow and could still be
killed under pressure.

For similar all-layer runs, check both resources before starting:

- available RAM, not merely installed RAM;
- free disk for the WSE output plus approximately two DAG copies during
  adapter assembly and the NoC timing output.

The persistent output sizes from this run were:

```text
core trace input used by adapter     14,564.5 MiB (14.22 GiB)
entire WSE output directory                         14.34 GiB
final DAG                                           11.70 GiB
NoC output                                           5.23 GiB
  of which trace_timing                              5.22 GiB
-------------------------------------------------------------
persistent directories at completion                31.27 GiB
```

During adaptation, reserve additional space for the component spools and the
temporary final DAG. A practical minimum is roughly 45 GiB free for this
configuration, with more space needed if old run directories are retained.

#### Recommended operating envelope

For ordinary development and correctness testing:

1. Keep `bytes_per_packet=0`.
2. Select one representative `core_level.trace_layers` prefix rather than
   `all`.
3. Configure one routing algorithm, one arbiter, and one repeat.
4. Treat `max_trace_gib` as a warning threshold, not a memory limit.
5. Reserve all-layer runs for machines with at least 72-80 GiB RAM and about
   45 GiB of free workspace storage for this configuration.

The next useful memory optimization is in TraceProtocol DAG loading: replace
textual `rawDeps` with incremental numeric resolution, compact UID ownership,
and preferably a contiguous CSR-style successor graph. That would remove the
construction duplication and many per-vector allocations. It is a NoC
simulator/TraceProtocol change, not an adapter change. The streaming adapter
and validator have already removed their previous workload-sized RAM costs.

#### Measurement method and limitations

The run command was:

```bash
/usr/bin/time -v systemd-inhibit --what=sleep:idle \
  python wrapper/run.py --config wrapper/examples/ref_core_small.toml
```

A separate one-second `/proc` monitor followed the wrapper and all descendant
PIDs. It recorded `VmRSS`, `VmHWM`, and `VmSwap` for the process tree together
with system `MemAvailable` and `SwapFree`. Summed RSS can double-count shared
pages; in this run the dominant simulator allocation was private and the
independent GNU `time` result was nearly identical.

This is one complete downstream measurement and one prior generator log for a
specific model/configuration. The normalized byte ratios are empirical aids,
not stable ABI sizes or mathematical bounds. Re-profile after changing model,
parallelism, collective type, packetization, DAG representation, routing
algorithm, or the number of NoC combinations.
