# MoonSim SoC 校准交接文档（Handoff）

> 更新时间：2026-12-15  
> 当前分支：`align`（最新提交 `18de922 round 12 update`，工作区干净）  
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
- **Phase 3（跨 workload 泛化）**：**进行中——当前处于 Round 12 同步等待内部实测结果阶段**。
  - 当前核心用例集（`CASES` 默认）：`ll17`（HBM 读密集）、`d07`（L2 写密集）、`af01`（混合读写 + miss-alloc + evictions）。
  - 待扩展第二批用例：`af02`、`af03`（miss-alloc + clean-evict）、`e06`（HBM 写密集）、`g01`（混合读写 L2 hit）。
  - **Round 12（commit `18de922`）已在本地完成修改、编译、C++/Python 测试及合成 A/B 验证，并已更新 `docs/calibration/prompt.md`；尚未使用内部机器跑出 Round 12 的 `docs/calibration/output.md` 与 `out_calib_phase3/`**（当前仓库中的 `out_calib_phase3/` 与 `docs/calibration/output.md` 仍为 Round 11 的产物）。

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
| `af01` | 850,941 (426,861 / 424,080 / 1,701) | `16,800.0 ns` (42,000 cyc) | `60,000.0 ns` (`drained=0`, RBRG L1Swap 死锁) | **`17,506.216 ns (+4.20%)`** (`drained=1`, `slotAvailable` + `ap=1`) | `20,325.2 ns (+20.98%)` (`drained=1`, `stalledEmpty` 过严回退) | 待内部实测 |
| `d07` | 741,244 (3,364 / 737,880 / 1,564) | `14,224.0 ns` (35,560 cyc) | `13,545.828 ns (-4.77%)` (`drained=1`) | `13,504.4 ns (-5.06%)` (`drained=1`) | **`13,527.2 ns (-4.90%)`** (`drained=1`) | 待内部实测 |
| `ll17` | 1,725,640 (1,724,920 / 720 / 2,800) | `19,600.0 ns` (49,000 cyc) | `22,747.2 ns (+16.06%)` (`ap=0`, `drained=1`) | `26,268.4 ns (+34.02%)` (`ap=1`, `drained=1`) | `25,264.084 ns (+28.90%)` (`drained=1`) | 待内部实测 |

### 3.2 模块计数对照（R11 `out_calib_phase3/SUMMARY_phase3.md`）

| 用例 | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC / 3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| `af01` | 635,523 / 642,083 / 56,317 / 11,964 | 846,925.5 vs 846,926.0 | 12,081.8 vs 9,336.5 | 423,420 / 11,964 vs 423,420 / 9,157 | 870,533 vs 865,630 | 67,658 / 317,896 |
| `d07` | 469 / 1,117,940 / 22,075 / 22,070 | 737,451.2 vs 700,904.0 | 22,218.0 vs 15,325.9 | 44 / 22,070 vs 45 / 15,890 | 44,424 vs 32,820 | 0 / 0 |
| `ll17` | 2,581,069 / 1,145 / 59,228 / 92 | 860,362.0 vs 860,362.2 | 229.8 vs 316.2 | 1,720,360 / 92 vs 1,720,363 / 98 | 1,720,520 vs 1,720,552 | 143,244 / 51,496 |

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

---

## 4. 下一步执行计划与决策树（收到 Round 12 内部结果后）

### 第 0 步：等待并读取 Round 12 内部实测结果
- 用户会在内部机器同步 `18de922`，按 `docs/calibration/prompt.md` 执行并带回最新的 `docs/calibration/output.md` 与 `out_calib_phase3/`（包含 `SUMMARY_phase3.md`、`REPORT_{ll17,d07,af01}.md`、`DIFF_{ll17,d07,af01}.json`）。

### 分支 A：若 `ll17`、`af01`、`d07` 时长均收敛至可接受区间（如 ±5%~10% 内）
- 扩展到第二批内部微基准用例：`af02`、`af03`、`e06`、`g01`。
- 更新 `docs/calibration/prompt.md`（例如修改 `CASES` 默认值，注意 `< 900 KB` 导出体积上限，可分两批或调节 report 上限）交由内部运行，完成 Phase 3 全家族泛化校准。

### 分支 B：若 `ll17` 仍显著慢于 ESL `19,600 ns`（例如仍 > +10%）
重点排查以下 3 个方向（结合新版 `REPORT_ll17.md` 与 `DIFF_ll17.json`）：
1. **3DIO / COC bypass 与调度反压**：R11 中 ESL `coc` 显示 `rsc_cnfl_bypass=1,441,764`、`coalesce_succ=7,592` vs MoonSim `4,043`，且 MoonSim `cocSchdBufFull=957,151`、`cocLockTableFull=822,086`、`dio3dTxBlockedCycles=51,496`。核对 `memory-simulator/src/coc/` 与 3DIO/IOC 配额、bypass 条件及反压传播。
2. **Bottom Die 剩余热点与 SLLC/L2/HA 停顿**：对比 Round 12 报告中 `Blk (SLLC/3DIO)`、`die*_EjectFailures`、`Top 10 Slowest HA` 与 `sllc` / `hbmc` 尾统计。
3. **HBM Close-Page AP / 行命中与反压**：核对 `memory-simulator/src/hbm/`（注意 `hbm.close_page_ap=1` 对 `ll17` vs `af01` 的不同表现，对比 `hbmc` 的 `Row_hit`/`Row_miss`/`Total_bp`/`Bank_slot_Backpress_Level`）。

### 分支 C：解决 `d07` / `af01` 的结构性计数偏差（即使总时长接近也建议核查）
- `d07` 中 MoonSim `HBM Wr = 22,070` vs ESL `15,890`（`+38.9%`），`L2 RdLines = 22,218` vs `15,326`（`+45.0%`），`SLLC DAT = 44,424` vs `32,820`（`+35.4%`）。
- `af01` 中 MoonSim `HBM Wr = 11,964` vs ESL `9,157`（`+30.7%`），`L2 RdLines = 12,082` vs `9,337`（`+29.4%`）。
- 重点核查 `memory-simulator/src/homeagent/HomeAgent.cpp` 与 `TagDir` 的写分配/替换/脏写回策略，以及 proxy HA 与 home HA 跨 die 写回路径差异。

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
