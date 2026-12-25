# 对齐状态矩阵

只记录**跑过的**结论。没有数据的格子留 `—`，不要预填。

## Phase 0 · 观测契约

| 项 | 状态 | 证据 |
| --- | --- | --- |
| 能力侦察问卷（A/B/C 三组） | **已回填** | `PHASE0_CAPABILITY_QUESTIONS.md` |
| canonical 事件格式 v1 | 已定稿 | `EVENT_SCHEMA.md` |
| ESL 侧归一化 shim | 文本格式已支持；映射表已模板化，待真实样本核对 regex | `noc-simulator/tools/esl_shim.py`、`esl_field_map.template.json` |
| MoonSim 侧归一化 | 已交付，30 项单测通过 | `noc-simulator/tools/flit_to_canonical.py` |
| 差分器 + 脱敏审计 | 已交付，演示可跑 | `noc-simulator/tools/event_diff.py` |
| 交接包生成 | 已交付 | `scripts/calibration/make_bundle.py` |
| 首次真实双跑（单包 case） | 待执行 | — |

### 侦察结论对 Phase 2 的直接影响

| 编号 | 内部答案 | 后果 |
| --- | --- | --- |
| A1/A2 | 配置文件可驱动，源/目的可指定 | 探针可以作为 case 交付，不需要改内部代码 |
| A3 | **注入时刻只能按统计分布**，无逐拍注入 | NOC-01/02/03 的「零负载单包」形态不可实现 → 改为**极低注入率的负载扫描**，用拐点而非绝对值判定 |
| A4 | **地址流只能给基址+步长**，无地址序列、无位翻转 | MEM-03 位翻转扫描不可做 → 退化为 stride 扫描，只能反推「哪些 stride 位改变 bank/channel」，不能逐位反推映射 |
| A5 | **不能旁路 Core**，只能把流量调到极小 | Tier 1 的所有测量都带 Core 噪声 → 「0 拍」判定改用**同输入两次跑的一致性 + 首条事件偏差**，不用绝对周期数 |
| A6 | 确定性、随机路径默认关闭 | 同输入可复现，差分有可比性 |
| A7 | 1192 s/次，无需排队 | 探针必须**批量打包一次跑完**，且用时间窗缩日志 |
| B1/B3 | 默认无逐事务日志；打开 HHA debug 后字段齐全 | canonical 事件源 = HHA debug，不是默认聚合输出 |
| B2 | 拍、整数 | 时间单位就是 cycle，无需换算——比预想简单 |
| B4 | 弹出失败/偏转可观测 | `eject_fail` 可真正填值，不再是恒 0 |
| B6 | **DRAM 命令级 trace 存在** | MEM-04/05/07/10 的首选证据改为 ACT/PRE/RD/WR 时间戳，比 flit 级更直接 |
| B7 | 可按时间窗导出，2.79 GB/次 | 每次探针必须设起止时间，否则日志不可处理 |
| C3 | canonical CSV 400 MB/次 | 差分只能在内部跑；带出的只有 `REPORT.md` |

## Phase 1 · 静态参数

| 编号 | 参数 | 现状 | 验证手段 | 状态 |
| --- | --- | --- | --- | --- |
| 一.1 | L2Buffer 物理 bank 数 8 vs 16 | 外部按 16 实现 | stride 扫描拐点 | OPEN |
| 一.2 | `bank_frequency_ratio=3` 语义 | 外部按 3 拍 busy | 单 bank 背靠背读延迟 | OPEN |
| 一.3 | 单 DMC 带宽 38.4 vs 307.2 GB/s | 外部按 38.4 | 全 miss 峰值带宽 | OPEN |
| 一.4 | HHA 频率 1.8 vs 2.2 GHz | 外部按 1.8 | 内部日志自报 `current time : 1000` 对应 554.6 ns | **MEASURED：1.8 GHz（1.803）** |
| 一.5 | 拓扑规模 60/96 vs 120/188 HA | 内部确认：**120 AI 核 / 188 HA** | 基线锁定 | **CONFIRMED：120/188（12top）** |
| 一.6 | HHA pipe 公式 / COC·3DIO 选路 | 两套公式并存 | 地址位翻转 → 端口映射 | OPEN |
| 一.7 | COC 同 line 跨 sector 写合并 | 外部只做子集合并 | 相邻 sector 写延迟 | OPEN |
| 二.1–二.7 | 分模块参数 | — | 见 `open_questions.md` | OPEN |

### HHA 逐事务日志（`HA_<a>_<b>_<c>_<n>_debug.txt`）已确认的观测点

| 观测点 | 日志里的样子 | 用途 |
| --- | --- | --- |
| 事务入口 | `[TOP RXREQ] port_0, subPort_0, ... task=N, <REQ, ..., size: 0x6, addr: 0x888...` | 请求侧事件 + 地址 + 长度（size 是 log2，十六进制） |
| 响应出口 | `[TOP TXRSP] succ, Port_0, ...` | 响应侧事件（**不带 addr**） |
| TAG/DIR 查找 | `set=0x74, tag=0x8880000000, tag_way=0xffffffff, hit ai TAG=0, hit ai DIR=0, isDmtSucc=1` | **L2 set 索引直接可见** → 可反推 set hash，而不必读代码 |
| 资源需求 | `pqneed / ltabneed / missbufneed / wayneed / datbufneed / mergebufneed` | 与外部队列模型逐项对应 |
| 单事务延迟分解 | `delay=38, frontend=-101, backend=139` | frontend + backend = delay，可做停顿分解 |
| DRAM 命令 | `DDR_INTF SCH[0][0] TX CMD SUCC [READ] [addr=0x10003a00,burst=2,qos=3]` | 命令级时间戳（B6 的实证） |
| 流水内部延迟 | `MATA front end duration=11ns` | 固定拍数标定 |

### 最小闭环已验证（1 核 / 1 次读）

| 事实 | 证据 |
| --- | --- |
| **地址→HA 交织一致** | MoonSim `a=0x8020000000` → `ha_id=90`、`tgtid=604(0x25c)`；ESL 同地址 → `tgtid:0x25c`、`HHA90`。另 `0x8880000000` → 两侧都是 HHA63。一.6 的 DAW 选路首次有实测支持 |
| 请求长度 = 128 B / 64 B 分别对应两类流量 | 128 B 是参数块读，64 B 是 workload 数据读 |
| **配置地址会被翻译** | 部分地址在配置与实发之间不同，差分一律用实发地址 |
| 同一请求到达两次 HA 边界 | 顶层 die 的 HA 面 + 底层 die 的 HHA 各一次，必须按 die 过滤（`--ha-die 0`） |
| 单事务墙钟 111 秒 | 固定开销主导；探针必须一次跑里塞多组地址 |
| HHA 日志没有注入事件 | 端到端延迟不可观测，只能比 HHA 侧时间线与内部延迟分解 |

### canon2（13 行）的构成

| 类别 | 行数 | 说明 |
| --- | --- | --- |
| 参数块读 | 1 | `0x8020000000`，128 B，HHA90 |
| 参数块写 | 10 | 22 个参数槽（`para_type=1`）写入，64 B |
| workload 数据读 | 1 | `0x8880000000`，64 B，HHA63——与外部复刻完全一致 |

- **94 配对**：`0x8008000000`/`0x15400000`/`0x15800000` 各出现在相隔 94 的两个 HHA 上（140−46、135−41、177−83）。参数块在两侧底 die 各写一份（94×2=188）。仓库 `dv200_12top/system.cfg` 本身就是 2 底 die（die0、die7），配置无需改；但这批参数流量必须在差分里排除。
- **HHA 日志的 `INJECT` 不是注入**：canon2 里同一 task 先 `ARRIVE` 后 `INJECT`，那是 HHA 把请求转发出去。HHA 日志的 TX 行不能当作 core 注入事件。
- **逐 flit 日志存在**（`Time, moduleName, flitID, chn, sub, direction, channel/srcid/tgtid, RouteInfo`），弹出失败也是逐事务 → NOC-01/02/03 可行；但**不能按时间窗导出**，只能用小 case 控制体积。

### 一.5 / 一.6 已解决：DAW 配置两侧一致（更正此前误判）

内部给出的配置与 `memory-simulator/data/dv200_12top_daw.cfg` **逐项相同**：

| 项 | 内部 | 外部 |
| --- | --- | --- |
| `ipoly_bit_config_0..7` | 8 行 | **完全相同** |
| `msd_size_msb` | 37 | 37（窗口 37/35/35） |
| `msd_window_base` | `0x8000000000` | `0x8000000000` |
| `mem_die_num` | 2 | 2 |
| `HApartitionNum` | 16 | 16 |
| `dmc_per_hha` | 2 | 2 |
| `localHaBits` / `nWays` | 2 / 47 | `hha_intlv_mode=4`，同 |

实测也一致：同一次内部运行里 `0x8020000000 → HHA90`、`0x8880000000 → HHA63`；
外部模型对这两个地址给出 `ha_id 90` 与 `ha_id 63`。

**此前的「端口号差 29」结论作废**：那个判断把一个样本里的 `tgtid:0x25c`
（对应地址 `0x8020000000`）错记到了 `0x8880000000` 名下，属于跨样本张冠李戴。



| 项 | 内部 ESL | 外部 MoonSim |
| --- | --- | --- |
| 目的 | `0x25c` (604) | `0x23f` (575) —— **同一 HA63，端口号差 29** |
| 源 | `0x280` (640)，die0 | `0x10054`，die1 |
| 途经环 | 12 → 8 → 27 | 0 → 23 |
| 跳数 | 19 | 12 |
| 总跨度 | 52 拍（28.89 ns @1.8G） | 28 拍（15.57 ns） |
| 环内单跳 | 1–4 拍，不均匀 | 1–3 拍 |
| 跨环代价 | 11 拍、8 拍 | 未单独测量 |

结论：两侧的源节点和目的端口都不同，**不是同一笔事务**，上面的数字不能当偏差用。
但它给出两个可直接追的线索：① HA63 的端口号两侧差 29；② 内部自身逐跳就不均匀
（1–4 拍），所以外部出现的逐跳递增不是 bug。


1. ESL 的 `task` 与 MoonSim 的 `txnid` 是两套独立分配器，**永不相同**。跨机差分必须用 `--key addr`（地址 + 通道 + 事件 + 第几次），`--key tx_id` 只用于单侧延迟统计。
2. RSP/DAT 行不带 `addr`，所以地址配对只能覆盖请求侧；响应侧延迟只能在各自日志内用本地事务号算，再比分布。



| 参数 | 证据 | 与外部实现的关系 |
| --- | --- | --- |
| HHA 频率 1.8 GHz | `current time : 1000` ↔ 554.6 ns | 外部已按 1.8 实现 → 一致 |
| Lock table 容量 = 192 | `ltab_0 entry size` 直方图 0..192 | 外部 `p_lock_table_capacity=192` → 一致 |
| Data buffer = 256 | `datbuf_0` 两个子队列直方图均 0..256 | 外部 `p_datbuf_size=256` → 一致 |
| Protocol queue subPq_0 = 88 | `protocolq_0 subPq_0` 直方图 0..88 | 外部 `p_protocol_que_depth=88` → 一致 |
| Protocol queue subPq_1 = 16 | `protocolq_0 subPq_1` 直方图 0..16 | **外部没有这个参数**，需补 |
| 每 HA 的 CHI 端口 = 5 | `ChiPort[0]`..`ChiPort[4]` | 文档与外部按 4 端口实现 → **冲突，待确认** |
| MATA 内存 bank = 4 | `MATA req mem state` 的 `BANK0..BANK3` | 与 L2Buffer 8/16 bank 不是同一层，关系待确认 |



| 探针 | 内容 | 轮次 | 结果 | 负向测试 |
| --- | --- | --- | --- | --- |
| NOC-01 | 零负载跳数扫描 | — | — | 未写 |
| NOC-02 | 包长阶梯 / flit 位宽 | — | — | 未写 |
| NOC-03 | 单流背靠背 / credit 环路 | — | — | 未写 |
| MEM-01 | 指针追逐容量阶梯 | — | — | 未写 |
| MEM-03 | 地址步长与映射扫描 | — | — | 未写 |
| MEM-04 | 同 Bank 行状态三元组 | — | — | 未写 |
| MEM-08 | 并发上限（MSHR / 读队列） | — | — | 未写 |

### 请求子通道选择：已实现并双侧验证

规则：COC 向下游发请求时，按**目的 HA 的分区奇偶**选子通道——偶数 → SNP，奇数 → REQ。
核到 COC 那一段始终是 REQ。

| 地址 | HA | 分区 | 内部观测 | 外部实现 |
| --- | --- | --- | --- | --- |
| `0x8880000000` | 63 | 10 | Snp | `snp` ✓ |
| `0x8020000000` | 90 | 15 | Req | `req` ✓ |

实现位置：`memory-simulator/src/coc/Coc.cpp` 的 `onIssue`，开关
`p_top_use_snp_channel_for_req`（case 私有配置
`noc-simulator/experiments/calibration_min/coc_snp.cfg`）。回归 178/178 通过。

两条被证伪的做法，不要再走：

- 在核侧（BIU）选通道：内部是 COC 发起，核只发 REQ；
- `ioPortId & 1` 或 `cocChannelBit` 地址异或：对两个已知地址给出相同值，复现不了观测。

### 迭代方式变更：内部可直接运行外部复刻

内部机器既能跑内部 ESL，也能构建并运行 MoonSim。因此一轮对账不再需要逐条取样：

| 方向 | 内容 |
| --- | --- |
| 送进去 | 仓库快照、探针 case、`run_both.sh`、两个归一化脚本、差分器与脱敏审计 |
| 内部执行 | 构建 MoonSim → 跑两侧 → 归一化 → 差分 → 写 `REPORT.md` |
| 带出来 | **只有 `REPORT.md`**（原始 trace、canonical CSV、映射表都留在内部） |

操作手册见 `docs/calibration/PAIR_RUNBOOK.md`。这一改动把此前「一轮解一个问号」的
节奏换成「一轮跑完一个 case 的全部可观测项」。

### 首次同机双跑结果（单事务，两个地址）

管道全通：两侧归一化、地址锚定、目标过滤、时间对齐、脱敏导出都生效。

| 用例 | 内部 | 外部 |
| --- | --- | --- |
| A `0x8880000000`（SNP） | 7 跳，1.83 拍/跳，单环 ring 0 | 12 跳，2.10 拍/跳，跨环 7 拍（0→23） |
| B `0x8020000000`（REQ） | 9 跳，2.25 拍/跳，单环 ring 8 | 13 跳，2.64 拍/跳，跨环 7 拍（2→26） |

两条待查：

1. **每跳慢 0.3–0.4 拍**（请求通道）。方向已排除（两个方向差 <0.2）。
2. **DAT/RSP 比自家 REQ 慢约 1 拍**（3.10–3.45 对 2.10–2.64），数据通道疑似多一级缓冲。
3. **路径多一次跨环**：跨环 7 拍，且多 3–5 跳。跨环是 COC 按代价选环的结果，需确认内部那条为何单环。

### 已知偏差（记录在案，暂不追）

| 偏差 | 数值 | 已知边界 |
| --- | --- | --- |
| 请求通道每跳 | 我们 2.10 / 2.64，内部 1.83 / 2.25 | 已排除路由、方向、突发排队、可选机制（l1Swap/l2Swap/cbusy/leafTag/uturn/detour） |
| rsp/dat 每跳 | 比我们自己的 req/snp 慢 0.5–1.2 | 与子通道数为 2 相关，来源未定（itag/etag 或 NI 出入口） |
| 路径长度 | 我们多一次跨环（+7 拍）、多 3–5 跳 | 跨环是 COC 按代价选环的结果，是否合理未定 |

**处理方式**：先按全局参数对待，不针对单个探针调参。等更多探针出来判断它是全局偏移
（一处可调平）还是局部实现差异。若所有路径都表现为同样的固定差，优先按全局调。

## 阻塞项

- **B1**：能力侦察问卷未回填 → Phase 2 的探针形态无法定。
- **B2**：拓扑规模（一.5）未定 → 之后所有探针的数字都可能作废。
- **B3**：ESL 侧能否按拍导出事件未确认 → 若不能，0 拍目标退化为分布级对齐。

---

## Phase 0 (ESL Ring 对齐后) · bl00 外部基线

NoC Ring 已替换对齐内部 `bufferless-ring-noc`（commit `7d7f386`）与 Dec 11 DV200 参数，并完成 Phase 0 外部基础设施与 `AicReqStimulus_bl00.csv` 首轮基线运行：

1. **配置与追踪基础设施**：
   - 恢复 `noc-simulator/data/dv200_12top/{system.cfg,sllc_d2d_12top.cfg,detour.cfg}`（12-top / 2-bot，120 AI Core，96 3DIO + 28 D2D SLLC）。
   - 在移植后的 ESL Ring (`TCsHighWay.cpp` / `DieEngine.cpp`) 接回 `FlitTrace::recordHop()`（`hop.csv`）。
   - 新增默认关闭的 7 阶段边界日志 `CalibTrace`（`calib_events.csv`）、`StimCore` 的 `stimBypassBiu=on|off` 与 `stimIncludeSys=on|off` 选项。
   - 新增零依赖校准与脱敏工具链：`noc-simulator/tools/soc_calib_diff.py`、`cfg_audit.py`、`sanitize_check.py`，接入 `esl_run.sh`（支持 `bl00`）、`scripts/calibration/run_both.sh` 与 `make_bundle.py`。
2. **`bl00`（`AicReqStimulus_bl00.csv`）外部基线实测（`stimBypassBiu=on, stimIncludeSys=off`）**：
   - 规模与守恒：`1,320` 笔 BIU 读请求（跳过 `960` 条 `axiid=0xffffffff`）全部排空，`drained=1`，`inFlightAtEnd=0`，`leakedFlits=0`，`ringHops=34,095`。
   - 模块计数：`cocReadsIn=1320`、`cocReadsOut=180`、`cocCoalesceSucc=1140`、`cocCoalesceFail=799`、`haReadsIn=180`、`haTagHit=169`、`haTagMiss=11`、`haHbmRdReqs=11`、`haHbmRowHit=38`、`dio3dTransactions=540`、`sllcTransactions=261`。
   - 7 阶段延迟均值 / P95 / Max（ns）：`e2e_ns = 549.213 / 1240.8 / 1400.8`、`s1_top_fwd = 9.725`、`s2_coc_fwd = 262.019 (n=947)`、`s3_3dio_fwd = 3.6`、`s4_bot_fwd = 42.722`、`s5_ha_mem = 241.917`、`s6_bot_3dio_coc_ret = 55.263`、`s7_top_ret = 9.235`。
3. **对照敏感度（外部已测量）**：
   - `stimBypassBiu=off`：`e2e_mean = 542.634 ns`（`cocReadsOut=178`，与 `on` 差 `-1.2%`）。
   - `stimIncludeSys=on`：`2,280` 笔全部排空（`e2e_mean = 416.146 ns`，`cocReadsOut=276`，`dio3dFlitsIn_SNP=60`，`haTagHit=258`，`haTagMiss=18`）。

---

## Phase 1 & Phase 2（bl00 全量 SoC 对齐 · Round 1–7 收敛归档）

### Phase 1 · 静态参数对齐（`cfg_audit.py`）

- **状态**：**7/7 模块静态配置已对齐**（证据：`out_calib_bl00/CONFIG_DIFF.md`、`out_calib_bl00/CONFIG_DIFF.json`）。
- **结论**：DAW、COC、3DIO、SLLC、HHA、L2Buffer、HBM 共 7 个模块功能配置差异数为 **0**（仅非功能日志开关 `hbm.STATE_LOG`: MoonSim `0` vs Internal `1`）。

### Phase 2 · Round 1–7 根因修复记录

1. **Top Ring DAT 饥饿/锁死修复** + **CalibTrace 7 阶段观测与全量 `bl00`（1,018,920 笔请求）闭环**。
2. **COC 速率限制与通道分流**：对齐每通道 REQ/SNP 速率限制器、`daw(addr, routeDie).ioPortId & 1` 子通道划分、每 pipe 96 项 `LockTable`。
3. **跨底层 Die 路由重映射与 3DIO 端口选择**：对齐 DAW `remotePairedHaId` 3DIO 重映射及 ESL 精确 `Dio3d::portSelect()`，全量 `92,790/92,790` 地址通道完全一致（0 错配），`dio3dTxBlockedCycles = 0`。
4. **底层 D2D SLLC 拥塞/重排修复**：对齐底层 D2D SLLC `2:3` 加权 V-ring RR、`hasPgPartner` 与 `sameVgroupForDetour`。
5. **Round 7（commit `dd10c30`）：无死锁 Local Proxy HA L2 缓存 + `haProxy=auto`**：
   - 将 Class-1 incoming D2D 请求与 Class-0 本地/proxy 请求队列、锁表及 miss buffer 彻底隔离，消除跨 die 互锁。
   - Proxy HA 读命中直接从本地 L2 返回（零 SLLC 流量）；Proxy 读 miss 经 SLLC 向远端 Home HA 取回后由远端 DMT 直发 COC（`RespSepData` 回 Proxy 填 L2 并 `CompAck`），自阶段 10x 读全数命中本地 L2，底环回程拥塞降低 **98.6%**。

### Phase 2 · Round 7 全量 `bl00`（1,018,920 笔请求）双侧收敛总表

证据：`out_calib_bl00/REPORT_bl00_full.md`、`out_calib_bl00/DIFF_bl00_full.json`、`docs/calibration/output.md`。

| 维度 / 指标 | Round 6 | Round 7 (MoonSim) | 内部 ESL | 误差 (R7 vs ESL) |
| --- | ---: | ---: | ---: | ---: |
| 整例仿真时长 (`simulatedNs`) | `21,662.8 ns` | `15,788.732 ns` | `~15,602–15,800 ns` | `+1.20%` / `-0.07%` |
| 端到端延迟 (`e2e_ns` mean / p50 / p95) | `2,916 / 1,683 / 9,336 ns` | `209.224 / 159.6 / 606.4 ns` | 稳态 `[8–14 us]` `151.3–153.5 ns` | — |
| 底环回程 (`s6a_bot_ret_ns` mean / p95) | `2,710.5 / 9,100.4 ns` | `38.072 / 66.45 ns` | `s6a_local=33.57` / `s6a_remote=132.51` | `-98.6%` 消除拥塞 |
| COC 下发 (`REQ / SNP / total`) | `1,015,826` | `507,775 / 507,614 / 1,015,389` | `507,779 / 507,851 / 1,015,630` | `-0.024%` |
| COC / 3DIO `DAT` Flits | — | `4,056,813` | `4,057,102` | `-0.007%` |
| 3DIO 通道检查 / 总 Flits / 阻塞 | `92,790` / `0` | `92,790/92,790` / `~5,998k` / `0` | `92,790` / `5,998,540` / `0` | 100% / `-0.009%` / 0 |
| HA 总读请求 (`haReadsIn`) | `1,016,541` | `1,060,298` | `1,062,069` | `-0.17%` |
| L2 填行 (`haL2bWrBytes / 256`) | — | `92,480.8` | `92,482.0` (`739,856 / 8`) | `-0.0014%` |
| L2 命中读出 (`haL2bRdBytes / 256`) | — | `921,730.5` | `921,733.6` (`7,373,869 / 8`) | `-0.0003%` |
| HBM 读命令 (`haHbmRdReqs`) | `92,190` | `92,197` | `92,201` (`READ`) | `-0.004%` |
| SLLC `REQ / SNP / DAT` Flits | `245k+ / 245k+ / 1.96M+` | `23,383 / 23,374 / 185,009` | `23,216 / 23,220 / 184,364` | `+0.35%..+0.72%` |
| SLLC 阻塞 / 底环 L2 Swap / 弹出失败 | `249,123 / 3,181 / 1,061,153` | `0 / 0 / 22,014` | `~0` / — / — | 阻塞归零 / `-97.9%` |

### Phase 2 遗留观察项（转入 Phase 3 多 workload 验证后针对性校准）

1. **HBM 页策略（Open-Page vs Close-Page）**：ESL `hbmc` 显示 `Active_cnt = Row_miss = Read_with_AP = 92,185`（Close-Page 带 Auto-Precharge），MoonSim 当前为 Open-Page（`RowMiss+RowConflict=39,643`, `RowHit=697,739`）。
2. **SLLC `RSP` 计数与穿行延迟**：MoonSim `sllcFlitsIn_RSP = 92,866` vs ESL `56,678`；SLLC 穿行周期 MoonSim `19.2 / 24.6` vs ESL `32.7 / 33.9`。
3. **写路径与驱逐/回写压测**：`bl00` 仅含 `1,200` 笔 64B 写，需通过写密集与 clean-evict / dirty-writeback 用例补齐验证。

## Phase 3 · 与内部 ESL 仿真器对齐状态（Round 32 正式封版）

**对齐范围与方法**：DV200 12-top + 2-bottom 完整 SoC 互连与存储子系统（COC、Multi-Ring NoC、3DIO、D2D SLLC、HA/L2/TagDir、HBM3），采用对齐后的 BIU 请求激励通过 `StimCore` 回放（**不含 Core 流水线与派发收尾逻辑**）。已于 **Round 32** 正式封版冻结，未修改任何静态 `*.cfg` 文件。

### Round 32 最终对齐结果

| 用例 | 场景 | MoonSim (ns) | 内部 ESL 参考 (ns) | 偏差 | Drained / InFlight / Leaked | 关键计数对齐 |
| --- | --- | ---: | ---: | ---: | :---: | --- |
| `ll17` | 满载纯读 | 18,644.9 | 19,488.0 | **-4.33%** (-843 ns) | `1 / 0 / 0` | HBM 读 `1,720,359 vs 1,720,363` (0.0002%)；L2 写 `860,362 vs 860,363`；SLLC DAT `1,720,528 vs 1,720,712` (0.01%) |
| `d07` | 满载纯写 | 13,551.6 | 14,224.4 | **-4.73%** (-673 ns) | `1 / 0 / 0` | COC 输入写 `737,880` 精确匹配；`sllcTxBlocked=0`；`dio3dTxBlocked=0` |
| `af01` | 读写混流 | 17,607.4 | 16,800.4 | **+4.80%** (+807 ns) | `1 / 0 / 0` | HBM 读 `423,418 vs 423,420` (0.0005%)；L2 写 `846,925 vs 846,926` (0.0001%)；SLLC DAT `872,825 vs 865,574` (+0.8%) |
| `af01:hbm_q512`（可选 CLI） | 256 B 读队列=64 | 17,204.8 | 16,800.4 | **+2.41%** (+404 ns) | `1 / 0 / 0` | `haHbmAxiStallCycles: 772,684 -> 0`；`E2E Max: 6,256 -> 4,887 ns` |

### 冻结的 SoC 微架构默认栈

- **SLLC**：`txPldPackMode=3`（多 lane 链路每 lane 独立 769-bit SIO flit、无跨周期残余结转、固定优先级：`REQ/SNP` 交错轮询 → `RSP` 轮询 → 152-bit 分段 `DAT` 连续填装且跨周期续传不重复扣 credit；单 lane 维持整包轮询）。
- **COC**：下行 `NCBWrData` 与 `CompAck` 按 `id % subs` 双子通道均匀交替，保留 `ack->addr = d.addr`，默认 `dozeDirectBypass=false`。
- **HA / L2 / TagDir**：proxy 脏淘汰写回直达 HBM，主流水不叠加额外 `5+12` 延迟；每 pipeline 独立 `PQ=88 / Lock=192 / MissBuf=88`，`datBuf=256`，共享 `merge=62`，TagDir 维持 512-set `mode0`。
- **Detour**：PG 缺失侧按通道 `keep:detour` 加权轮询（静态 `detour.cfg` 保持不变）。

### 已知边界与残差说明

- `ll17`（-843 ns）与 `d07`（-673 ns）稳定偏快约 700–800 ns，主要对应内部 ESL 在最后一条请求完成后的 Core / Dispatcher 收尾耗时，而非 SoC 互连偏差。
- `af01` 若需消除 HBM AXI 排队反压（将 256 B 读命令队列从 32 条对齐到 64 条 / 512 burst），可在命令行附加覆盖参数：`hbm.rd_queue_depth=512 hbm.wr_queue_depth=512 hbm.wr_drain_high=384 hbm.wr_drain_low=128`。
- `af01` 的脏回写数量对读写到达时差较敏感（MoonSim 基线 `13,100` vs 内部 ESL `9,157`）；`cocRateLimitStallCycles` 约 `153.9k` 属 `p_rd_txreq_limit=62 B/cyc` 正常工作点。
- 当前内置 `AiCore`（TLM）不在 Phase 3 SoC 封版范围内，将通过 Roadmap 中的 Superscalar / Cycle-Accurate Core 接入持续演进。

详细校准记录见 `docs/calibration/MICROARCH_CALIB_MAP_R27.md`。
