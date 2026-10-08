# End-to-end wrapper memory report

This report includes the saved-run NoC memory verification and compact-graph regressions on 2026-10-07,
the fresh full-model measurement on 2026-10-05, and the historical reused-trace
baseline from 2026-10-02. The latest check also includes a small node-level
simulation. A real placement optimizer was not profiled.

## Saved-run NoC memory verification — 2026-10-07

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

## TraceProtocol memory fix 4 — 2026-10-07

**Implemented and validated.** UID/name storage is now compact inside
`TraceProtocol.h` and `TraceProtocol.cpp`; no other NoC source was changed for
this fix. Original UID
bytes, operation/dependency order, packet behavior, and all cycle widths are
preserved. Names are not shortened, hashed into replacement IDs, or regenerated.

### Representation and lifetime safety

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

### Measurements and validation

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

## TraceProtocol memory fixes 2 and 3 — 2026-10-07 (historical checkpoint)

**Implemented and validated.** The NoC source changes are confined to
`TraceProtocol.h` and `TraceProtocol.cpp`. Simulator packet histories, routing, arbitration,
injection, compute scheduling, and the DAG/timing formats are unchanged.
The saved full-model DAG was replayed successfully; workload generation and
adaptation did not need repeating for these TraceProtocol-only changes.

### Representation and memory scaling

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

### Measurements and validation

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

## TraceProtocol memory fix 1 — 2026-10-07 (historical checkpoint)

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

### Measurements and equivalence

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

### Regression checks and evidence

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

## Latest fresh full-model run — 2026-10-05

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

### Bottlenecks and machine headroom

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

### Workload size and observed scaling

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

### Warnings, coverage, and evidence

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

## Historical baseline — 2026-10-02

The remainder of this report describes the earlier `examples/ref_core_small.toml`
run, which reused traces and predates the latest Add/barrier fixes. Its exact
counts and timing belong to that earlier invocation, not the fresh run above.

## Result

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

## Test configuration and machine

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

## Measured stage peaks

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

## Where the memory goes

### WSE workload generation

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

### Core adapter with `bytes_per_packet=0`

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

### NoC simulation and TraceProtocol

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

### Validation

Validation now reads the DAG and `trace_timing_*` file in lockstep and consumes
the simulator's small `trace_validation_*` audit. It does not construct Python
dictionaries for all operations and timings. Its measured peak was 21.75 MiB
while checking all 139.5 million operations and 412.8 million dependency
edges.

Its RAM is approximately constant with workload size, but its time and disk
reads remain linear in the DAG and timing file sizes. The approximately
three-minute duration is therefore expected, not a hang.

## Scaling model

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

### Multiple NoC combinations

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

## Effect of `config.toml` parameters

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

## Machine capacity and practical limits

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

## Recommended operating envelope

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

## Measurement method and limitations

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
