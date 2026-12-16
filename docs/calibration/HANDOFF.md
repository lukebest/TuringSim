# MoonSim SoC 校准交接文档（Handoff）

> 更新时间：2026-12-16（Round 12 内部实测结果已回传并归档）  
> 当前分支：`align`（HEAD `c81fd8d`，工作区干净；Round 12 代码 = `18de922`，Round 12 实测产物 = `04834c1`）  
> 目标：将 MoonSim 整颗 SoC（DAW/Interleave、COC、3DIO、SLLC D2D、HHA、L2Buffer、HBM/DMC、Ring/Gateway 胶水；AI Core 暂缓）与内部 ESL 仿真器对齐。

---

## 1. 当前总体状态

- **Phase 0（观测契约与双跑工具链）**：**已完成**。已确立 BIU 出口全量激励双跑、canonical 事件差分（`noc-simulator/tools/soc_calib_diff.py`）、静态参数审计（`noc-simulator/tools/cfg_audit.py`）、脱敏检查（`noc-simulator/tools/sanitize_check.py`）与内部批跑脚本（`scripts/calibration/run_microbench.sh`）。
- **Phase 1（静态配置参数审计）**：**已完成**（见 `out_calib_bl00/CONFIG_DIFF.md`）。7 个核心模块（`3dio` / `sllc` / `coc` / `hha` / `l2buffer` / `daw` / `hbm`）在功能参数上与内部配置 **0 差异**（仅 `hbm.STATE_LOG` 0 vs 1）。
- **Phase 2（`bl00` 单用例端到端闭环）**：**已完成**（Iter 1~7，见 `out_calib_bl00/REPORT_bl00_full.md`）。全量 `bl00`（`1,018,920` 激励）实测：
  - 路由校验：`92,790 / 92,790` 一致（0 mismatch）
  - HBM reads：`92,197` vs ESL `92,201`（`-0.004%`）
  - HA reads：`1,060,298` vs ESL `1,062,069`（`-0.17%`）
  - 总时长：`simulatedNs = 15,788.732 ns`，`drained = 1`，`leakedFlits = 0`
- **Phase 3（跨 workload 泛化）**：**进行中——Round 12 内部实测已回传**（`04834c1`）。
  - 当前核心用例集（`CASES` 默认）：`ll17`（HBM 读密集）、`d07`（L2 写密集）、`af01`（混合读写 + miss-alloc + evictions）。
  - 待扩展第二批用例：`af02`、`af03`（miss-alloc + clean-evict）、`e06`（HBM 写密集）、`g01`（混合读写 L2 hit）。
  - **Round 12（`18de922`）内部实测**：`ll17` `22,072.4 ns`（**+12.61%**，R11 为 +28.90%）、`af01` `17,760.4 ns`（**+5.72%**，R11 为 +20.98%）、`d07` `13,563.6 ns`（**−4.64%**）；三者均 `drained=1`、`leakedFlits=0`。
  - 判定：`d07` / `af01` 已进入 ±10% 窗；`ll17` 仍 +12.61%，继续按 §4 分支 B 追（缺口 2,472 ns）。结构性计数偏差（§4 分支 C）不受本轮改动影响，未改善。

---

## 2. 协作红线与双机工作流

### 双机协作闭环
1. **本地 Agent（当前环境 / Claude Code）**：分析 `docs/calibration/output.md` 与 `out_calib_phase3/` → 修改 MoonSim C++ 源码与单测 → 本地编译、跑回归与合成 A/B 复现 → 同步更新 `docs/calibration/prompt.md`（尤其是 Step 1 的代码特征 `grep` 哨兵）。
2. **用户同步**：将更新后的仓库同步到内部机器。
3. **内部弱 Agent**：严格按 `docs/calibration/prompt.md` 执行 Step 1~4（复用缓存或运行 ESL → 运行 MoonSim → 运行 `soc_calib_diff.py` → 运行 `sanitize_check.py`），并将脱敏后的 `docs/calibration/output.md` 与 `out_calib_phase3/` 回传外部。

### 绝对红线
1. **严禁**要求内部 Agent 读取、复制、总结、引用或外传任何内部 ESL 源码，或将原始日志、绝对路径、用户名、主机名、内部目录树写入导出物。
2. **所有**准备从内部带出的文件必须通过 `python3 noc-simulator/tools/sanitize_check.py`（看到 `[SAFE TO EXPORT]`），且导出包总大小严格 `< 900 KB`。
3. **严禁**修改任何内部 ESL 源码，也不要随意修改已对齐的 `*_12top_*.cfg` 静态配置文件（`cfg_audit.py` 需保持 0 功能差异）。

---

## 3. Phase 3 逐轮指标演进（R9 / R10 / R11 内部实测 + R12 本地验证）

> 数据来源：R9 (`9a2049a`)、R10 (`db03a81`)、R11 (`out_calib_phase3/SUMMARY_phase3.md` & `REPORT_*.md`)。

### 3.1 端到端时长演进对比（MoonSim `simulatedNs` vs ESL `exit_cycle @ 2.5 GHz`）

| 用例 | 激励规模 (Rd / Wr / Sys) | ESL 参考时长 | R9 (`9a2049a`) | R10 (`db03a81`) | R11 (`2276633`) | R12 (`18de922`) |
| --- | --- | --- | --- | --- | --- | --- |
| `af01` | 850,941 (426,861 / 424,080 / 1,701) | `16,800.0 ns` (42,000 cyc) | `60,000.0 ns` (`drained=0`, RBRG L1Swap 死锁) | `17,506.216 ns (+4.20%)` (`slotAvailable` + `ap=1`) | `20,325.2 ns (+20.98%)` (`stalledEmpty` 过严回退) | **`17,760.4 ns (+5.72%)`** (`drained=1`) |
| `d07` | 741,244 (3,364 / 737,880 / 1,564) | `14,224.0 ns` (35,560 cyc) | `13,545.828 ns (-4.77%)` (`drained=1`) | `13,504.4 ns (-5.06%)` (`drained=1`) | `13,527.2 ns (-4.90%)` (`drained=1`) | **`13,563.6 ns (-4.64%)`** (`drained=1`) |
| `ll17` | 1,725,640 (1,724,920 / 720 / 2,800) | `19,600.0 ns` (49,000 cyc) | `22,747.2 ns (+16.06%)` (`ap=0`, `drained=1`) | `26,268.4 ns (+34.02%)` (`ap=1`, `drained=1`) | `25,264.084 ns (+28.90%)` (`drained=1`) | **`22,072.4 ns (+12.61%)`** (`drained=1`) |

### 3.2 模块计数对照（R12 `out_calib_phase3/SUMMARY_phase3.md`）

| 用例 | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC / 3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| `af01` | 635,528 / 642,189 / 56,316 / 12,131 | 846,925.2 vs 846,926.0 | 12,250.5 vs 9,336.5 | 423,418 / 12,131 vs 423,420 / 9,157 | 870,957 vs 865,630 | 37,616 / 278,019 |
| `d07` | 469 / 1,117,934 / 22,075 / 22,070 | 737,451.2 vs 700,904.0 | 22,218.0 vs 15,325.9 | 44 / 22,070 vs 45 / 15,890 | 44,400 vs 32,820 | 0 / 0 |
| `ll17` | 2,581,079 / 1,143 / 59,226 / 90 | 860,362.0 vs 860,362.2 | 230.2 vs 316.2 | 1,720,360 / 90 vs 1,720,363 / 98 | 1,720,512 vs 1,720,552 | 2,062 / 0 |

### 3.3 Round 12（`18de922`）做了什么 & 本地合成验证结果
R10/R11 中，`ll17` 慢 `+28.9% ~ +34.0%` 的主因定位为：Bottom Die 缺失 D2D SLLC 2×2 NIXbar，PG 环一侧 D2D NI 被整体禁用、非 PG 孪生环出向流量未跨双 SLLC 链路 50/50 均分，导致大量顺时针流量集中在单条 PG SLLC 链路/环上并引发 `EjectFailures`/`L1Swap` 拥塞雪崩；同时 R11 引入的 `stalledEmpty` 门控导致 `af01` 从 `+4.20%` 回退至 `+20.98%`。

Round 12（`18de922`）改动清单：
1. **Bottom Die D2D SLLC 2×2 NIXbar**（`noc-simulator/src/graphs/ring/MultiRingFabric.cpp`、`Bridge.{h,cpp}`、`LinkGateway.{h,cpp}`）：
   - 按 `portIdGroup` 接线，保持 PG 环左侧 NI（die0 `0x00/0x08/0x10/0x18`、die7 `0x04/0x0c/0x14/0x1c`）使能并与同组兄弟端口共享同一 `LinkGateway`。
   - 非 PG 孪生环出向经 `Bridge::xbarGateways_` 与 `xbarRr_` 在两条 SLLC 间 50/50 均衡（带非阻塞回退）；`LinkGateway::commit` 入向选最小代价成员并支持非阻塞回退。
2. **PG V-ring 有效 SLLC 链路计数与 V-detour 组覆盖**（`noc-simulator/include/graphs/ring/DieEngine.h`、`DieEngine.cpp`）：
   - 新增 `pgSllcPorts_` 使 `hasPgPartner` 覆盖同一 PG `portIdGroup` 的双端口。
   - 修复 `DieEngine::localTarget` 中的 `RingRep::weight` 为按 V-ring 可达的**互不相同有效 `DieLink` 数量**计数（PG 环为 1，孪生环为 2），复合权重公式保持 `2:3`（40%/60%），防止双 NI 叠压单条 PG SLLC 链路造成 `RSP` `L1Swap` 绕环。
3. **回退 `stalledEmpty` 门控**（`noc-simulator/include/graphs/ring/esl/TNetworkInterfaceBase.{h,cpp}`）：恢复 R10 `slotAvailable` 破锁条件。
4. **单测与校准提示词**（`noc-simulator/tests/fabric/test_mechanisms.cpp`、`docs/calibration/prompt.md`）：更新 `mech_vdetour_pg_partner`（8.0 / 17.0 / 0.0），新增 `d2d_nixbar_balances_pg_and_twin_rings`（40 / 30 / 30），同步更新 `prompt.md` 到 Round 12。

本地合成 `ll17`-rate（110,000 笔 128B 读，vs R11）A/B 验证结果：
- `simulatedNs`：`1918.756` → **`1724.8 ns`**（`-10.1%`），`drained=1`、`leakedFlits=0`、`averageCoreReadLatencyNs`：`356.89` → `352.29 ns`
- `die0/die7 EjectFailures`：`544 / 435` → **`0 / 1`**；`die0/die7 L1SwapEntries`：`54 / 46` → **`1 / 1`**
- `d7 r19 cs=0 CW DAT validBusy`：`3244` → **`2476` cycles**（`-23.7%`），相对 `d7 r18 cs=0 CW` 的不均衡度从 `7.26x` 降至 `2.07x`
- 所有 PG 与孪生 SLLC 链路 `DAT`/`RSP` flits 均 `<= 2346`

### 3.4 Round 12 内部实测结果（vs R11）

| 用例 | R11 | R12 | 相对改善 | ESL |
| --- | ---: | ---: | ---: | ---: |
| `ll17` | 25,264.084 ns (+28.90%) | **22,072.4 ns (+12.61%)** | −12.63% | 19,600.0 ns |
| `af01` | 20,325.2 ns (+20.98%) | **17,760.4 ns (+5.72%)** | −12.62% | 16,800.0 ns |
| `d07` | 13,527.2 ns (−4.90%) | **13,563.6 ns (−4.64%)** | +0.27%（噪声） | 14,224.0 ns |

`ll17` 的 R11→R12 细项（同一份报告口径）：
- **3DIO 反压清零**：`dio3dTxBlockedCycles` `51,496 → 0`；`Blk (SLLC/3DIO)` `143,244/51,496 → 2,062/0`；`sllcTxBlockedCycles` `51,496 → 2,062`。
- **但 Bottom Die 环仍重度拥塞**：`die0/die7_EjectFailures = 662,600 / 712,739`、`botL1SwapEntries = 27,198`、`botDetourFlits = 283,210`、`botHighwayValidUtilAvg = 0.1726`。而 R12 本地 110k 合成 A/B 的是 `0/1`、`L1Swap 1/1` —— **合成长度不足，未进入稳态，给出的是假阴性**（见 §6 第 7 条）。
- **工作量计数与 ESL 几乎逐项相等**：`dio3d DAT` 3,442,071 vs 3,441,103、`sllc DAT` 1,720,512 vs 1,720,552、`l2 Total_Rx_ha_dat` 6,882,898（完全相同）、`hbmc Total_Gbuf_read` 1,720,360 vs 1,720,363。⇒ `ll17` 的 +12.61% 是**同等工作量多花周期**，属调度/带宽效率问题，不是多做功。
- **延迟结构**：`s5_ha_mem` 均值 1,180.954 ns / P95 2,100.57，但 `haHbmAvgReadLatencyNs` 仅 108.622 ns ⇒ HA 侧排队是主项；回流侧 `s6a_bot_ret` P95 3,001.6 ns / `s6a_remote` P95 3,072.65 ns。
- **HA 入向队列**：`haRxFull = 1,562,678`、`haPqFull = 1,263,225`（`haLockFull = 0`、`haMergeFull = 0`）。
- **COC 侧**：`cocCoalesceSucc 4,033`（ESL `coalesce_succ 7,592`）、`cocLockTableFull 833,991`、`cocSchdBufFull 919,367`、`cocBypassLockFull 579,335`、`cocBypassSchdFull 692,866`、`cocReschedules 298,307`（ESL `rsc_cnfl_bypass = 1,441,764`）。

---

## 4. 当前执行计划（Round 12 结果已到，方向已确认）

### 4.0 判定结果
- **分支 A（收敛）**：`d07`（−4.64%）、`af01`（+5.72%）已进入 ±10% 窗 ⇒ **满足**。
- **分支 B（`ll17` 仍 > +10%）**：`ll17` +12.61%，缺口 2,472 ns ⇒ **继续追**。
- **分支 C（结构性计数偏差）**：本轮未变 ⇒ 独立根因，另行处理，不能被 `d07`/`af01` 的总时长接近所掩盖。

### 4.1 `ll17` 排查优先级（已确认顺序）
1. **Bottom Die 环拥塞**：`EjectFailures = 1,375,339`（die0 662,600 / die7 712,739）、`botL1SwapEntries = 27,198`、`botDetourFlits = 283,210`、`botHighwayValidUtilAvg = 0.1726`。
   - 失败判据有两处（`TCsHighWay.cpp`）：目标 NI 输出缓冲满（`tgtNI->m_outputStallCycle++`）与 swap 期间禁止直发；两者都累加进 `m_outputFailCntList`，需先分离"NI 输出满"与"swap 阻塞"的贡献比例。
2. **HA 入向队列**：`haRxFull = 1,562,678`、`haPqFull = 1,263,225`；`haAvgReadLatencyNs = 850.386` 而 `haHbmAvgReadLatencyNs = 108.622` ⇒ 约 740 ns 花在 HA 入向/调度，不在 HBM。
   - HA 流水远未饱和：186 个 HA（188 减去 `haExclude=0x254,0x255`）× `p_pipelineCnt=2`，每 bottom cycle 容量 ≈ 372 ops，实测 `haReadsIn 2,581,079 / 39,730 bottom cycles ≈ 65 ops`（约 17.5%）。所以瓶颈是**共享下游**（L2Buf / DMC / HBM 带宽）或**入口 burst**，不是 HA 流水本身。
   - 交叉证据：`Top 10 Slowest HAs` 全部在 die7、HA id 135~164，`s6a max ≈ 12.5 µs`，而各自 count（约 9,100）与全 die 均匀分布一致 ⇒ 是**少数路径极慢**，不是某些 HA 过载。
3. **COC bypass / coalesce**：ESL `rsc_cnfl_bypass = 1,441,764`、`coalesce_succ = 7,592` vs Moon `cocCoalesceSucc = 4,033`、`cocLockTableFull = 833,991`、`cocBypassLockFull = 579,335`、`cocBypassSchdFull = 692,866`。核对 `memory-simulator/src/coc/` 的 bypass 条件是否比 ESL 更严（Moon 倾向"表满即阻塞"，ESL 倾向"资源冲突即旁路"）。

### 4.2 本地复现基线（新增，替代 R12 的 110k 短合成）
- `ll17` 的 workload 规格（`core-simulator/data/workloads/microbench/ll17.cfg`）已解出精确地址公式（`Pipeline.cpp` 的 `nz_v2` 分支）：
  `addr = 0x90c0000000 + bid*1792 + tile*128 + burst*262144`，每块 14 tile × 1024 burst，120 块 = **1,720,320 笔 128B 读**，地址落在 `[0x90c0000000, 0x90cfff4780)`（256 MB 窗）。
- 120 个回放端点 = 12 个 top die × ring 0 的 10 个 core（`cs ∈ {0,2,4,6,8,11,13,15,17,19}`），与 microbench `cores=120` 吻合；该集合可从 `docs/calibration/AicReqStimulus_bl00.csv` 的合法端点中直接提取。
- 复现配置与内部校准口径一致：`cores=0`、`stimBypassBiu=on`、`haProxy=auto`、`hbm.close_page_ap=1`、`trace=off calibTrace=on`。
- **验收标准**：本地全量跑出的 `haReadsIn`、`sllcFlitsIn_DAT`、`dio3dFlitsIn_DAT`、`botEjectFailures` 必须与内部 R12 报告同量级同比例，否则该复现不能用于 A/B 判定（R12 就是在这里翻的车，见 §6 第 7 条）。

### 4.3 分支 C（结构计数，独立于时长）
- `d07`：`HBM Wr 22,070` vs `15,890`（+38.9%）、`L2 RdLines 22,218` vs `15,326`（+45.0%）、`SLLC DAT 44,400` vs `32,820`（+35.3%）。
- `af01`：`HBM Wr 12,131` vs `9,157`（+32.5%）、`L2 RdLines 12,250.5` vs `9,336.5`（+31.2%）。
- **新线索**：把脏写回率按"每 L2 写行"归一后，`af01` = 1.432% vs 1.081%（**1.325×**），`d07` = 2.993% vs 2.269%（**1.319×**）。两个 profile 完全不同的用例给出几乎相同的 ~1.32×，指向**单一的系统性替换/写分配差异**，而非 workload 噪声。重点核查 `HomeAgent.cpp` 与 `TagDir`（`p_dir_global_set_en`）在跨 die 写上的重复分配 / 重复回写。

### 4.4 后续
- 若 `ll17` 收敛至 ±10%，把 `CASES` 默认改为 `af02 af03 e06 g01` 并更新 `prompt.md` 哨兵，进入第二批泛化。

---

## 5. 关键文件索引与回归基准

### 核心源码与工具路径
- **Ring / NIXbar / D2D 胶水**：
  - `noc-simulator/src/graphs/ring/MultiRingFabric.cpp`
  - `noc-simulator/include/graphs/ring/DieEngine.h` / `noc-simulator/src/graphs/ring/DieEngine.cpp`
  - `noc-simulator/include/graphs/ring/Bridge.h` / `noc-simulator/src/graphs/ring/Bridge.cpp`
  - `noc-simulator/include/graphs/ring/LinkGateway.h` / `noc-simulator/src/graphs/ring/LinkGateway.cpp`
  - `noc-simulator/include/graphs/ring/esl/TNetworkInterfaceBase.h` / `noc-simulator/src/graphs/ring/esl/TNetworkInterfaceBase.cpp`
- **Memory 子系统 & CoreProtocol**：
  - `noc-simulator/src/protocols/CoreProtocol.cpp`
  - `memory-simulator/src/homeagent/HomeAgent.cpp`（`HaConfig.cpp`）
  - `memory-simulator/src/coc/`（`CocConfig.cpp`、`CoalesceBuffer` 等）
  - `memory-simulator/src/l2buffer/`
  - `memory-simulator/src/hbm/`（`HbmConfig.cpp`）
  - `memory-simulator/src/daw/`
- **校准脚本、配置与单测**：
  - 内部执行提示词：`docs/calibration/prompt.md`
  - 内部执行脚本：`scripts/calibration/run_microbench.sh`
  - 差分与审计工具：`noc-simulator/tools/soc_calib_diff.py`、`cfg_audit.py`、`sanitize_check.py`
  - 单测：`noc-simulator/tests/fabric/test_mechanisms.cpp`、`noc-simulator/tools/tests/test_calibration.py`
  - 实验参考配置：`noc-simulator/experiments/calibration_stim_bl00/config.txt`

### 本地构建与标准验证命令（`18de922` 实测基线）
- **构建**：`cmake --build noc-simulator/build -j`（退出码 `0`）
- **C++ 单测**：`./noc-simulator/build/fabric_tests` → **`184/187 passed`**
  - 唯一失败的 3 项为既有缺失文件所致（`noc-simulator/data/dv200_2bot/system.cfg` 不存在）：`dv200_2bot_cross_die_fabric_smoke`、`dv200_2bot_core_protocol_smoke`、`dv200_2bot_topology_and_routing`，属于预期既有失败，**不要去修**。
  - 必过关键用例：`mech_vdetour_pg_partner`、`d2d_nixbar_balances_pg_and_twin_rings`、`ha_rbrg_l1swap_no_empty_highway_deadlock`、`ha_and_coc_rsp_subchannel_balanced`、`hbm_close_page_auto_precharge`。
- **Python 单测**：`python3 -m unittest discover -s noc-simulator/tools/tests -v` → **`Ran 59 tests`（54 通过，5 跳过）**（跳过原因为本地无内部原始 log 样本）。
- **`bl00` 冒烟**（注意需在实验目录执行，因为 `config.txt` 使用相对路径）：
  ```bash
  mkdir -p /tmp/diag_bl00_smoke && \
  (cd noc-simulator/experiments/calibration_stim_bl00 && ../../build/simulator --config config.txt --data ../../data --results-dir /tmp/diag_bl00_smoke)
  ```
  预期（`18de922` 实测）：`drained=1`、`leakedFlits=0`、`readsCompleted=1320`、`simulatedNs=4118.8`。

---

## 6. 已踩过的坑（务必避免重复踩雷）

1. **PG V-ring 权重必须按“互不相同有效 `DieLink` 数量”计算**：启用 PG 环双 NI 共享同一 SLLC `LinkGateway` 后，若按 `Bridge *` 数量计权会把 `2:3` 变成 `1:1`，瞬间过载单条 PG SLLC 链路（`RSP > 2740` flits），诱发 `L1Swap` 绕环使 `EjectFailures` 暴涨 16 倍（已于 R12 v2 修复）。
2. **不要用过严的 `stalledEmpty` 门控限制 RBRG L1Swap 出环注入**：会导致 `af01` 从 `+4.20%` 回退至 `+20.98%`，保持 `slotAvailable` 即可。
3. **`hbm.close_page_ap=1` 是 `af01` / 混合读写对齐的关键配置**：已在 `config.txt` 与 `prompt.md` 对齐（R10 使 `af01` 改善至 `+4.20%`），排查 `ll17` 时不要盲目全局关闭 `ap=1`。
4. **每次修改 C++ 源码后，必须同步检查并更新 `docs/calibration/prompt.md`**：Step 1 中有一组 `grep -q` 哨兵用来校验内部机器代码是否真的同步到了最新轮次；若不更新轮次号或哨兵，容易误用旧版或混淆结果。
5. **内部工作流默认复用 `$OUT_DIR/esl_AicReqStimulus_<case>.csv` 与轻量日志**：只有修改/新增测试用例集（如切到 `af02 af03 e06 g01`）时才需要内部重跑 ESL；调优 MoonSim 只需让内部重跑 MoonSim + `soc_calib_diff.py` 即可，节省大量时间。
6. **提交/收尾前记得清理 `/tmp/diag_*` 临时诊断目录**，避免残留大文件。
7. **合成 A/B 的规模必须接近真实用例，否则会给假阴性**：R12 用 110,000 笔（≈1,724 ns）合成验证 `ll17`，测到 `EjectFailures 0/1`、`L1Swap 1/1`，但全量 1,725,640 笔的实际结果是 `EjectFailures 1,375,339`、`L1Swap 27,198`。短跑根本没进入稳态拥塞区间。**任何基于合成的 A/B 结论，先核对 `haReadsIn` / `sllcFlitsIn_DAT` / `botEjectFailures` 是否与内部报告同量级**（见 §4.2 验收标准）。
8. **不要用总时长掩盖计数偏差**：`d07` 时长 −4.64% 看似达标，但 `dio3dTxBlockedCycles = 0`、`sllcTxBlockedCycles = 0`，说明它根本没有反压，时长接近只是输入节奏决定；其 `HBM Wr` / `L2 RdLines` 仍偏 +39% / +45%。判定收敛要同时看时长与计数。
