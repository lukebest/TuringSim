两行 ABL_STATUS 都是 rc=0。可以看到：sharedpools 使 ll17 退化到 31032.4（+31.6%），pipe0 对 af01 几乎无影响（17468.4 vs 17424.0）。继续执行 Step 5 和 Step 6。





# Round 28 · Phase 3 Iter 21 执行汇报

## 一、执行状态

| 项目 | 结果 |
| --- | --- |
| Step 1 检查与强制重编 | exit 0（76/76 项 rc=0） |
| Step 2 三用例基线 | exit 0（3 条 CASE_STATUS 全部 moon_rc=0 diff_rc=0） |
| Step 3 SUMMARY_phase3.md | exit 0（`[OK] summary written`） |
| Step 4 变体（前台串行） | exit 0（2 条 ABL_STATUS 全部 moon_rc=0 diff_rc=0） |
| Step 5 ABLATION_r28.md | exit 0 |
| Step 6 导出与脱敏门禁 | exit 0（`[SAFE TO EXPORT]`） |
| `SRC_HASH`（前 12 位） | `228a262d0ed7` |
| `df` Avail | 695G（/dev/sdd 28% 使用） |
| ESL 缓存 found | ll17=yes，d07=yes，af01=yes（三例均复用缓存，未重跑 ESL） |
| 残留进程 | 无（moon / soc_calib 均已退出） |

## 二、CASE_STATUS / ABL_STATUS（原文）

```
CASE_STATUS case=ll17 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=48720 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=35561 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=42001 esl_rc=0 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=sharedpools moon_rc=0 diff_rc=0 reused=0
ABL_STATUS case=af01 variant=pipe0 moon_rc=0 diff_rc=0 reused=0
```

## 三、SUMMARY_phase3.md（全文）

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 17424.0 (1) | 364.056 / 1569.2 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 14002.8 (1) | 17.424 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 23642.0 (1) | 1866.139 / 6972.8 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635531/642980/61788/13753 | 853760.8 vs 846926.0 | 13862.8 vs 9336.5 | 423418/6909 vs 423420/9157 | 874111 vs 865574 | 35951/241838 |
| d07 | 469/1119637/25655/25647 | 750242.8 vs 701159.1 | 25793.5 vs 15321.0 | 44/12854 vs 45/15890 | 51212 vs 32836 | 0/0 |
| ll17 | 2581041/1146/59281/107 | 860402.0 vs 860363.0 | 234.8 vs 318.0 | 1720360/57 vs 1720363/98 | 1720524 vs 1720712 | 112008/0 |
```

## 四、ABLATION_r28.md（全文）

```markdown
# Round 28 Phase 3 Config Sweep (512-set directory, per-pipe pools, proxy writeback L2 allocation)

Variant overrides: `sharedpools`=ha.p_ha_shared_pools=1, `pipe0`=ha.p_pipelineDepth=0 ha.p_pipeline2_delay=0

Note: baseline uses new per-pipe defaults and d07 baseline has no variant.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 23642.0 | 19488.0 | 1125.2/1866.139/6972.8/14878.4 | 10.4/10956.4 | 823.43/853.037/1516.21/3205.9 | 940.379/5766.9/11288.14 | 630.934 | 197.855 | 110.378 | 20.0 | 0.8495 | 6881708 | 8101084 |
| sharedpools | 31032.4 | 19488.0 | 5525.2/5577.397/10548.0/20358.8 | 6.4/13464.0 | 5407.1/5450.987/10414.99/14265.29 | 45.409/89.22/121.78 | 3699.06 | 283.423 | 92.396 | 20.0 | 0.5022 | 6881718 | 13701926 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 466 | 5197527 | 1683715 | 1686441 | 9807 | 85420 | 1720360 | 57 | 59281 | 107 | 252 | 12 | 0 | 1196 | 95416 | 1514572 | 1236771 | 0 | 0 | 88 | 91 | 5 |
| sharedpools | 29 | 5175205 | 1706484 | 1706770 | 3205 | 125362 | 1720361 | 58 | 59250 | 109 | 172 | 12 | 0 | 455 | 35286 | 1630843 | 2447526 | 0 | 0 | 88 | 93 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 1674557 | 44867 | 3863 | 112008 | 0 | 860618 | 1848.458 | 280246 | 782467 | 940338 |
| sharedpools | 1/0/0 | 0 | 0 | 0 | 0 | 0 | 860619 | 5560.609 | 296998 | 733105 | 1350447 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 17424.0 | 16800.4 | 164.8/364.056/1569.2/8891.6 | 44.8/989.2 | 289.12/661.041/2830.04/5096.85 | 99.165/454.99/8393.46 | 380.958 | 722.015 | 157.29 | 33.013 | 0.5872 | 3442188 | 5862397 |
| pipe0 | 17468.408 | 16800.4 | 156.0/323.356/1132.8/7471.6 | 45.6/1044.4 | 283.0/587.513/2376.34/5997.01 | 94.557/412.06/6990.76 | 330.533 | 676.841 | 161.854 | 34.63 | 0.6008 | 3442122 | 5729358 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2118 | 3026776 | 413294 | 419504 | 10195 | 70317 | 423418 | 6909 | 61788 | 13753 | 256 | 204 | 683447 | 2855 | 225747 | 138367 | 145 | 1274075 | 290529 | 88 | 192 | 62 |
| pipe0 | 1765 | 3027400 | 412957 | 418679 | 9919 | 69136 | 423417 | 6901 | 61813 | 13780 | 256 | 175 | 770864 | 2889 | 232731 | 115288 | 143 | 1094835 | 324822 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 471569 | 11689 | 836 | 35951 | 241838 | 430617 | 677.646 | 106942 | 162824 | 44952 |
| pipe0 | 1/0/0 | 529107 | 13725 | 925 | 35335 | 248118 | 430652 | 596.557 | 98867 | 145030 | 39645 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 14002.8 | 14224.4 | 14.8/17.424/22.8/1854.4 | 2.4/1380.4 | 338.05/350.189/642.18/1673.01 | 23.602/43.12/94.17 | 388.518 | 326.114 | 140.29 | 47.501 | 0.1489 | 102920 | 691133 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 95848 | 7072 | 7074 | 7 | 60410 | 44 | 12854 | 25655 | 25647 | 8 | 108 | 0 | 4487 | 359506 | 4239 | 584 | 92356 | 723200 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6517 | 81 | 0 | 0 | 0 | 381791 | 452.482 | 1074 | 0 | 107 |
```

## 五、REPORT_<case>.md 关键段（原文）

完整内容见导出目录中的 `REPORT_ll17.md`、`REPORT_d07.md`、`REPORT_af01.md`；两个变体报告为 `REPORT_ll17_sharedpools.md`、`REPORT_af01_pipe0.md`。本节摘录关键指标，数值与上述报告原文一致。

**ll17（baseline）**：Moon 23642.0 ns vs ESL 19488.0 ns（+21.32%）；E2E mean/P95 = 1866.139 / 6972.8 ns；drained=1，inFlight=0，leaked=0。HA：haPqFull=1236771，haPqPeak=88（打满），haLockFull=0，haMergeFull=0，haLockPeak=91，haMergePeak=5。COC：cocLockTableFull=782467，cocSchdBufFull=940338，cocReschedules=280246，cocReadResidNs=1848.458。环：botEjectFailures=1674557（die0 904698 / die7 769859），sllcTxBlocked=112008。瓶颈从 R27 的“协议队列独占”变为“协议队列打满 + COC 锁表/调度缓冲 + 底部环逐出失败”三者并存。

**d07（baseline）**：Moon 14002.8 ns vs ESL 14224.4 ns（−1.56%，首次进入 2% 以内）；E2E mean/P95 = 17.424 / 22.8 ns。HA：haLockFull=92356，haMergeFull=723200，haPqFull=584，haLockPeak=192，haMergePeak=62（锁表与合并缓冲双双打满），haPqPeak=88。HBM：haHbmWrReqs=12854，haDirtyWritebacks=25647，haHbmEff=0.1489。环：botEjectFailures=6517，sllcTxBlocked=0。该用例几乎全程为写旁路流量，剩余误差主要来自 HA 合并/锁表满后的写入排队。

**af01（baseline）**：Moon 17424.0 ns vs ESL 16800.4 ns（+3.71%）；E2E mean/P95 = 364.056 / 1569.2 ns。HA：haLockFull=1274075，haMergeFull=290529，haLockPeak=192，haMergePeak=62，haPqFull=145（几乎不触发）。HBM：haHbmRdReqs=423418 vs ESL 423420，Wr 6909 vs 9157（写回偏少约 24%），haHbmAxiStall=683447。环：botEjectFailures=471569（die0 329876 / die7 141693，仍偏向 die0），dio3dTxBlocked=241838，sllcTxBlocked=35951。主要余量在 HBM AXI 停顿与底部环逐出。

**变体 ll17:sharedpools**（`ha.p_ha_shared_pools=1`）：31032.4 ns（+59.24%），回到 R27 同量级。haPqFull=2447526（基线 1236771），haHbmActiveCyc 由 8101084 升至 13701926，haHbmEff 由 0.8495 降至 0.5022，haAvgReadLat 由 630.9 升至 3699.1，s5 HA Mean 由 853.0 升至 5451.0；同时 botEjectFailures 与 sllcTxBlocked 均归零。说明共享池把瓶颈从环侧整体搬到 HA 侧，ll17 的读密集流量必须用每 pipeline 独立池。

**变体 af01:pipe0**（`ha.p_pipelineDepth=0 ha.p_pipeline2_delay=0`）：17468.408 ns（+3.98%），相对基线 17424.0 变化 +44.4 ns（+0.25%）。haLockFull 1274075→1094835、haMergeFull 290529→324822，方向相反、互相抵消；池峰值均为 88/192/62 不变。证实主流水不叠加 5+12 周期，与 P5 填写一致。

## 六、导出文件清单与脱敏结果

| 文件 | 字节 |
| --- | ---: |
| SUMMARY_phase3.md | 1239 |
| ABLATION_r28.md | 5998 |
| REPORT_ll17.md | 17270 |
| DIFF_ll17.json | 41700 |
| REPORT_d07.md | 16871 |
| DIFF_d07.json | 40502 |
| REPORT_af01.md | 17167 |
| DIFF_af01.json | 41643 |
| REPORT_ll17_sharedpools.md | 16556 |
| REPORT_af01_pipe0.md | 17164 |
| **合计** | **216110** |

```
[SAFE TO EXPORT] 10 file(s), total=216110 bytes (< 921600)
```

无文件被 `REMOVED_UNSAFE` 剔除；总大小 216110 字节 < 900 KB（921600）。导出目录内无原始 CSV、`*_meta.txt` 与原始日志。

---

**本轮结论**：R28 的保守修正整体有效——ll17 由 30992.0 降至 23642.0（+59.03% → +21.32%，改善 23.7 个百分点），d07 首次进入 2%（−1.56%），af01 由 17856.4 降至 17424.0（+6.29% → +3.71%）。两个变体分别确认了每 pipeline 独立池对 ll17 是必需的（共享池回退到 +59%），以及 `pipelineDepth`/`pipeline2_delay` 不在主路径上（af01 变化 +0.25%）。剩余主要缺口：ll17 的底部环逐出失败（1674557）与 COC 锁表/调度缓冲满，af01 的 HBM AXI 停顿（683447）与 die0 偏斜，d07 的 HA 合并缓冲满（723200）。
