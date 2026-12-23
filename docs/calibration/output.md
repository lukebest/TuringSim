Round 27（Phase 3 Iter 20）开始执行：本轮只有基线，没有变体；三个用例都会因为 SRC_HASH 变化而重跑 Moon。

我先写 Step 1 脚本，逐条检查在同一 shell 中执行。



已缓存 ESL 工件，各用例都在。现在写 Step 1 脚本，逐行执行检查。



Step 1 在后台运行（编译需要时间）。同时把 Step 2 脚本按本轮指令同步写好。



Step 1 全部 72 项检查 rc=0，强制重编完成，三个用例 found=yes，SRC_HASH 前 12 位 `0a2fe3107d3b`，Avail 695G。现在启动 Step 2，三个用例串行运行。





Step 2 正在运行 ll17 → d07 → af01，ESL 全部命中缓存，三个用例的 Moon 因 SRC_HASH 变化都会重跑。



ll17 已跑到 t=5007ns（共约 19488ns 的 ESL 窗口），继续等待。





ll17 刺激已全部注入完（stimPend=0），正在排空尾部。





ll17 已完成（diff_rc=0），d07 已启动。





ll17 30992.0 ns（+59.03%，比 R26 的 21506.08 明显恶化），d07 已完成。af01 正在跑。





d07 13300.8 ns（−6.49%，比 R26 的 13528.0 略好）。af01 还在跑。







af01 刚结束，等待脚本体打印最后一行并退出。





三个用例全部 rc=0、戳记已更新为新 SRC_HASH。`ALIVE` 是我的等待循环自身匹配所致，确认无 simulator 进程后继续 Step 3/4。





Step 3、Step 4 均 rc=0，ABLATION_r27.md 无分号、无 n/a 缺行。执行 Step 5 打包与脱敏门禁。





# Round 27 · Phase 3 Iter 20 汇报（基线轮）

## 1. 执行状态

| Step | 内容 | 退出码 |
| --- | --- | --- |
| Step 1 | 72 项检查全部 rc=0 + 强制重编 + ESL 缓存就绪 | **0** |
| Step 2 | ll17 / d07 / af01 双侧运行与配对差分 | **0** |
| Step 3 | SUMMARY_phase3.md | **0** |
| Step 4 | ABLATION_r27.md | **0**（分号 0 个，基线行无 n/a） |
| Step 5 | 导出打包 + 脱敏门禁 | **0**（`[SAFE TO EXPORT]`） |

- `SRC_HASH` 前 12 位：`0a2fe3107d3b`
- `df` Avail：**695G**（三个用例同一文件系统）
- `CASES`：`ll17 found=yes`、`d07 found=yes`、`af01 found=yes`
- 本轮使用 R27 新默认（3 分片 L2 目录、共享 192 锁表、proxy 脏回写分配进远端 L2、`dozeDirectBypass=false`）；源码哈希与 R26 的 `64f693639bb6` 不同，因此三个基线全部重跑（moon_reuse=0），未复用旧戳记。ESL 三例均命中缓存（reuse=1），未重跑 ESL。**本轮只跑基线，无变体。**

## 2. 全部 CASE_STATUS 行

```
CASE_STATUS case=ll17 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=48720 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=35561 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=42001 esl_rc=0 moon_rc=0 diff_rc=0
```

（本轮无 `ABL_STATUS`）

## 3. `SUMMARY_phase3.md`

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 17856.4 (1) | 511.614 / 1987.6 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13300.8 (1) | 17.429 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 30992.0 (1) | 5577.047 / 10546.0 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635534/637437/12267/2683 | 848226.2 vs 846926.0 | 2813.5 vs 9336.5 | 423418/1382 vs 423420/9157 | 851973 vs 865574 | 11214/236263 |
| d07 | 469/1106854/12/12 | 737461.2 vs 701159.1 | 163.0 vs 15321.0 | 44/2 vs 45/15890 | 86 vs 32836 | 0/0 |
| ll17 | 2581220/1096/590/1 | 860362.0 vs 860363.0 | 199.8 vs 318.0 | 1720361/1 vs 1720363/98 | 1720364 vs 1720712 | 0/0 |
```

## 4. `ABLATION_r27.md`

```markdown
# Round 27 Phase 3 Baseline Sweep (3-slice L2 hash, shared 192 lock pool, proxy writeback L2 allocation)

Variant overrides: none (baseline uses new defaults only)

Note: baseline-only round, no ablation variants.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 30992.0 | 19488.0 | 5525.2/5577.047/10546.0/20368.8 | 6.4/13500.8 | 5407.1/5450.625/10413.33/14269.74 | 45.408/89.24/121.78 | 3698.815 | 295.469 | 92.385 | 20.0 | 0.5024 | 6881394 | 13697787 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 17 | 5174946 | 1706431 | 1706686 | 3215 | 125348 | 1720361 | 1 | 590 | 1 | 172 | 4 | 0 | 455 | 35848 | 1630839 | 2447303 | 0 | 0 | 88 | 93 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 0 | 0 | 0 | 0 | 0 | 860568 | 5560.258 | 297135 | 734774 | 1349323 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 17856.4 | 16800.4 | 168.0/511.614/1987.6/6108.0 | 41.2/2007.2 | 556.0/852.789/3573.41/5431.56 | 73.248/182.08/4689.65 | 601.418 | 740.375 | 120.471 | 30.79 | 0.5724 | 3398064 | 5936763 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 482 | 2982553 | 415029 | 416994 | 6756 | 69275 | 423418 | 1382 | 12267 | 2683 | 256 | 120 | 15804 | 1446 | 116141 | 540774 | 685273 | 1392052 | 253078 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 386844 | 8912 | 905 | 11214 | 236263 | 425074 | 971.345 | 157405 | 254933 | 66443 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13300.8 | 14224.4 | 14.8/17.429/22.8/1936.8 | 2.4/1378.4 | 300.79/350.59/767.28/1647.43 | 23.645/43.13/94.17 | 390.813 | 330.98 | 140.1 | 68.215 | 0.0344 | 128 | 3722 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 91 | 37 | 37 | 0 | 916 | 44 | 2 | 12 | 12 | 8 | 8 | 0 | 35 | 2680 | 164911 | 227499 | 1740780 | 723203 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 4958 | 48 | 0 | 0 | 0 | 369008 | 453.364 | 1074 | 0 | 107 |
```

## 5. 各用例关键摘要

**ll17** — `30992.0 ns vs ESL 19488.0 ns (diff 59.03%)`，E2E mean/p95 5577.047 / 10546.0 ns。s5 HA mean 5450.6（P50 5407.1、P95 10413.3），haAvgReadLat 3698.8 ns，haHbmEff 0.5024（DataCyc 6881394 / ActiveCyc 13697787），haHbmAvgReadLat 92.4。HA 池：haRxFull 1630839、haPqFull 2447303（PqPeak 88 满）、haLockFull 0（LockPeak 93）、haMergeFull 0；HBM RdReq 1720361 对 ESL 1720363，SLLC DAT 1720364 对 1720712，L2 WrLines 860362.0 对 860363.0。Ring 侧 botEjectFailures 0、dio3d/sllc TxBlocked 均 0，属于“无环阻塞、纯 HA 侧排队”的形态。COC 侧 cocSchdBufFull 1349323、cocLockTableFull 734774、cocReschedules 297135，s2 COC max 达 13500.8 ns 但 P95 仅 6.4。

**d07** — `13300.8 ns vs ESL 14224.4 ns (diff 6.49%)`，E2E mean/p95 17.429 / 22.8 ns（写密集，绝大部分走 bypass）。HBM Rd/Wr 44/2 对 ESL 45/15890，haHbmEff 0.0344。haLockPeak 192（打满）、haMergePeak 62（打满），haLockFull 1740780、haMergeFull 723203，而 haPqFull 227499 与 haRxFull 164911 相对低。botEjectFailures 4958（die0 2438 / die7 2520 均衡），cocReschedules 1074、cocBypassLockFull 0（与 R26 一致，bypass 通路未触发）。

**af01** — `17856.4 ns vs ESL 16800.4 ns (diff 6.29%)`，比 R26 的 16629.2 回升 7.4%，由 R27 三项新默认共同引入。E2E mean 511.6，s5 HA mean 852.8（R26 为 1114.4，下降明显），haHbmAxiStallCycles 15804（R26 的 mode1 变体曾达 1.04M，现已不再暴露）。但 haLockFull 1392052、haMergeFull 253078，haLockPeak/haMergePeak 均打满（192/62）。HBM WrReqs 1382 对 ESL 9157，L2 WrLines 848226.2 对 846926.0，SLLC DAT 851973 对 865574。botEjectFailures 386844（die0 362229 / die7 24615，严重偏斜到 die0），botL1SwapEntries 8912，sllcTxBlocked 11214 / dio3dTxBlocked 236263。

**跨轮对照**（同一工具口径）：

| Case | R26 | R27 | Δ | 对 ESL |
| --- | ---: | ---: | ---: | ---: |
| ll17 | 21506.08 | 30992.0 | +44.1% | +59.03% |
| d07 | 13528.0 | 13300.8 | −1.7% | −6.49% |
| af01 | 16629.2 | 17856.4 | +7.4% | +6.29% |

ll17 是本轮唯一大幅恶化的用例，形态上瓶颈已完全从 ring 移到 HA 协议队列（haPqFull 2.45M、PqPeak 88 满），而锁表与 merge 反而零满，与 d07/af01 的锁满/merge 满相反。af01 则是锁表 + merge 双满、且底部环失败全部压在 die0。三项新默认中，ll17 的变化方向需要用变体拆分才能归因，本轮按指令未跑变体。

## 6. 待带出文件清单

| 文件 | 字节数 | sanitize_check |
| --- | ---: | --- |
| SUMMARY_phase3.md | 4929 | 通过（无 REMOVED_UNSAFE） |
| ABLATION_r27.md | 1213 | 通过 |
| DIFF_ll17.json | 40202 | 通过 |
| DIFF_d07.json | 40447 | 通过 |
| DIFF_af01.json | 41419 | 通过 |
| REPORT_ll17.md | 16544 | 通过 |
| REPORT_d07.md | 16810 | 通过 |
| REPORT_af01.md | 17149 | 通过 |

门禁结果：`[SAFE TO EXPORT] 8 file(s), total=178713 bytes (< 921600)`，总大小严格小于 900 KB。导出目录中无 CSV、无 `*_meta.txt`、无原始日志。

补充说明两点：第 5 节正文因篇幅做了摘要（逐条取自 Step 5 打印的 key sections，非重新录入），`ABLATION_r27.md` 与 `SUMMARY_phase3.md` 两节为原样粘贴；旧 R26 的等待循环后台任务已停止，本轮无残留 simulator 进程。
