<div align="center">

# TuringSim

**Modular C++17 Simulation Platform for N/N+1 Multi-Die AI SoC & Wafer-Scale Engine Architecture Research**

*C++17 · CMake ≥ 3.14 · Multi-Ring NoC · 3DIO · D2D SLLC · COC / HA / L2 / HBM3 · WSE*

[简体中文](README.md) · **English**

[Framework & Modules](#framework) · [Mixed CA/TLM Co-Sim](#co-sim) · [Core BIU Interface](#biu) · [Roadmap](#roadmap) · [Alignment Timeline](#milestones)

</div>

---

TuringSim is a simulation platform built for **N/N+1** architecture research, covering multi-die AI SoCs (DV2xx 12-top + 2-bottom Multi-Ring NoC, 3DIO, D2D SLLC, COC, HA/L2/HBM3) and Wafer-Scale Engine (WSE) workloads and interconnects, with native support for mixed-granularity co-simulation.

<a id="framework"></a>
## 1. Framework Architecture & Internal Module Simulators

### 1.1 Codebase Structure & Module Dependencies

The repository uses `noc-simulator/` as the top-level CMake entry point. Sub-simulators are decoupled through the shared `noc_fabric` base library, allowing `core-simulator` and `memory-simulator` to be swapped at configure time by directory:

```text
  ┌─────────────────────────┐    ┌─────────────────────────┐
  │ wse-workload-generator/ │───▶│      integration/       │
  │   LLM / Parallel → CSV  │    │  Topology Map & DAGs    │
  └─────────────────────────┘    └────────────┬────────────┘
                                              │
                                              ▼
  ┌──────────────────────────────────────────────────────────────────────┐
  │  noc-simulator/  (Top-Level Build & Protocols: Core/Fabric/Trace)    │
  │   ┌────────────────────┐   ┌──────────────────────────────────────┐  │
  │   │  core-simulator/   │   │          memory-simulator/           │  │
  │   │  -DCORESIM_DIR     │   │          -DMEMSIM_DIR                │  │
  │   └─────────┬──────────┘   └──────────────────┬───────────────────┘  │
  │             │ depends on coresim/api/         │ depends on memsim/api/│
  │             ▼                                 ▼                      │
  │   ┌───────────────────────────────────────────────────────────────┐  │
  │   │  noc_fabric (Shared Base: SimKernel / Fabric / NocPort/Stats) │  │
  │   │  chi_ring_fabric (Multi-Ring) + dio3d/ + sllc/ + graphs/      │  │
  │   └───────────────────────────────────────────────────────────────┘  │
  └──────────────────────────────────────────────────────────────────────┘
```

- **One-Way Decoupling**: `noc-simulator` depends only on the public `coresim/api/` and `memsim/api/` headers. `core-simulator` and `memory-simulator` have no direct dependency on each other; address interleaving is injected via `AddressMap` callbacks.
- **Two Workstreams, One Base**: The same `noc_fabric` foundation drives both the **DV2xx multi-die SoC (Multi-Ring + 3DIO + D2D SLLC)** and the **WSE 2D Mesh / TileGraph bufferless deflection NoC**.

### 1.2 Internal Module Simulators

| Directory | CMake Target | Role & Internal Sub-Modules |
| --- | --- | --- |
| `noc-simulator/` | `noc_fabric`<br>`chi_ring_fabric`<br>`simulator` | **Interconnect & Simulation Kernel**:<br>• `fabric/`: multi-clock + discrete-event kernel (`SimKernel`), unified port & credit contract (`NocPort` / `TxStage`), `Endpoint`, and stats/tracing utilities;<br>• `graphs/ring/`: DV2xx 12-top + 2-bottom Multi-Ring NoC, ring bridges (`Bridge` / `LinkGateway`), `DieEngine`, and CHI ring engine;<br>• `dio3d/`, `sllc/`: vertical 3DIO and horizontal D2D SLLC die-to-die links (packing, arbitration, and credit backpressure);<br>• `graphs/`, `arbiters/`, `routingAlgorithms/`, `generators/`: WSE 2D Mesh / TileGraph bufferless deflection NoC, routing/arbitration, and synthetic traffic;<br>• `protocols/`, `endpoints/`: `CoreProtocol`, `FabricProtocol`, `TraceProtocol`, `CollectiveProtocol`, and reference endpoints (`SyntheticRequester` / `FixedLatencyMemory` / `CycleMemory`). |
| `core-simulator/` | `coresim` | **Core Models & Bus Interface**:<br>• `api/`: public contract (`CoreNodeIf.h`, `AddressMap.h`, `CoreParams.h`, `TaskTable.h`, `Dispatcher.h`);<br>• `Biu`: **mandatory-reuse** bus interface unit (dual-port selection, TxnID/sub-channel allocation, ROB/OSTD/STB limits, `CbusyThrottle` / `srcfc_dfw` throttling, and CHI handshakes);<br>• `AiCore`: default TLM AI Core model (Cube / MTE / Vector pipelines and tile-buffer dependencies);<br>• `StimCore`: coreless BIU CSV stimulus replay model for standalone memory/interconnect verification;<br>• `RoundRobinDispatcher`: lightweight barrier-wave block dispatcher. |
| `memory-simulator/` | `memsim` | **Memory Subsystem Models**:<br>• `api/`: public contract (`CocNodeIf.h`, `HaNodeIf.h`, `L2BufferIf.h`, `HbmIf.h`, `Interleave.h`);<br>• `interleave/`: DAW multi-level address interleaving and routing (`IPoly` / `DawModes` / `Interleaver`);<br>• `coc/`: TOP-die coalesce buffer (`CoalesceBuffer`, `LockTable`, `RateLimiter`, 3DIO/proxy routing);<br>• `homeagent/`: Home Agent (HHA) with protocol queue, lock table, merge buffer, 512-set `TagDir`, and `L2BufferStub` / `DmcStub`;<br>• `l2buffer/`, `hbm/`: multi-bank L2 buffer scheduler/read pipe (`BankScheduler` / `ReadPipe`), plus HBM3 multi-channel TDM and DRAM bank state machine/refresh (`Dmc` / `BankState` / `Refresh` / `Tdm`). |
| `wse-workload-generator/` | — (Python) | **WSE Workload Generator**: turns LLM configs and parallelism strategies into node-level compute/comm CSVs and untimed instruction traces. |
| `integration/` | — (Python / cfg) | **WSE Integration Layer**: topology mapper and collective dependency DAG adapters connecting `wse-workload-generator` to `noc-simulator`. |
| `docs/` | — | Design notes, topology format specs, architecture diagrams, and subsystem verification records (see [docs/calibration/](docs/calibration/)). |

### 1.3 Quick Build & Test

Requirements: C++17 compiler, CMake ≥ 3.14, `fmt` (OpenMP optional).

```bash
# 1. Default build (compiles core-simulator and memory-simulator as subdirectories)
cmake -S noc-simulator -B noc-simulator/build -DCMAKE_BUILD_TYPE=Release
cmake --build noc-simulator/build -j

# Optional: substitute external Core or Memory simulators by directory
cmake -S noc-simulator -B noc-simulator/build -DCMAKE_BUILD_TYPE=Release \
  -DCORESIM_DIR=/path/to/custom-core-simulator \
  -DMEMSIM_DIR=/path/to/custom-memory-simulator

# 2. Fast filtered unit tests
./noc-simulator/build/fabric_tests sllc_
./noc-simulator/build/fabric_tests coc_ncbwr_
./noc-simulator/build/fabric_tests coc_buffer_
./noc-simulator/build/fabric_tests core_protocol_spec_parse
./noc-simulator/build/fabric_tests core_protocol_pg_vring_boost_parse

# 3. NoC regression suite
python3 noc-simulator/scripts/run_tests.py
```

> [!TIP]
> Always pass a test-name prefix filter to `fabric_tests` rather than running the full unfiltered binary. Standalone NoC usage and configuration details live in [noc-simulator/README.md](noc-simulator/README.md).

---

<a id="co-sim"></a>
## 2. Mixed-Precision Architecture: Flexible Cycle-Accurate & TLM Co-Simulation

TuringSim natively allows **Cycle-Accurate** and **TLM (Transaction-Level)** models to coexist and be interchanged within the same simulation, giving engineers a clean trade-off between simulation speed and timing fidelity.

### 2.1 Unified Multi-Clock + Discrete-Event Kernel (`fabric::SimKernel`)

Headers: `noc-simulator/include/fabric/Kernel.h` · `noc-simulator/include/fabric/Time.h`

All components share a single picosecond timeline (`fabric::Tick`). Multiple `ClockDomain`s at arbitrary frequencies and clockless discrete events (`scheduleAt` / `scheduleIn`) run together inside one `SimKernel`. At every timestamp `T`, execution follows a fixed deterministic three-phase order:

```text
  Timestamp T:  [ 1. Discrete Events (FIFO) ]  ──▶  [ 2. Clocked::evaluate(c) ]  ──▶  [ 3. Clocked::commit(c) ]
                     (for TLM endpoints)           (read committed · stage writes)     (make staged writes visible)
```

This two-phase contract guarantees that component registration order and clock-domain mixtures never alter simulation results.

### 2.2 Granularity-Agnostic Ports & Interchangeable Base Classes

Headers: `noc-simulator/include/fabric/NocPort.h` · `noc-simulator/include/fabric/Endpoint.h` · `noc-simulator/include/endpoints/Endpoints.h`

Every node communicates with the interconnect solely through `fabric::NocPort` (`canSend` / `send` / `PortSink::canAccept` / `PortSink::deliver`). `TxStage` staging ensures a sent transaction is consumed on the first fabric clock edge strictly after its send tick (`when < now`), isolating node clock domains and evaluation order.

| Base Class | Clocking Model | Injection Path | Delivery Path | Typical Use |
| --- | --- | --- | --- | --- |
| `fabric::CycleEndpoint` | Dedicated `ClockDomain` | Calls `NocPort::canSend/send` directly in `evaluate/commit` | `deliver(txn, now)` | Cycle-accurate / superscalar cores, cycle-accurate memory models |
| `fabric::TlmEndpoint` | Clockless | `TlmPortAdapter` translates `submit(txn, when, portIdx)` to credit-driven injection | `onReceive(txn, now)` | Fast TLM cores, fixed-latency / event-driven memory models |

Both share the same `fabric::Endpoint` lifecycle and `endpoints/Protocol.h` contract and are drop-in interchangeable on any `Fabric` (demonstrated by `FixedLatencyMemory` vs. `CycleMemory`).

### 2.3 Cross-Subsystem Mix-and-Match Matrix

| Subsystem | Available Granularities & Models | Switch / Replacement Mechanism |
| --- | --- | --- |
| **Interconnect / Links** | Cycle-accurate: `MultiRingFabric`, 3DIO, D2D SLLC, WSE `GraphFabric` | Config-driven topology & protocol |
| **Core Side** | TLM (default `AiCore`), coreless replay (`StimCore`), cycle-accurate synthetic (`SyntheticRequester`), or external Cycle-Accurate / Superscalar Core | Runtime `stim=<csv>`; configure-time `-DCORESIM_DIR=<path>` (`CycleEndpoint` or `TlmEndpoint`, with **mandatory** `coresim::Biu` + `coresim::ICoreNode`) |
| **Memory / HA / COC** | TLM fixed-latency (`FixedLatencyMemory`), cycle-accurate (`CycleMemory`), or full hierarchy (`HomeAgent` + `L2Buffer`/`stub` + `HBM`/`stub`, `coc=on\|off`) | Runtime `mem=tlm\|cycle\|ha`, `coc=on\|off`; configure-time `-DMEMSIM_DIR=<path>` |

> [!NOTE]
> Use fast TLM compositions for broad early-stage design-space exploration, then progressively swap bottlenecks (Core, NoC/Link, or Memory) to cycle-accurate implementations without modifying peer modules or the protocol stack.

---

<a id="biu"></a>
## 3. Core BIU Interface & Pluggable Core Simulators

> [!IMPORTANT]
> The simulator's **NoC interface (`fabric::NocPort` and CHI protocol) is fixed infrastructure**. For any pluggable Core simulator (built-in `AiCore` or a future Cycle-Accurate / Superscalar Core), **reusing `coresim::Biu` is mandatory**—without routing requests through the Core BIU, a core model cannot produce valid CHI traffic conforming to protocol, routing, and sub-channel rules for injection into the NoC.

```text
  ┌─────────────────────────────────────────────────────────────────────┐
  │  Core Execution Model (AiCore / External Cycle-Accurate / OoO Core) │
  │    • Must implement coresim::ICoreNode (coresim/api/CoreNodeIf.h)   │
  │    • Inherits fabric::CycleEndpoint or fabric::TlmEndpoint          │
  │    • Emits MemOp requests; advances ROB / LSQ in Done callbacks     │
  └──────────────────────────────────┬──────────────────────────────────┘
                                     │ MemOp / Done callback (mandatory)
                                     ▼
  ┌─────────────────────────────────────────────────────────────────────┐
  │  Core BIU Layer: coresim::Biu (mandatory reuse for NoC injection)   │
  │    • AddressMap lookup / dual-port selection / TxnID & subChannel   │
  │    • ROB / OSTD / STB limits, CbusyThrottle & srcfc_dfw throttling  │
  │    • CHI handshakes (Read / Write / Atomic) & Submit / onResponse   │
  └──────────────────────────┬──────────────────────┬───────────────────┘
                             │ port 0 (lo / ring0)  │ port 1 (hi / ring1)
                             ▼                      ▼
  ┌─────────────────────────────────────────────────────────────────────┐
  │  Fixed NoC Infrastructure Interface: fabric::NocPort (2 ports/core) │
  │    1.5 GHz · 64 B flit · TxStage credit staging                     │
  │    CHI channels: REQ(1 sub) / RSP(2 sub) / SNP(1 sub) / DAT(2 sub)  │
  └─────────────────────────────────────────────────────────────────────┘
                                         │
                                         ▼
            Multi-Ring NoC / COC / 3DIO / D2D SLLC / HA / L2 / HBM3
```

### 3.1 Mandatory Core BIU Interface (`coresim::Biu` + `MemOp`)

Headers: `core-simulator/include/coresim/Biu.h` · `Pipeline.h` · `CoreConfig.h`

All integrated Core simulators **must** wrap memory operations as `coresim::MemOp` (`kind`, `addr`, `size`, `partial`, `chan=-1|0|1`, `owner`, `stimTag`) and route them through `coresim::Biu`:

| Category | Key APIs / DV2xx 12-top AICore Defaults (see `core-simulator/data/`) |
| --- | --- |
| **Mandatory Wiring** | `bind(chanPorts, submit, done)` binds both `NocPort` descriptors, the `Submit` callback (backing `canSend/send` or `TlmEndpoint::submit`), and the `Done` callback |
| **Issue & Completion** | `pushRead(op)`, `issueReads(now)`, `canAcceptWrite()`, `pushWrite(op, now)`, `onResponse(txn, now)`, `busy()` (plus `configureDfw` / `dfwTick` when `dfw=on`) |
| **Port Selection** | `port_select=addr\|rr` (default `rr` dual-port round-robin) |
| **Outstanding Limits** | `rob_depth=720`, `read_ostd_64b=512`, `stb_depth=720`, `issue_interval_cycles=1` |
| **Congestion Control** | `CbusyThrottle` (4-level `BIF_REV_LIMIT` sliding window) and optional `srcfc_dfw` lookahead issue |

### 3.2 Fixed NoC Infrastructure Interface (`fabric::NocPort`)

Headers: `noc-simulator/include/fabric/NocPort.h` · `Endpoint.h` · `Time.h`

- **Port Topology**: Each core binds **2 `fabric::NocPort`s** on the same die (default `bus channel 0` = lower `port` ID / `ring0`, `channel 1` = higher `port` ID / `ring1`).
- **Clock & Width**: Picosecond global ticks (`fabric::periodFromGHz(1.5)`). DV2xx AIC defaults to 1.5 GHz and 64 B flits across 4 CHI channels (`REQ=0, RSP=1, SNP=2, DAT=3`), with `PortInfo::subChannels` defaulting to `{1, 1, 1, 1}` and configured to `{REQ:1, RSP:2, SNP:1, DAT:2}` on DV2xx (1 write DAT flit/cyc + 2 read DAT flits/cyc per port; 384 GB/s read and 192 GB/s write combined per core).
- **Contract** (see Section 2 for `CycleEndpoint` vs. `TlmEndpoint`):
  - `NocPort::canSend(ch, sub)` / `send(txn)`: credit-based per-`(channel, subChannel)` staging consumed on the next fabric clock edge via `TxStage`.
  - `PortSink::canAccept(txn)` / `deliver(txn, now)`: fabric commit-phase delivery; returning `false` backpressures the fabric directly.
  - `NocPort::setFlitInjectHook(FlitInjectHook)`: optional NI flit-acceptance callback (e.g., for `srcfc_dfw` write-beat tracking).

### 3.3 CHI Transactions & Key Fields Generated by BIU

Headers: `noc-simulator/include/endpoints/Protocol.h` · `noc-simulator/include/fabric/Transaction.h`

| Request Type | CHI Handshake Orchestrated by BIU |
| --- | --- |
| `Read` | `REQ(ReadNoSnp)` → `DAT(CompData, size)` |
| `Write` | `REQ(WriteNoSnp)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `RSP(Comp)` (also supports combined `RSP(CompDBIDResp)` → `DAT(NCBWrData, size)`) |
| `AtomicStore` | `REQ(AtomicStore)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `RSP(Comp)` |
| `AtomicLoad` | `REQ(AtomicLoad)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `DAT(CompData, size)` (`ReqInfo::kind == ReqKind::AtomicLoad`) |

| Field | Struct | Description |
| --- | --- | --- |
| `src` / `dst` | `Transaction` | Source port ID and target HA port ID (resolved via `AddressMap::target(addr)`) |
| `tag` | `Transaction` | Core-local TxnID; `subChannel = tag % subChannels[ch]` spreads traffic across sub-channels |
| `addr` | `Transaction` / `ReqInfo` | Physical byte address used by COC / DAW / HA routing and cache indexing |
| `sizeBytes` / `reqSizeBytes` | `Transaction` | DAT payload bytes / REQ byte size (fabric splits into `flitBytes` flits and delivers once complete) |
| `payload` | `Transaction` | `std::shared_ptr<endpoints::ReqInfo>` (`requestId`, `size`, `kind`, `datSlot`, `addr`) |
| `cbusy` / `dfwLevel` / `dfwSrc` | `Transaction` | Fabric congestion level (`0..3`) and independent `srcfc_dfw` feedback signals |

### 3.4 Pluggable Core Contract & 3-Step Integration

Headers: `core-simulator/include/coresim/api/CoreNodeIf.h` · `AddressMap.h` · `CoreParams.h` · `TaskTable.h` · `Dispatcher.h` (`kCoreIfVersion = 1`)

`noc-simulator` depends solely on `coresim/api/` and drives cores via `createCoreNode(params, coreId, addrMap, &out)` and `ICoreNode` (`coreId`, `canKickstart`, `kickstart`, `setBlockEndHandler`, `counters` / `resetCounters` / `collectStats`, `configureDfw` / `dfwStats`). `CoreParams` forwards `corecfg=<file>` and `core.<key>=<val>` overrides.

1. **Create an external core directory** with a `CMakeLists.txt` defining a static library target `coresim` (linked against `noc_fabric`, exposing `coresim/api/`).
2. **Implement the core with mandatory `coresim::Biu` reuse**: inherit `fabric::CycleEndpoint` (or `TlmEndpoint`) and `coresim::ICoreNode`, emit memory accesses as `MemOp` into `Biu` to inject CHI transactions over the 2 bound `NocPort`s, forward incoming responses in `deliver` to `Biu::onResponse`, advance ROB/LSQ inside `Done`, and fire `BlockEnd` on block completion.
3. **Build and attach**: export `coresim::createCoreNode(...)`, configure with `-DCORESIM_DIR=/path/to/custom-core`, and run `CoreProtocol`.

### 3.5 Coreless Stimulus Replay (`StimCore`)

For standalone SoC verification, `coresim::StimCore` (`core-simulator/include/coresim/StimCore.h`) replays recorded BIU request CSVs:

- `CoreProtocol` keys: `stim=<csv>`, `stimBypassBiu=on|off`, `stimIncludeSys=on|off`.
- By default (`stimBypassBiu=off`), replayed requests still traverse the real `Biu` (tag allocation, sub-channel selection, outstanding limits, and `DBIDResp -> NCBWrData` handshake); set `on` only for explicit BIU-bypass runs.

---

<a id="roadmap"></a>
## 4. Roadmap

| Track | Scope & Key Deliverables |
| --- | --- |
| **1. Wafer-Scale Engine (WSE) Platform** | Unify the WSE 2D Mesh / TileGraph communication simulator with the shared `fabric/` base (multi-die links, on-die memory/compute nodes) for wafer-scale topology and interconnect co-simulation |
| **2. Superscalar / Cycle-Accurate Core Integration** | Plug cycle-accurate / superscalar cores onto the fixed NoC infrastructure via `-DCORESIM_DIR` + `fabric::CycleEndpoint` + mandatory `coresim::Biu` / `coresim::ICoreNode`, replacing the analytic TLM `AiCore` to model issue pipelines and core–fabric backpressure |
| **3. Scheduler Integration** | Evolve from the lightweight `RoundRobinDispatcher` to a hardware-oriented task/block scheduler supporting multi-task dependency orchestration, core-group / die affinity mapping, and dispatch latency modeling |
| **4. Workload Adaptation & Integration** | Extend beyond GEMM, MicroBench, and BIU CSV stimuli to unified ingestion of representative AI operators (Attention, MoE, GEMM, collectives) and real memory/communication traces (bridging `wse-workload-generator` and `CoreProtocol`) |

---

<a id="milestones"></a>
## 5. Internal ESL Alignment Timeline & Milestones (`align` Branch)

<p align="center">
  <img src="docs/alignment_timeline.svg" alt="TuringSim DV2xx SoC internal ESL alignment milestones timeline" width="100%" />
</p>

Built from `align` branch commit dates (`b34c155..2fb970d`, 2026-12-12 → 2026-12-25), presented as chronological event milestones along a calendar-date axis rather than a curve:

| Date | Phase / Rounds | Alignment Milestone | Key Outcome |
| --- | --- | --- | --- |
| **12-12** | Phase 0–1 | Static config audit & first `bl00` BIU replay | **7/7 module configs at 0 diff**; canonical schema & diff/audit pipeline live |
| **12-14** | Phase 2 · R1–R7 | Deadlock-free Proxy HA L2 + exact 3DIO routing | `bl00` (1.02M reqs) `15,789 ns` (~1%); bot-ring stall −98.6%; 3DIO `92,790/92,790` |
| **12-15** | Phase 3 · R8–R10 | Expanded to `ll17` / `d07` / `af01` stress & unblocked | Fixed `d07` (`+53.7% → -5.1%`) & `af01` timeout (`+257% → +4.2%`) |
| **12-16** | R12 | HHA TX DAT backpressure & miss-buffer credits | First multi-case plateau: `ll17 +12.6%`, `d07 -4.6%`, `af01 +5.7%` |
| **12-18** | R18–R21 | Per-pipeline HA pool split & `txDat=0` default | `ll17` dropped `+42% → +10.2%`; `af01` at `+6.7%` |
| **12-22** | R22–R24 | Restored 512-set TagDir hash & PG NIXbar fix | Eliminated COC `lockWaiters` starvation; max delta `~11.3%` |
| **12-23..24** | R26–R30 | HA/COC alignment & SLLC dual-lane packing fix | `dozeDirectBypass=false`, direct HBM proxy WB, `ll17 +24.0% → +7.7%` |
| **12-25** | **R32 (Sign-Off)** | SLLC 152b segmented (`mode 3`) + balanced COC subch | **`ll17 -4.33%`, `d07 -4.73%`, `af01 +4.80%`** (`drained=1 / inFlight=0 / leaked=0`; optional `af01:hbm_q512`: `+2.41%`) |

See [docs/calibration/STATUS.md](docs/calibration/STATUS.md) and [docs/calibration/MICROARCH_CALIB_MAP_R27.md](docs/calibration/MICROARCH_CALIB_MAP_R27.md) for the full alignment table, frozen configuration stack, and residual notes. Regenerate the SVG with `python3 docs/generate_alignment_timeline.py`.
