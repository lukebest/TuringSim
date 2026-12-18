Round 21 已收到。开始执行 Step 1。



46/46 项检查全部通过。继续执行强制重建和环境确认。



Step 1 通过，接下来执行 Step 2。



Step 2 已转入后台运行，我等待每个用例打印 CASE_STATUS 行。





ll17、d07 都已完成，af01 正在运行。等待第三条 CASE_STATUS。





Step 2 的三个用例全部成功。接下来执行 Step 3。



Step 3 返回 rc=0。接下来在前台执行 Step 4A（4 个变体）。





Step 4A 耗时超过工具前台等待上限，所以终将这些任务转入了后台执行，并没有主动把任务放到后台；这些任务仍是串行执行，并会等待输出全部 4 行 ABL_STATUS。





Step 4A 的进度是 2/4，af01:global 正在运行。我把等待改成只在 ABL_STATUS 达到 4 行时结束，避免因即时探测误判而提前退出。



Step 4A 的 4 行 ABL_STATUS 全部返回 rc=0。接下来执行 Step 4B（3 个变体）。





Step 4B 的 3 行 ABL_STATUS 全部返回 rc=0。接下来执行 Step 4C（4 个变体）。







11/11 个变体全部成功。接下来执行 Step 5。





Step 5 返回 rc=0，接下来执行 Step 6 的打包与脱敏校验。



# Round 21 · Phase 3 Iter 14 汇报

## 1. 执行状态

| Step | 退出码 | 说明 |
| --- | --- | --- |
| Step 1 | 全部 rc=0 | 46 项源码/工具检查逐条执行，全部通过；cmake 配置 rc=0；强制重编 simulator rc=0（重新编译了 DmcStub、L2BufferStub、HaConfig、HomeAgent，并重新链接 memsim 与 simulator） |
| Step 2 | rc=0 | 三个用例均 `reuse=1`，ESL 产物直接复用，未触发 ESL 重跑 |
| Step 3 | rc=0 | 生成 SUMMARY_phase3.md |
| Step 4A | rc=0 | 4/4 变体 |
| Step 4B | rc=0 | 3/3 变体 |
| Step 4C | rc=0 | 4/4 变体 |
| Step 5 | rc=0 | ABLATION_r21.md 已生成，分号计数 = 0 |
| Step 6 | rc=0 | `[SAFE TO EXPORT] 19 file(s), total=373776 bytes (< 921600)` |

Step 1 补充：`ll17 found=yes`、`d07 found=yes`、`af01 found=yes`；`df` 两处报表的 `Avail=692G`（Size=1007G）。`sim_bin_rc=0`、`esl_sim_rc=0`。

Step 4 的说明：本步按 4A、4B、4C 的顺序串行执行，每批都等到该批全部 `ABL_STATUS` 打印完毕才进入下一批，全程同一 shell、无 `set -e`、无并发。单步运行时间超过了工具的前台等待上限（600 秒），因此命令被工具自动转入后台继续运行；我仍逐批等待其全部 `ABL_STATUS` 打印后才发起下一批，未提前结束本轮。

## 2. 全部状态行

```
CASE_STATUS case=ll17 reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 reuse=1 stim_sys=on exit_cycle=42000 esl_rc=0 moon_rc=0 diff_rc=0
```

Step 4A：
```
ABL_STATUS case=ll17 variant=global moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=global moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=global moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=lock192 moon_rc=0 diff_rc=0
```

Step 4B：
```
ABL_STATUS case=af01 variant=lock192 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=lock96 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=lock96 moon_rc=0 diff_rc=0
```

Step 4C：
```
ABL_STATUS case=af01 variant=merge96 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=merge32 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=merge96 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=merge32 moon_rc=0 diff_rc=0
```

11/11 个变体全部完成，没有出现 SKIP 或失败。

## 3. SUMMARY_phase3.md

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 17921.548 (1) | 481.982 / 1894.4 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13335.104 (1) | 17.43 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 22202.4 (1) | 1471.476 / 2582.0 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635534/639374/12006/6511 | 846925.2 vs 846926.0 | 6639.5 vs 9336.5 | 423418/6511 vs 423420/9157 | 859715 vs 865630 | 38338/321177 |
| d07 | 469/1106844/0/0 | 737451.2 vs 700904.0 | 151.0 vs 15325.9 | 44/0 vs 45/15890 | 46 vs 32820 | 0/0 |
| ll17 | 2581054/1097/6857/5 | 860362.0 vs 860362.2 | 160.5 vs 316.2 | 1720360/5 vs 1720363/98 | 1720366 vs 1720552 | 0/0 |
```

## 4. ABLATION_r21.md

```markdown
# Round 21 Phase 3 Config Sweep (baseline = Round 21 3-slice TagDir + shared lock cap 128 defaults)

Variant overrides: `global`=ha.p_dir_global_set_en=1, `lock192`=ha.p_ha_lock_capacity=192, `lock96`=ha.p_ha_lock_capacity=96, `merge96`=ha.p_merge_buffer_capacity=96, `merge32`=ha.p_merge_buffer_capacity=32

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 22202.4 | 19600.0 | 1314.8/1471.476/2582.0/14942.4 | 1142.02/1164.218/2065.54/4422.43 | 236.51/528.55 | 838.407 | 141.869 | 108.881 | 20.0 | 0.816 | 6881408 | 8433083 |
| global | 22104.892 | 19600.0 | 1314.0/1470.551/2567.2/15360.8 | 1142.02/1163.528/2062.2/4429.65 | 236.182/521.32 | 837.932 | 147.568 | 108.862 | 20.837 | 0.8156 | 6881924 | 8437361 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 409 | 5195274 | 1685725 | 1688343 | 9127 | 85360 | 1720360 | 5 | 6857 | 5 | 241 | 4 | 0 | 603 | 46911 | 1562903 | 1361629 | 0 | 0 | 88 | 90 | 5 |
| global | 412 | 5195573 | 1685939 | 1688537 | 9183 | 85511 | 1720360 | 91 | 59223 | 91 | 242 | 20 | 0 | 613 | 47469 | 1562889 | 1361537 | 0 | 0 | 88 | 90 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 779034 | 22992 | 33 | 0 | 0 | 860569 | 1453.74 | 309137 | 878880 | 827555 |
| global | 1/0/0 | 777308 | 23130 | 19 | 0 | 0 | 860616 | 1452.812 | 309963 | 879054 | 828603 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 17921.548 | 16800.0 | 172.4/481.982/1894.4/6358.8 | 557.12/854.049/2874.52/5384.86 | 102.058/461.6 | 532.827 | 851.853 | 148.621 | 23.802 | 0.5918 | 3439080 | 5811497 |
| global | 17016.4 | 16800.0 | 171.6/458.52/1852.8/5494.8 | 530.43/784.067/2268.48/4120.52 | 95.26/410.41 | 510.335 | 772.611 | 148.053 | 32.33 | 0.5917 | 3485864 | 5891504 |
| lock192 | 17637.6 | 16800.0 | 167.2/428.081/1730.4/8944.8 | 520.97/851.304/2842.27/5464.37 | 129.706/684.83 | 424.504 | 961.787 | 150.94 | 24.427 | 0.5931 | 3438488 | 5797836 |
| lock96 | 18512.4 | 16800.0 | 172.4/502.065/1954.8/6141.6 | 491.5/815.657/2960.14/5769.06 | 91.031/387.12 | 572.595 | 744.919 | 142.69 | 22.556 | 0.5593 | 3439216 | 6149449 |
| merge96 | 21368.0 | 16800.0 | 188.4/1114.04/5283.6/14156.4 | 1635.19/2227.864/5794.07/8629.68 | 188.585/910.39 | 1262.802 | 2124.154 | 144.243 | 24.151 | 0.4836 | 3438688 | 7111172 |
| merge32 | 14794.8 | 16800.0 | 165.6/267.668/910.0/3227.6 | 238.53/339.966/931.85/2541.48 | 60.589/218.75 | 300.528 | 308.39 | 148.403 | 24.322 | 0.6459 | 3439304 | 5325175 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 3434 | 3022660 | 412986 | 421125 | 11466 | 70330 | 423418 | 6511 | 12006 | 6511 | 256 | 206 | 381011 | 1830 | 145182 | 460562 | 616777 | 1926889 | 364039 | 88 | 128 | 62 |
| global | 1608 | 3064290 | 419966 | 425068 | 9496 | 70990 | 423418 | 12366 | 56316 | 12366 | 256 | 208 | 376113 | 4022 | 320205 | 448338 | 587651 | 1902680 | 362693 | 88 | 128 | 62 |
| lock192 | 4127 | 3021904 | 412457 | 421967 | 12337 | 70792 | 423418 | 6437 | 12006 | 6437 | 256 | 204 | 450933 | 1783 | 142167 | 337057 | 295493 | 1332086 | 368954 | 88 | 192 | 62 |
| lock96 | 4280 | 3021519 | 413417 | 422753 | 12104 | 72135 | 423418 | 6528 | 12006 | 6528 | 256 | 209 | 330932 | 1571 | 123897 | 518345 | 680266 | 2072076 | 290984 | 88 | 96 | 62 |
| merge96 | 3688 | 3020321 | 414679 | 423101 | 11572 | 83324 | 423418 | 6462 | 12006 | 6462 | 256 | 213 | 373744 | 2872 | 229342 | 627903 | 974328 | 2750577 | 376749 | 88 | 128 | 96 |
| merge32 | 3568 | 3022988 | 412748 | 420975 | 11516 | 64507 | 423418 | 6539 | 12006 | 6539 | 256 | 215 | 367758 | 1433 | 116619 | 245868 | 277791 | 954927 | 333683 | 88 | 128 | 32 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 578032 | 12041 | 1136 | 38338 | 321177 | 427011 | 912.834 | 132193 | 228218 | 50616 |
| global | 1/0/0 | 532615 | 11874 | 922 | 31338 | 284418 | 429912 | 865.98 | 131857 | 226764 | 50616 |
| lock192 | 1/0/0 | 686232 | 12753 | 1343 | 76210 | 318449 | 426993 | 805.303 | 126907 | 205360 | 51389 |
| lock96 | 1/0/0 | 470820 | 10599 | 872 | 24569 | 300637 | 427009 | 952.758 | 128752 | 225981 | 50200 |
| merge96 | 1/0/0 | 1380042 | 17131 | 6672 | 140137 | 1007204 | 427014 | 2173.164 | 143148 | 326420 | 51599 |
| merge32 | 1/0/0 | 106490 | 5232 | 99 | 1721 | 6897 | 426996 | 484.837 | 121080 | 166545 | 52872 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13335.104 | 14224.0 | 14.8/17.43/22.8/1854.0 | 336.94/349.528/726.14/1601.83 | 23.623/43.12 | 388.523 | 329.688 | 140.34 | 0.0 | 0.0381 | 112 | 2939 |
| global | 13530.0 | 14224.0 | 14.8/17.429/22.8/1854.0 | 336.94/350.023/729.47/1601.83 | 23.635/43.12 | 388.454 | 327.514 | 139.797 | 43.872 | 0.1844 | 176648 | 957805 |
| lock192 | 13350.116 | 14224.0 | 14.8/17.43/22.8/1854.0 | 337.49/349.316/639.95/1655.21 | 23.593/43.11 | 388.491 | 328.843 | 140.34 | 0.0 | 0.0381 | 112 | 2939 |
| lock96 | 13290.4 | 14224.0 | 14.8/17.431/22.8/1898.8 | 291.34/350.494/760.61/1646.87 | 23.646/43.12 | 390.71 | 331.008 | 140.163 | 0.0 | 0.0381 | 112 | 2939 |
| merge96 | 13185.6 | 14224.0 | 14.8/17.427/22.8/1857.6 | 257.99/263.07/623.28/1606.28 | 23.625/43.12 | 388.759 | 317.735 | 139.937 | 0.0 | 0.0381 | 112 | 2939 |
| merge32 | 16618.4 | 14224.0 | 14.8/17.593/22.8/3236.0 | 1577.93/1597.758/3048.55/4308.45 | 23.468/43.05 | 419.399 | 1143.145 | 137.724 | 0.0 | 0.0381 | 112 | 2942 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 77 | 35 | 35 | 0 | 613 | 44 | 0 | 0 | 0 | 8 | 0 | 0 | 33 | 2498 | 44800 | 62871 | 1054918 | 723195 | 88 | 128 | 62 |
| global | 0 | 164428 | 12220 | 12231 | 14 | 60356 | 44 | 22070 | 22075 | 22070 | 8 | 107 | 0 | 6196 | 488715 | 45839 | 64881 | 1077670 | 723195 | 88 | 128 | 62 |
| lock192 | 0 | 77 | 35 | 35 | 0 | 613 | 44 | 0 | 0 | 0 | 8 | 0 | 0 | 33 | 2498 | 5231 | 1744 | 76731 | 723195 | 88 | 192 | 62 |
| lock96 | 0 | 77 | 35 | 35 | 0 | 613 | 44 | 0 | 0 | 0 | 8 | 0 | 0 | 33 | 2485 | 189706 | 255142 | 1815538 | 723195 | 88 | 96 | 62 |
| merge96 | 0 | 77 | 35 | 35 | 0 | 613 | 44 | 0 | 0 | 0 | 8 | 0 | 0 | 33 | 2488 | 26401 | 41816 | 1066038 | 688582 | 88 | 128 | 96 |
| merge32 | 0 | 77 | 35 | 35 | 0 | 620 | 44 | 0 | 0 | 0 | 8 | 0 | 0 | 33 | 2310 | 557381 | 790319 | 2547708 | 731398 | 88 | 128 | 32 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 5137 | 36 | 0 | 0 | 0 | 368998 | 452.355 | 1088 | 0 | 107 |
| global | 1/0/0 | 6310 | 80 | 0 | 0 | 0 | 380083 | 452.338 | 1088 | 0 | 107 |
| lock192 | 1/0/0 | 5030 | 30 | 0 | 0 | 0 | 368998 | 452.365 | 1088 | 0 | 107 |
| lock96 | 1/0/0 | 5233 | 49 | 0 | 0 | 0 | 368998 | 453.017 | 1088 | 0 | 107 |
| merge96 | 1/0/0 | 6124 | 69 | 0 | 0 | 0 | 368998 | 452.453 | 1085 | 0 | 107 |
| merge32 | 1/0/0 | 1024 | 7 | 0 | 0 | 0 | 368998 | 480.809 | 1089 | 0 | 107 |
```

## 5. 各用例关键摘要（Step 6 原文）

### === REPORT_ll17.md (key sections) ===

```
## Cross-Simulator Counters

- Total simulated ns: Moon 22202.4 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 13.28%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720862/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581054/1097/6857/5 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 982/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/5 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1471.476 / 2582.0

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 22202.4 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720862 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 1453.74 |
| cocAvgWriteResidencyNs | 7.247 |
| cocCoalesceSucc | 4058 |
| cocCoalesceFail | 51270 |
| cocSchdBufFull | 827555 |
| cocLockTableFull | 878880 |
| cocTxReqBufFull | 15294 |
| cocIoStallCycles | 275556 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 621013 |
| cocBypassSchdFull | 620686 |
| cocReschedules | 309137 |
| haReadsIn | 2581054 |
| haWritesIn | 1097 |
| haTagHit | 982 |
| haTagMiss | 2580792 |
| haEvictions | 6857 |
| haDirtyWritebacks | 5 |
| haL2bRdBytes | 41088 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 640 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 5 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 640 |
| haHbmRowHit | 5195274 |
| haHbmRowMiss | 1685725 |
| haHbmRowConflict | 409 |
| haHbmAct | 1688343 |
| haHbmPre | 9127 |
| haHbmRd | 6881388 |
| haHbmWr | 20 |
| haHbmRef | 85360 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 108.881 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haHbmDataCycles | 6881408 |
| haHbmActiveCycles | 8433083 |
| haHbmEfficiency | 0.816 |
| haHbmRdQueuePeak | 241 |
| haHbmWrQueuePeak | 4 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 603 |
| haHbmTdmWakeStallCycles | 46911 |
| haHbmReadLatencyCount | 1720360 |
| haHbmMaxReadLatencyNs | 427.653 |
| haRxFull | 1562903 |
| haPqFull | 1361629 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 3613 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 838.407 |
| haAvgWriteLatencyNs | 141.869 |
| dio3dTransactions | 4304554 |
| dio3dFlitsIn_REQ | 860639 |
| dio3dFlitsIn_SNP | 860943 |
| dio3dFlitsIn_DAT | 3442046 |
| dio3dCbusyMarks | 1849875 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.571 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581331 |
| sllcFlitsIn_REQ | 430280 |
| sllcFlitsIn_SNP | 430289 |
| sllcFlitsIn_RSP | 860569 |
| sllcFlitsIn_DAT | 1720366 |
| sllcPldUtil | 0.4375 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.269 |
| averageSllcTransitCycles_RSP | 19.181 |
| averageSllcTransitCycles_DAT | 23.43 |
| maxSllcTransitCycles_DAT | 50 |
| ringHops | 0 |
| topFlitInjections | 5173754 |
| topFlitEjections | 5173760 |
| topEjectFailures | 3284 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 123 |
| topHighwayValidUtilAvg | 0.0811 |
| die0_EjectFailures | 410542 |
| die7_EjectFailures | 368492 |
| botEjectFailures | 779034 |
| botDetourFlits | 213888 |
| botL1SwapEntries | 22992 |
| botL2SwapEntries | 33 |
| botItagIssued | 1258 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1429 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1314.8 | 1471.476 | 2582.0 | 7730.8 | 14942.4 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.169 | 31.6 | 64.4 | 258.0 |
| s2_coc_fwd_ns | 1723700 | 0.0 | 3.6 | 19.926 | 13.2 | 480.0 | 12128.8 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.44 | 21.923 | 40.56 | 47.5 | 59.84 |
| s5_ha_mem_ns | 1725640 | 18.9 | 1142.02 | 1164.218 | 2065.54 | 2485.88 | 4422.43 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 58.27 | 242.271 | 534.6 | 6325.0 | 12286.58 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 52.52 | 236.51 | 528.55 | 6318.61 | 12280.98 |
| s6a_local_ns | 865161 | 6.13 | 29.24 | 189.628 | 375.61 | 6261.35 | 10476.77 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 31.14 | 238.108 | 562.68 | 6331.73 | 12220.32 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 33.7 | 32.579 | 55.26 | 58.73 | 1387.96 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.68 | 12.961 | 17.23 | 18.34 | 27.8 |
| s6a_remote_ns | 860479 | 22.8 | 81.89 | 283.647 | 615.26 | 6372.67 | 12280.98 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.177 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.494 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.17 | 11.2 | 12.4 | 35.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 399.25 | 272.15 | 59.23 | 108.0 |
| 6000 | 299505 | 943.97 | 746.51 | 133.38 | 270.84 |
| 8000 | 290348 | 1390.66 | 1015.28 | 303.5 | 525.99 |
| 10000 | 296178 | 1670.55 | 1267.72 | 327.69 | 776.56 |
| 12000 | 302268 | 2007.17 | 1629.86 | 307.02 | 1024.74 |
| 14000 | 268862 | 2238.55 | 1904.73 | 263.18 | 1032.11 |
| 16000 | 25833 | 2033.14 | 1723.41 | 199.81 | 562.69 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 161 | 9148 | 104.14 | 12280.98 |
| 7 | 162 | 9124 | 117.35 | 12268.8 |
| 7 | 164 | 9168 | 100.06 | 12266.04 |
| 7 | 163 | 9192 | 99.94 | 12254.3 |
| 7 | 160 | 9092 | 128.86 | 12242.79 |
| 7 | 111 | 9088 | 114.41 | 12220.59 |
| 7 | 116 | 9346 | 96.9 | 12220.41 |
| 7 | 117 | 9132 | 95.72 | 12211.0 |
| 7 | 114 | 9100 | 94.46 | 12208.9 |
| 7 | 115 | 9358 | 88.6 | 12197.22 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 14 | 84753 | 2463 | 69890 | 302808 |
| 7 | 18 | 83182 | 2371 | 68032 | 301607 |
| 7 | 22 | 73716 | 2615 | 69101 | 300976 |
| 0 | 20 | 72025 | 2224 | 79853 | 301553 |
| 0 | 16 | 71929 | 2164 | 60666 | 301667 |
| 0 | 24 | 65597 | 2320 | 61880 | 303322 |
| 7 | 16 | 48096 | 1210 | 28017 | 386464 |
| 0 | 22 | 46524 | 917 | 29671 | 387427 |
| 0 | 12 | 41679 | 1426 | 45216 | 293708 |
| 7 | 20 | 38688 | 818 | 25129 | 386137 |
```

### === REPORT_d07.md (key sections) ===

```
## Cross-Simulator Counters

- Total simulated ns: Moon 13335.104 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 6.25%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=435/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 469/1106844/0/0 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 631/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/0 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.43 / 22.8

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 13335.104 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 741244 |
| stimResponses | 741244 |
| cocReadsIn | 3364 |
| cocReadsOut | 435 |
| cocWritesIn | 737880 |
| cocWritesOut | 737880 |
| cocReadBytesIn | 307456 |
| cocWriteBytesIn | 188782080 |
| cocAvgReadResidencyNs | 452.355 |
| cocAvgWriteResidencyNs | 2.047 |
| cocCoalesceSucc | 2929 |
| cocCoalesceFail | 1088 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38680 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1088 |
| haReadsIn | 469 |
| haWritesIn | 1106844 |
| haTagHit | 631 |
| haTagMiss | 737718 |
| haEvictions | 0 |
| haDirtyWritebacks | 0 |
| haL2bRdBytes | 38656 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3584 |
| haDmcWrBytes | 0 |
| haHbmRdReqs | 44 |
| haHbmWrReqs | 0 |
| haHbmRdBytes | 3584 |
| haHbmWrBytes | 0 |
| haHbmRowHit | 77 |
| haHbmRowMiss | 35 |
| haHbmRowConflict | 0 |
| haHbmAct | 35 |
| haHbmPre | 0 |
| haHbmRd | 112 |
| haHbmWr | 0 |
| haHbmRef | 613 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 140.34 |
| haHbmAvgWriteLatencyNs | 0.0 |
| haHbmDataCycles | 112 |
| haHbmActiveCycles | 2939 |
| haHbmEfficiency | 0.0381 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 0 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 33 |
| haHbmTdmWakeStallCycles | 2498 |
| haHbmReadLatencyCount | 44 |
| haHbmMaxReadLatencyNs | 243.791 |
| haRxFull | 44800 |
| haPqFull | 62871 |
| haLockFull | 1054918 |
| haMergeFull | 723195 |
| haLockConflicts | 2989 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 388.523 |
| haAvgWriteLatencyNs | 329.688 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3313542 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 738030 |
| sllcFlitsIn_REQ | 184495 |
| sllcFlitsIn_SNP | 184503 |
| sllcFlitsIn_RSP | 368998 |
| sllcFlitsIn_DAT | 46 |
| sllcPldUtil | 0.0409 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.0 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 19.0 |
| maxSllcTransitCycles_DAT | 19 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6096 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 11 |
| topHighwayValidUtilAvg | 0.1161 |
| die0_EjectFailures | 2671 |
| die7_EjectFailures | 2466 |
| botEjectFailures | 5137 |
| botDetourFlits | 59158 |
| botL1SwapEntries | 36 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1237 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.43 | 22.8 | 46.0 | 1854.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739967 | 0.0 | 2.0 | 2.711 | 2.4 | 5.2 | 1381.6 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.808 | 40.48 | 47.4 | 53.1 |
| s5_ha_mem_ns | 741244 | 9.45 | 336.94 | 349.528 | 726.14 | 929.63 | 1601.83 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.26 | 35.585 | 61.35 | 85.44 | 101.37 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.63 | 23.623 | 43.12 | 50.11 | 94.57 |
| s6a_local_ns | 740974 | 6.12 | 23.63 | 23.611 | 43.11 | 50.08 | 56.37 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.536 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.434 | 52.31 | 54.56 | 54.56 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.52 | 51.4 | 56.536 | 80.7 | 94.57 | 94.57 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.031 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.735 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.53 | 287.05 | 29.0 | 54.54 |
| 4000 | 178865 | 17.13 | 155.02 | 23.53 | 43.09 |
| 6000 | 180817 | 15.42 | 284.65 | 23.59 | 43.11 |
| 8000 | 180002 | 14.81 | 407.79 | 23.64 | 43.12 |
| 10000 | 180000 | 14.79 | 531.41 | 23.65 | 43.12 |
| 12000 | 18559 | 14.81 | 538.42 | 23.5 | 43.08 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 85.33 | 94.57 |
| 7 | 94 | 63 | 41.51 | 80.7 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 0 | 47 | 70 | 31.83 | 76.81 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 0 | 6 | 280 | 33.72 | 54.87 |
| 7 | 187 | 200 | 35.1 | 54.24 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 19 | 204 | 0 | 0 | 213302 |
| 0 | 18 | 201 | 0 | 0 | 214104 |
| 0 | 27 | 195 | 0 | 0 | 188188 |
| 0 | 26 | 192 | 0 | 0 | 188204 |
| 0 | 12 | 191 | 0 | 0 | 198308 |
| 0 | 13 | 184 | 0 | 0 | 225745 |
| 7 | 14 | 179 | 0 | 0 | 199745 |
| 0 | 21 | 177 | 2 | 9 | 228101 |
| 7 | 15 | 173 | 0 | 0 | 227976 |
| 0 | 20 | 171 | 2 | 10 | 199854 |
```

### === REPORT_af01.md (key sections) ===

```
## Cross-Simulator Counters

- Total simulated ns: Moon 17921.548 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 6.68%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423817/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635534/639374/12006/6511 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 879/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/6511 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 481.982 / 1894.4

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 17921.548 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423817 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 912.834 |
| cocAvgWriteResidencyNs | 2.53 |
| cocCoalesceSucc | 3044 |
| cocCoalesceFail | 1149 |
| cocSchdBufFull | 50616 |
| cocLockTableFull | 228218 |
| cocTxReqBufFull | 54704 |
| cocIoStallCycles | 77660 |
| cocRateLimitStallCycles | 150318 |
| cocBypassLockFull | 97174 |
| cocBypassSchdFull | 7489 |
| cocReschedules | 132193 |
| haReadsIn | 635534 |
| haWritesIn | 639374 |
| haTagHit | 879 |
| haTagMiss | 1058735 |
| haEvictions | 12006 |
| haDirtyWritebacks | 6511 |
| haL2bRdBytes | 1699712 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 1665792 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 6511 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 1665792 |
| haHbmRowHit | 3022660 |
| haHbmRowMiss | 412986 |
| haHbmRowConflict | 3434 |
| haHbmAct | 421125 |
| haHbmPre | 11466 |
| haHbmRd | 3387024 |
| haHbmWr | 52056 |
| haHbmRef | 70330 |
| haHbmWrDrains | 69 |
| haHbmAvgReadLatencyNs | 148.621 |
| haHbmAvgWriteLatencyNs | 23.802 |
| haHbmDataCycles | 3439080 |
| haHbmActiveCycles | 5811497 |
| haHbmEfficiency | 0.5918 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 206 |
| haHbmAxiStallCycles | 381011 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 1830 |
| haHbmTdmWakeStallCycles | 145182 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 649.004 |
| haRxFull | 460562 |
| haPqFull | 616777 |
| haLockFull | 1926889 |
| haMergeFull | 364039 |
| haLockConflicts | 2352 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 22 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 532.827 |
| haAvgWriteLatencyNs | 851.853 |
| dio3dTransactions | 2331974 |
| dio3dFlitsIn_REQ | 423969 |
| dio3dFlitsIn_SNP | 423928 |
| dio3dFlitsIn_DAT | 3388202 |
| dio3dCbusyMarks | 2673910 |
| dio3dTxBlockedCycles | 321177 |
| averageDio3dTransitCycles_DAT | 11.948 |
| maxDio3dTransitCycles_DAT | 3623 |
| sllcTransactions | 1068977 |
| sllcFlitsIn_REQ | 214006 |
| sllcFlitsIn_SNP | 213005 |
| sllcFlitsIn_RSP | 427011 |
| sllcFlitsIn_DAT | 859715 |
| sllcPldUtil | 0.2706 |
| sllcTxBlockedCycles | 38338 |
| averageSllcTransitCycles_REQ | 19.128 |
| averageSllcTransitCycles_RSP | 19.084 |
| averageSllcTransitCycles_DAT | 25.117 |
| maxSllcTransitCycles_DAT | 3681 |
| ringHops | 0 |
| topFlitInjections | 4667534 |
| topFlitEjections | 4667562 |
| topEjectFailures | 2903 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 16 |
| topEtagHits | 51 |
| topHighwayValidUtilAvg | 0.0907 |
| die0_EjectFailures | 257306 |
| die7_EjectFailures | 320726 |
| botEjectFailures | 578032 |
| botDetourFlits | 106166 |
| botL1SwapEntries | 12041 |
| botL2SwapEntries | 1136 |
| botItagIssued | 3674 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1253 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 172.4 | 481.982 | 1894.4 | 3472.4 | 6358.8 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.948 | 48.8 | 90.0 | 257.6 |
| s2_coc_fwd_ns | 849670 | 0.0 | 3.6 | 9.417 | 44.4 | 164.8 | 1600.8 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.807 | 40.48 | 47.4 | 55.76 |
| s5_ha_mem_ns | 850941 | 9.45 | 557.12 | 854.049 | 2874.52 | 3751.89 | 5384.86 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 76.55 | 187.265 | 843.1 | 1625.78 | 6011.94 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.83 | 102.058 | 461.6 | 1329.58 | 6005.54 |
| s6a_local_ns | 638943 | 6.12 | 25.42 | 55.174 | 143.09 | 919.69 | 3343.98 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 38.36 | 149.609 | 719.46 | 1465.06 | 3468.88 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 40.25 | 79.849 | 288.66 | 955.9 | 3736.47 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 13.902 | 16.68 | 28.91 | 2046.64 |
| s6a_remote_ns | 211998 | 26.14 | 99.68 | 243.361 | 992.8 | 1833.21 | 6005.54 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.131 | 4.8 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.769 | 3.6 | 4.0 | 6.8 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.864 | 13.2 | 17.2 | 64.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.54 | 238.56 | 28.99 | 54.74 |
| 4000 | 168860 | 598.58 | 401.97 | 136.79 | 499.03 |
| 6000 | 201990 | 382.52 | 700.01 | 141.94 | 816.84 |
| 8000 | 150410 | 653.2 | 1336.1 | 67.19 | 194.13 |
| 10000 | 193218 | 570.74 | 862.12 | 100.38 | 407.87 |
| 12000 | 129972 | 168.98 | 1122.97 | 41.59 | 74.06 |
| 14000 | 3611 | 14.1 | 910.21 | 23.57 | 43.08 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 49 | 2252 | 557.84 | 6005.54 |
| 0 | 57 | 2252 | 287.23 | 5845.62 |
| 0 | 51 | 2252 | 275.05 | 5277.28 |
| 0 | 54 | 2252 | 432.34 | 5172.62 |
| 0 | 48 | 2302 | 388.5 | 4895.95 |
| 7 | 163 | 2252 | 180.36 | 4513.62 |
| 7 | 143 | 2252 | 302.07 | 4434.19 |
| 7 | 148 | 2252 | 342.2 | 4216.98 |
| 7 | 147 | 2252 | 181.58 | 4209.05 |
| 7 | 152 | 2252 | 138.89 | 4169.79 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 10 | 39040 | 646 | 96815 | 149644 |
| 7 | 9 | 38368 | 788 | 100329 | 138017 |
| 0 | 10 | 34797 | 579 | 77120 | 134853 |
| 0 | 9 | 28128 | 767 | 80517 | 142331 |
| 7 | 19 | 25205 | 391 | 60602 | 279309 |
| 7 | 13 | 25116 | 316 | 61412 | 263883 |
| 0 | 19 | 24144 | 237 | 57531 | 261227 |
| 7 | 5 | 23728 | 527 | 64750 | 124937 |
| 7 | 6 | 23722 | 708 | 70142 | 127632 |
| 7 | 20 | 23576 | 304 | 56639 | 264396 |
```

## 6. 待带出文件清单

| 文件 | 字节 | sanitize |
| --- | ---: | --- |
| SUMMARY_phase3.md | 1214 | SAFE |
| ABLATION_r21.md | 9578 | SAFE |
| REPORT_ll17.md | 17168 | SAFE |
| DIFF_ll17.json | 41622 | SAFE |
| REPORT_d07.md | 16774 | SAFE |
| DIFF_d07.json | 40359 | SAFE |
| REPORT_af01.md | 17330 | SAFE |
| DIFF_af01.json | 41968 | SAFE |
| REPORT_ll17_global.md | 17187 | SAFE |
| REPORT_d07_global.md | 16853 | SAFE |
| REPORT_af01_global.md | 17320 | SAFE |
| REPORT_d07_lock192.md | 16771 | SAFE |
| REPORT_af01_lock192.md | 17341 | SAFE |
| REPORT_d07_lock96.md | 16770 | SAFE |
| REPORT_af01_lock96.md | 17314 | SAFE |
| REPORT_af01_merge96.md | 17380 | SAFE |
| REPORT_af01_merge32.md | 17287 | SAFE |
| REPORT_d07_merge96.md | 16768 | SAFE |
| REPORT_d07_merge32.md | 16772 | SAFE |

合计 19 个文件、373,776 字节 < 921,600，无 `REMOVED_UNSAFE`，未包含 CSV、`*_meta.txt` 或原始日志。

## 7. 数据要点与合规自检

**基线变化（相对 R20）**：ll17 22104.892 → 22202.4（+0.44%，diff 12.78% → 13.28%）；af01 18316.4 → 17921.548（−2.2%，diff 6.68%）；d07 13633.6 → 13335.104（−2.2%，diff 6.25%）。3-slice tag/dir 加共享锁表 128 对 af01/d07 是净收益，ll17 基本持平。

**关键发现**：
- **af01 merge32 是本轮最优**：14794.8 ns（基线 17921.548，−17.4%，低于 ESL 16800），P95 从 1894.4 降到 910.0，`haHbmEff` 0.5918 → 0.6459，`botEjectFail` 578032 → 106490，`dio3dTxBlocked` 321177 → 6897，`cocReadResid` 912.834 → 484.837。但 `haLockFull` 仍为 954927，锁表压力依旧存在，即合并缓冲缩小后锁表成为下一级瓶颈。
- af01 merge96 方向相反，显著恶化（21368.0，`haMergeFull` 376749、`dio3dTxBlocked` 1007204），说明 af01 的 merge 容量在 62 附近已经过峰，往上加容量没有收益。
- af01 global（回退到单组 512 set）17016.4，比 3-slice 更好（−5.0%），且 `haHbmRowConflict` 从 3434 降到 1608。这与设定 3-slice 为默认的预期相反，建议下一轮单独复核 af01 的 tag/dir 切片收益。
- af01 lock96 变差（18512.4，`haLockFull` 2072076），lock192 略差于基线，说明 128 是 af01 锁容量的合理点。
- ll17 global 与基线几乎无差（22104.892 vs 22202.4，−0.4%），`haHbmEff` 0.816 → 0.8156；ll17 不敏感于 tag/dir 切片方式。
- d07 全程不敏感（13185.6～13530.0 区间），唯 merge32 恶化（16618.4，`s5 HA` 均值 349.5 → 1597.8，`haMergeFull` 731398、`haLockFull` 2547708）。d07 主瓶颈是 `haLockFull`（1054918）和 `haMergeFull`（723195）。
- d07 global 的 HBM 写流量从 0 变成 22070（`haHbmWrReqs`、`haEvictions`、`haDirtyWritebacks` 同时从 0 变为 22070），这是 tag/dir 布局改变了脏行回写时机，不是误差。

**合规**：未读取、未复制或引用任何 ESL 源码；未修改 ESL 源码或 MoonSim 源码；Step 1 的 46 项检查逐条在同一 shell 直接执行，未包进函数或子 shell，任一项非零都会立即停止；未使用 `set -e`；Step 2 和 Step 4A/4B/4C 之间按用例与变体各自隔离，任一失败只记录状态行，不中断后续任务；本机双跑只复用了缓存的 `esl_AicReqStimulus_<case>.csv`；导出目录通过 `[SAFE TO EXPORT]`；ABLATION_r21.md 分号数 = 0；汇报文本中未出现挂载路径、设备名、绝对路径、用户名、主机名或内部目录树。
