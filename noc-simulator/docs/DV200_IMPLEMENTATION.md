# DV200 multi-ring NoC and the composable fabric layer

This document describes what was added to noc-simulator to model the DV200
NoC (die0 = AI_BOTTOM_DIE, die1-6 = AI_TOP_DIE, see `NOC_TOPOLOGY.md`) and how
node models attach to it. Everything here is additive: the existing
deflection engine, its protocols and the wrapper flow are unchanged and their
outputs are byte-identical.

## 1. Layers

```
 node models / traffic        include/endpoints, protocols/FabricProtocol
        |  NocPort + Transaction (fabric/ only)
 fabric::Fabric               include/fabric        topology independent
        |
   +----+-----------------------------+
 graphs/GraphFabric          graphs/ring/MultiRingFabric
 Mesh / Torus / TileGraph /  MultiDieTopology -> DieEngine x N
 Graph + existing Simulator  RingNet / NI / RBRG / Bridge / LinkGateway
                                     |  fabric::DieLink (LinkPort / LinkPeer, CHI flits + credits)
                             dio3d::Dio3d x links      fabric/ only
```

| Directory | Contents |
|---|---|
| `include/fabric/` | `SimKernel` (multi-clock + events), `Transaction`, `NocPort`, `Endpoint` (`CycleEndpoint`, `TlmEndpoint`, `TlmPortAdapter`), `Fabric`, `Stats`, `DieLink` (die-to-die link interface) |
| `include/graphs/ring/` | static topology (`Ring`, `MultiRing`, `MultiDieTopology`, `PortConfig`) and the ring timing engine (`RingNet`, `NetworkInterface`, `Bridge`, `LinkGateway`, `DieEngine`, `MultiRingFabric`) |
| `include/dio3d/` | 3DIO model (`Dio3d`, `Dio3dConfig`, `Dio3dPerfCnt`) after `docs/external_impl/04_3dio.md`; depends on `fabric/` only |
| `include/graphs/ring/policies/` | ring mechanisms: `ETag`, `Swap` (L1/L2), `Cbusy`, `LeafTag`, `FlowCtrl`, `Mechanisms` switches (i-tag lives in `RingNet`) |
| `include/graphs/GraphFabric.h` | `Fabric` adapter over the existing deflection engine |
| `include/endpoints/` | reference nodes: `SyntheticRequester`, `FixedLatencyMemory` (TLM), `CycleMemory` (cycle), `SinkEndpoint`, `NodeSet` binder |
| `include/protocols/FabricProtocol.h` | traffic driver usable on every fabric |
| `data/dv200/` | the DV200 ESL export + `system.cfg`; `PROVENANCE.json` lists the origin of every file |
| `scripts/dv200/import_dv200.py` | re-imports the export and checks the topology counts |
| `tests/fabric/` | dependency-free test suite (`build/fabric_tests`) |

The ring engine is a separate engine next to `Simulator`, not a variant of
it: DV200 rings have multi-cycle links, a direction fixed at injection, eject
failures that loop the flit around the ring instead of deflecting it, finite
NI/RBRG buffers with ejection back-pressure, slot-based injection and several
clock domains. None of these fit the 4-direction `Graph` / `Arbiter` /
`RoutingAlgorithm` model. Both engines meet at `fabric::Fabric`.

## 2. Node interface (composability)

A node sees only `fabric/`:

* `NocPort::canSend(ch, sub)` / `send(TxnPtr)` with credit semantics: one
  staging register per (channel, sub-channel); the fabric takes it on its
  first clock edge strictly after the send time.
* `PortSink::canAccept(txn)` / `deliver(txn, now)`: deliveries happen in the
  fabric's commit phase; `canAccept() == false` back-pressures the fabric.
* `Transaction` carries src/dst `GlobalPortId{die, port}`, channel
  (REQ/RSP/SNP/DAT), sub-channel, opcode, tag, size, an opaque `payload`,
  timestamps and fabric statistics (`cbusy`, ring changes, eject failures, die
  crossings, deflections). The fabric never interprets opcode/tag/payload.

Two ways to attach a node:

| Kind | Base class | Timing |
|---|---|---|
| cycle accurate | `CycleEndpoint` | own clock domain, `evaluate()` / `commit()` every cycle, calls `canSend` / `send` itself |
| transaction level | `TlmEndpoint` | no clock; `submit(txn, when)` and `onReceive(txn, now)`; a `TlmPortAdapter` converts submissions into the credit protocol on the fabric clock |

`SimKernel` processes each time point as: events, then `evaluate()` of every
clocked component with an edge at that time, then `commit()` of the same
components. Registration order therefore never changes results, and nodes in
any clock domain can be mixed. `tests/fabric/test_fabric.cpp` checks that the
same memory model as TLM and as a cycle-accurate node gives identical
latency, and that mixed node populations run to completion.

Traffic is bound by **role** (`requester`, `memory`, `forwarder`, `other`).
The multi-ring fabric takes roles from `system.cfg`; `GraphFabric` maps
`cores` to requesters and `memoryControllers` to memories. The same
`FabricProtocol` line therefore runs unchanged on DV200 and on Mesh / Torus /
TileGraph / Graph topologies.

## 3. Data

`data/dv200/` is a verbatim copy of the ESL export found in
`bufferless-ring-noc/docs` (`bottom_manyring.csv`, `Network_parameter*.csv`,
port TOMLs, `top_ring_cfg/ring_cfg/*`). The C++ loader reads the original ESL
formats, so a newer export can be dropped in. Three bottom-die files and the
3DIO parameter file are missing from the export and are generated by the
import script, marked with a header line:

| File | Source of the values |
|---|---|
| `port_sllc_d2d.toml`, `port_sllc_d2u.toml` | `NOC_TOPOLOGY.md` 9.5 / 10.5.3. DAT uses `l1SwapDirection 0` because the documented `2` with `maxSplitNum 1` violates the reference `TPortConfig` validation. |
| `Network_parameter_common.csv` (bottom) | `noc_setup.md` 4.2; no `etagReserveCycle` (reference value 0, `NOC_TOPOLOGY.md` 14-16) |
| `parameter_base/3Dio.cfg` | `external_impl/04_3dio.md` 3.2 (ESL `3Dio.cfg`, same keys); `system.cfg: 3dio parameter_base/3Dio.cfg` |

Differences between the export and `NOC_TOPOLOGY.md` (the export wins):

| Item | NOC_TOPOLOGY.md | Export |
|---|---|---|
| bottom device IDs | 241 (16 D2U) | 235 (10 D2U, all 1x2) |
| bottom device NIs | 434 | 438 |
| 3DIO numbering | `0x100+i` / `0x101+i` | `0x100+2i` (H ring pair) / `0x101+2i` (V ring pair), 96 ports `0x100..0x15f` |
| RBRG `outputBufferDepth` | 13 | 15 |
| RBRG L1 thresholds | 3 / 5 | 6 / 8 |
| per-hop latencies | histograms only | exact per link and per channel (`_Req`, `_Snp`) |

The 48 3DIO links follow `bottom_daw.cfg`: link `i` joins bottom ports
`0x100+2i,0x101+2i` with top die `1 + i/8`, COC group `i%8`
(`0x40+2q,0x41+2q`). Each link is one T3Dio instance (reference
`SoC_MD::initial3Dio`): src port 0 is the TOP COC IO port, tgt ports 1 and 2
are the two BOTTOM ports. By default the COC is not modelled and its two ring
ports share the src port; `io=0x50+q` on each link line names the COC IO
port, to which an optional COC model binds (see 4b).

## 4. Ring engine

The engine follows the reference ESL model (`bufferless-ring-noc/src`):

* `RingNet` = one ring for one (channel, sub-channel). Per cycle and cross
  station: take arriving flits (`isTgtCs` picks the ejection slot and switches
  to all candidate targets), update merge state and NI candidates, then the
  reference order: eject (insert-after-remove CSs eject first), i-tag
  replacement, injection (round robin over UP/DOWN), L2 swap marking, dynamic
  leaf tags. Links are delay lines of the configured latency.
* `NetworkInterface` = share buffer / single or double split buffer, input
  heads per direction, `candidateArb` (single side, i-tag, L1 swap, empty
  highway, fuller buffer, round robin), output buffer with merge round robin,
  e-tag reserve state, swap state, cbusy and token bucket. RBRG NIs hand flits
  directly to their peer on the other ring and compute the next-ring targets
  when the flit enters the bridge.
* `MultiRing` builds the reference routes: 0-hop, H<->V 1-hop with
  `routingStrategy1Hop`, V-H-V 2-hop with `routingStrategy2Hop` and, with
  `two-hop policy dv200`, the reference device whitelist and HA / STARS
  H-ring pinning. `portIdGroup` targets merge the routes of all members.
* `Bridge` is the `NocPort`: 1x1 or 1x2 with `dualRingRouteFlag`,
  `dualRingRRFlag` and `adaptRouteFlag` NI selection, DAT split into
  `flitBytes` flits (128 B bottom, 64 B top), reassembly before delivery.
* `LinkGateway` adapts the gateway bridges of one 3DIO port to the link: it
  splits each complete transaction into link flits (DAT: BOTTOM die
  `flitBytes`, 128 B), sends at most one flit per die cycle and (channel,
  sub) under the link's credits, reassembles arriving flits and hands the
  transaction to the member bridge with the lowest route cost. It is driven
  in `DieEngine::commit()` between bridge drain and inject. A TOP gateway of
  a link with `io=<port>` also owns a `GatewayIoPort` (`die<d>.COC_IO.0x<p>`,
  device type `COC_IO`, role forwarder): a `NocPort` that is not on the ring
  and only reaches the peer die. Its sends go straight into the gateway's
  link queue, transactions addressed to it are delivered from the gateway
  without touching the ring, and other dies route to it over that link only.
* Cross-die routing picks the next die by BFS over links and, among its
  gateways, either interleaves destinations over links (default; stands in
  for DAW address interleaving) or takes the nearest (`gateway=nearest`).

## 4a. 3DIO (`dio3d::Dio3d`)

Flit-level model of the reference T3Dio (`external_impl/04_3dio.md`),
non-xbar mode, behind the fixed interface `fabric/DieLink.h`:

* `LinkPort` (link side, called from the NoC's `commit()`): `credits(ch, sub)`
  / `send(flit)`; a flit becomes visible on the first link edge strictly after
  the send. `LinkPeer` (NoC side, called from the link's `evaluate()`):
  `credits`, `accept(flit)`, `costTo(dst)`. Results are therefore independent
  of registration order and of the NoC clock. Another link model (RTL
  co-simulation, third-party) only has to implement `DieLink` + `LinkPort`;
  `MultiRingFabric::buildLink` is the single place that creates links.
* Per port and (channel, sub): rx buffer (TOP 7 / BOTTOM 12, ready after
  `p_rx_*_trans_latency`), pipe towards the output port (6, ready after
  `p_*_trans_latency`), tx buffer (2). Per 2.5 GHz cycle, in the reference
  `work_phase` order: `recvChiFlit`, `sendChiFlit`, `sendChiCredit`,
  `getCbusyStatus`, `rx2pipe`, `pipe2tx`, `periodicPerfPrint`. Zero-load
  transit = rx + trans + 1 cycles: REQ/SNP 9 (3.6 ns), RSP/DAT 10 (4.0 ns).
  Peak throughput 1 flit per cycle per (port, channel, sub); DAT has two sub
  channels, 2 x 128 B x 2.5 GHz = 640 B/ns per direction.
* Credits: the NoC window is the rx size, on the BOTTOM side
  `min(rx, p_max_credit2NOC)` when `p_limit_enable`; a credit returns in the
  cycle after its flit leaves rx; every channel also draws on its
  `p_resource_pool_size` pool. Receiving into a full rx buffer asserts.
* Port select (src port -> tgt ports): `INTERLEAVE` over the reachable
  targets by `(dst.port + 7 * dst.die)`, `MAXCREDIT` = most NoC credits,
  round robin on ties. The first flit of a transaction decides for all.
* cbusy: RX levels from rx occupancy (4/8/12), TX levels from pipe + tx
  occupancy (3/5/7); stamped as `max(old, new)` on RSP / DAT flits in
  `rx2pipe`, carried into `Transaction::cbusy`. Active only with
  `p_cbusy_en` and the `cbusy` mechanism.
* `Dio3dPerfCnt`: per port / channel flit counters, transit cycles, buffer
  peaks, pool peaks, cbusy marks, tx-blocked cycles, and a buffer sample every
  `p_perf_interval` (2000) cycles. Stats keys `dio3d*` (totals over all
  links, peaks = max), `detail=1` writes `3dio_<tag>.csv`.
* Load-time checks: unknown keys, `p_3dio_has_xbar true`,
  `p_dat_flit_merge_enable true`, a link without exactly one `top` die, and a
  `p_sub_channel_cnt` different from a linked die's sub channels are errors.
  The former key `linkparam` is rejected with a pointer to `3dio`.

## 4b. COC (optional, `memory-simulator`)

`../memory-simulator` (CMake target `memsim`, path `MEMSIM_DIR`) holds the
memory side of the chip: the COC with its coalesce buffer
(`external_impl/03_coc_coalesce_buffer.md`), and placeholders for L2 buffer,
HomeAgent and HBM. The NoC side only includes `memsim/api/`
(`CocNodeIf.h`: `ICocNode`, `CocCounters`, `createCocNode`; `MemParams.h`).

* Binding: one COC per link with an IO port; its RING_PORTs are the link's
  TOP gateway bridges, its IO_PORT is the gateway IO port (bound last).
* Transit: a sink returning `PortSink::takesTransit() == true` on a gateway
  bridge receives the transactions that would otherwise go to the link. The
  COC terminates the cores' requests there and re-issues them towards the HA
  with its IO port as source; the HA answers to the IO port, the COC answers
  the cores. Without such a sink the bridge behaves as before.
* Model (TLM, not cycle accurate, COC cycles at `p_frequency`): rx buffer
  latency, schedule buffer, `p_local_pipeline_cnt` address-interleaved
  4-stage lanes, lock table lookup (merge when the sectors are contained,
  same kind, fewer than `p_coalesce_buffer_max_coalesce_number` members,
  writes only before they are sent; conflicts wait for the owning entry),
  tx request buffer and bypass FIFO (schedule buffer full: bypass or
  back-pressure by `p_schdbuf_full_policy`; lock table full: bypass with
  `p_doze_req_bypass_en`, otherwise wait), read REQ limiter (accumulator
  decay), one downstream REQ per cycle, `p_dat_flit_throughput` DAT flits per
  cycle per direction. Upstream responses carry the downstream cbusy.
* Parameters: ESL keys of `coalesce_buffer.cfg`,
  `../memory-simulator/data/dv200_coc.cfg` = defaults. Unknown keys and
  unmodelled features (tag / L1.5 cache, CACHE_PORT, DIDT, timeouts,
  SNP-for-REQ, parallel coalescing) set to an enabling value are errors.

## 5. Mechanisms

Each mechanism is active only if its `Mechanisms` switch is on **and** the
port / ring configuration enables it, so the default reproduces the export.
`system.cfg: mechanisms <spec>` and `FabricProtocol mechanisms=<spec>` accept
`all`, `none`, names (`itag,etag,l1Swap,l2Swap,cbusy,leafTag,niFlowCtrl,uturn,detour`; `flowCtrl` is kept as an alias for `niFlowCtrl`) and
`-name`. Note that `niFlowCtrl` defaults to **off** and is not enabled by `all` — pass `all,niFlowCtrl` (plus `flowCtrl_En true` in the ring parameter file) to activate it.

| Mechanism | Implementation | Reference behaviour kept |
|---|---|---|
| i-tag | `RingNet::sendFlitToWay` / `itagProcess` | wait >= 2 x `itagThreshold` (default 100), one live tag per CS, two-pass `canCancel`, no tagging of reserved slots |
| e-tag | `policies/ETag.h` + `RingNet::canSendFlitToLocal` | `maxReserveSlots`, grant on output pop inside `etagReserveCycle`, timeout `oneCycleLatency + 3`, no grant during L1 swap |
| L1 swap | `policies/Swap.h`, NI arbitration and eject gating | enter `< ThLow`, exit `> ThHigh` on free output slots + credit, flip buffer direction every 2 flits, eject only when the NI can inject (insert after removal) |
| L2 swap | `policies/Swap.h`, `RingNet::markL2Swap`, RBRG re-targeting | `l2SwapDuration`, main-ring targets at ring distance 2, `onceSecSwap` re-routing on the next ring |
| cbusy | `policies/Cbusy.h` | eject window (level 3 bottom / 2 top) on DAT/RSP, RSP takes the max over DAT sub-networks, buffer occupancy thresholds; marks only, written to `Transaction::cbusy` |
| leaf tags | `policies/LeafTag.h` | static placeholder slots for COC (top) / D2U (IO) with `reservedChangeRingSlot`; dynamic tags from the injection failure rate |
| flow control | `policies/FlowCtrl.{h,cpp}`, `RingNet::arbitrateFc` | six-step adaptive NI flow control (`13_ring_ni_flow_control.md`, Phases 0–3): per-NI/dir inject & eject-fail stats, sliding-window integer floor mean (samples at 65/130… vs timeouts at 64/128…), `>=` main / `>` merge thresholds, 8×15 `flowCtrlLevelTable`, reverse-direction `FlowCtrlMsg` bypass propagation (main 8 hops / merge 7 hops, wrap-around once to source), high/low-watermark credit-rate punish/reward with two-direction total clamp, floating-point token bucket (bypassed in swap/steady). Default **off** (`Mechanisms::niFlowCtrl = false` and `flowCtrl_En false`) |
| U-turn | `Ring::uturnCs`, `RingNet::tryUTurn` | `UturnConnect CS k` stations swap CC/CW flits after non-swap ejection failure (`canUturn`, max 3 swaps per flit, never swaps reserved slots); NI on a U-turn CS is rejected |
| V-detour | `MultiRing::genVringDetour`, `Bridge::startNext`, `detour.cfg` | PG-partner D2D trigger with per-channel WRR (`d2d_sllc_pg_detour_{ha2ha,ha2top,3dio}_pct`) routing via H-rings 8/9 (forward) and 11/10 (reverse), `vring_detour_3dio_map`, `Transaction::vringDetour` cross-die flag |
| Special routing | `RingParams::specialRouting`, `MultiRing::specialRoutes` | per-ring `Special_Routing CS s d dir` overrides `routeDir`; multi-ring `SpecialRoute ch src dst Choice n ...` overrides computed routes (`Choice 0` = unreachable) |

Not implemented (unused in the export, or not specified well enough to
reproduce): Push (`pushEn` / push keys), 16-port D2U export (10 D2U ports
exported per bottom die vs spec 16, open item O13), change-ring slot lists,
DMT split / multicast, `directConnect`, `ubDynRouting`, `splitBufMix`, and the
global FlowControlUnit.
Configuration keys that would enable them are rejected at load time, never
silently ignored.

Engine-specific rule: `outputBufferDepth` must be >= 2. With depth 1 the
merge round robin flips its direction every idle cycle, and on a ring with
even latency a lone flit always returns on the refused parity and never
ejects (found by `tests/fabric/test_mechanisms.cpp`).

## 6. Assumptions and open points

* The three generated bottom files (section 3).
* Top-side 3DIO: by default the COC is not modelled; the COC ring port pair
  of the link's COC group shares the 3DIO src port (`role COC forwarder`,
  sink by default). `CoreProtocol coc=on` binds the COC model (4b).
* COC: requests reach a COC through the gateway interleave (stand-in for
  DAW), so the coalescing domain is "requests that share a link", not the
  reference's 20-core domain. With `p_schdbuf_full_policy 1` the
  back-pressure stalls the bridge's shared ready queue, which also holds
  RSP / DAT; it can deadlock under heavy load (policy 0 is the default).
  Requests need `ReqInfo::addr` (set by the core model).
* 3DIO parameters come from `external_impl/04_3dio.md` 3.2, not from the
  ring export (`NOC_TOPOLOGY.md` 14-20: 3DIO width not configured).
* 3DIO points the reference document leaves open, each in one function:
  link DAT flit = BOTTOM die flit (128 B) and the gateway forwards whole
  reassembled transactions (`LinkGateway`); `p_limit_enable` limits the
  BOTTOM NoC credit window to `p_max_credit2NOC` (`creditWindow`);
  `p_bot_rxbuf_rr` = round robin between BOTTOM rx buffers into the TOP pipe,
  the "BOTTOM RR credit aggregation" is not modelled separately (`rx2pipe`);
  the RX/TX-to-flit cbusy mapping marked "to be confirmed" (`cbusyFor`);
  `INTERLEAVE` hashes the destination port instead of DAW `getV2003dIoId(addr)`
  (`portSelect`); no `flit_cbusy_src` field, only cbusy mark counters.
* Gateway choice stands in for DAW interleaving; the real DAW tables are not
  modelled.
* D2D / D2U / STARS ports: in the 1-bottom (`data/dv200/system.cfg`) system,
  D2D / D2U / STARS ports exist with their NIs and get sink endpoints. In the
  2-bottom + 12-top (`data/dv200_2bot/system.cfg` and the spec baseline
  `data/dv200_12top/system.cfg`) systems, die0 and die7 are joined by 28
  `type=sllc` D2D SLLC links (`SllcLink`, configured by
  `parameter_base/sllc_d2d.cfg` for legacy 13-cycle or
  `data/dv200_12top/sllc_d2d_12top.cfg` for spec 19-cycle latency with 64 B
  DAT flits: `ring2sllc + sllc2ring + sllcToSioe + crossSio + sioeToSllc +
  sync + sioe_sync_lat + decoder + tx_buf`, and per-PHY-cycle `txPLD`
  bit-budget packing over `lane_cnt 2` x 769 bit = 346.05 GB/s per direction,
  with `max_flits_per_cycle` 1/2/1/2 giving REQ 35.775 / RSP 31.50 /
  SNP 35.775 / DAT 342.00 GB/s). D2D NIXbar, `T3_SLLC` encoding/compression, cbusy and
  srcfc_dfw on SLLC are not modelled yet. The 4 PG D2D ports per bottom die
  (die0 `0x00/0x08/0x10/0x18`, die7 `0x04/0x0c/0x14/0x1c`), D2U (10 exported
  ports/bottom die vs spec 16, O13) and STARS remain unconnected and get sink
  endpoints.
* Spec baseline config set (`data/dv200_12top/`): pairs `system.cfg` (14 dies,
  64 B bottom/top DAT via `bottom_ncbwr_flit_bytes 0`, 96 3DIO, 28 SLLC,
  `devport AIC 1.5 1 2`, `detour detour.cfg`, `mechanisms all`) with `memory-simulator/data/dv200_12top_{daw,daw_tables,hha,l2buffer,hbm,coc}.cfg`
  and `core-simulator/data/dv200_12top_aicore.cfg`. Run via
  `experiments/dv200_12top_af01_spec/run.sh [--half]` and checked against
  `docs/external_impl/10_verification.md` by `tools/spec_check.py`. The
  existing trace-alignment configs (`data/dv200_2bot/system_188ha.cfg`,
  `sllc_d2d_af01.cfg`, `dv200_2bot_188ha_daw.cfg`, `experiments/dv200_af01_trace/`)
  are kept unchanged alongside it (O16).
* Device port clock: `system.cfg: devport <kind> <GHz> <DAT flits/cycle>
  <CompData flit cost>` paces every bridge of that device kind at the port
  clock instead of the die clock (port edges are spread evenly over die
  cycles). Per port cycle each non-DAT (channel, sub) moves one flit, DAT
  moves at most `<DAT flits/cycle>` flits per direction across its
  sub-channels, and a received CompData flit costs `<CompData flit cost>` of
  that budget. The 12top AIC uses `1.5 1 2` (BANDWIDTH_SPEC §3.3).
* Time unit: `fabric::Tick` is 1 ps (`kPsPerNs = 1000`, `periodFromGHz =
  llround(1e3 / ghz)`, D17).
* Device-side credits of a normal NI are 2 (bridge output queue).

## 7. Usage

```
# config.txt
numRepeats 1
MultiRing ../../data/dv200/system.cfg        # multi-ring topology
Mesh 8 8                                      # grid topology (optional)
DijkstraRouting                               # grid only
MinimumAverageArbiter                         # grid only
NoOpGenerator                                 # grid only: FabricProtocol makes its own traffic
FabricProtocol rate=0.2 requests=200 read=0.7 size=256 outstanding=32
FabricProtocol rate=0.2 requests=200 read=0.7 size=256 mechanisms=none
```

`experiments/dv200/config.txt` is this example. Output:
`statistics_FabricProtocol_<topology>_<traffic>` with request latencies,
throughput, cbusy histogram and per-die engine counters (injections,
ejections, eject failures, highway utilisation, i-tag / e-tag / swap / cbusy
/ leaf-tag / flow-control counters) and the 3DIO counters (`dio3d*`, see
4a). `detail=1` adds `linkload_*.csv` (per die / ring / channel / CS /
direction) and `3dio_*.csv` (per link / port / channel buffer samples every
`p_perf_interval` cycles plus an end-of-run row).

Moving from the transaction-level link (32 cycles + 32 B/cycle) to the 3DIO
model changed `experiments/dv200` (same 24000 requests, 62274 die
crossings, no leaked flits): all mechanisms read 204.14 -> 123.50 ns, write
282.01 -> 199.92 ns, max read 806 -> 189 ns; `mechanisms=none` read 204.25 ->
123.49 ns, write 281.68 -> 199.48 ns. Zero load, top AIC -> bottom HA REQ
30 -> 15 ns; the old link was also the bottleneck under this load (256 B DAT
took 8 link cycles, now 2 flits at 1 per cycle).

COC: `CoreProtocol ... coc=on [coccfg=<file>] [coc.<key>=<v>] [percoc=1]`
binds a COC on every link with an IO port and adds `coc*` stats (requests
in / out, coalescing outcomes, bypasses, buffer peaks, limiter stalls,
residency); `percoc=1` adds `coc<id>_*`. `coc=off` (default) is
byte-identical to omitting it. `gemm_small` with `dv200_aicore.cfg`, memNs 80:

| | 20 cores | 20 cores, COC | 60 cores | 60 cores, COC |
|---|---|---|---|---|
| simulated ns | 6049 | 4562 | 3880 | 3270 |
| avg / max core read ns | 294 / 1304 | 255 / 584 | 298 / 1437 | 282 / 710 |
| 3DIO transactions | 53248 | 34240 | 53248 | 28890 |
| 3DIO DAT bytes | 4456448 | 2686720 | 4456448 | 2242176 |
| COC reads in -> out | | 20480 -> 10976 | | 20480 -> 8301 |

Adding a node model: subclass `fabric::CycleEndpoint` or
`fabric::TlmEndpoint`, include only `fabric/` headers, bind it with
`endpoints::NodeSet::bind(node, fabric.port(...))` or by role. Adding a chip:
write a `system.cfg` with its dies, manyring exports, links and roles; no
code changes.

## 8. Tests

`cmake --build build && ./build/fabric_tests` (154 tests):

* topology counts of the export, ring latency totals, route reachability and
  structure, port-config validation;
* zero-load latency against the static formula, cross-ring and cross-die
  paths, three clock domains on one transfer;
* conservation and no flit leaks under heavy load with all mechanisms on,
  determinism, mechanisms-off = plain ring;
* TLM vs cycle-accurate memory equivalence, mixed node populations;
* the same traffic on DV200, Mesh and Torus; GraphFabric latency vs the
  engine's hop count;
* one scenario per mechanism (i-tag starvation, e-tag window, L1 swap
  enter/exit, L2 main-ring detour, cbusy marking) and rejection of
  unsupported keys;
* 3DIO through `DieLink` with stub NoC peers (`test_dio3d.cpp`): `3Dio.cfg`
  = documented defaults, invalid / unsupported keys rejected, zero-load 9 /
  10 cycles per channel, 1 flit per cycle saturated, back-pressure within
  every buffer depth with full recovery and no loss, INTERLEAVE / MAXCREDIT
  and per-transaction stickiness, cbusy levels and switch, idle perf sample
  at cycle 2000; on DV200, 3DIO flit / transit / buffer-peak stats
  consistency;
* AI cores (`test_core.cpp`): core model, closed loop, CoreProtocol;
* COC (`test_coc.cpp`): coalesce buffer with a fake host (zero-load issue
  cycle, merging, sector containment, member limit, write merge only before
  issue, read-after-write order, lock table / schedule buffer full policies,
  read limiter bound), parameter validation, the 48 IO ports and `io=`
  syntax, transit only to `takesTransit` sinks, IO-port traffic on its own
  link without loss, and closed loops with COCs (fewer HA reads than core
  reads, CHI handshakes for writes / atomics, tiny buffers still drain,
  rx / tx latencies add exactly their cycles, determinism, `coc=off` =
  no `coc`).

Legacy regression: the old engine produces byte-identical outputs for a
Request / CHI / ReqRep x Mesh / Torus x Dijkstra / XY x two generators x two
repeats sweep before and after this change.
