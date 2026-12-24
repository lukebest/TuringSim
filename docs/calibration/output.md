Step 2 已全部结束，之前那次等待命令被误判为仍在运行程序。现在开始执行 Step 3。



# Round 29 · Phase 3 Iter 22 执行汇报

## 1. 执行状态

| 步骤 | 内容 | 退出码 |
| --- | --- | --- |
| Step 1 | 代码检查、强制重编和 ESL 缓存检查 | 0（92 项检查全部 rc=0） |
| Step 2 | 三个用例的基线（ll17、d07、af01） | 0（3 条 CASE_STATUS 全部 moon_rc=0、diff_rc=0） |
| Step 3 | 生成 SUMMARY_phase3.md | 0（`[OK] summary written`） |
| Step 4 | 生成 ABLATION_r29.md | 0（分号数 0，`n/a` 数 0） |
| Step 5 | 打包、导出并运行 sanitize 检查 | 0（`[SAFE TO EXPORT]`） |

- `SRC_HASH` 前 12 位：`08184c75ddf4`（与 R28 的 `228a262d0ed7` 不同，三个基线的戳记都已更新为本轮的哈希，`moon_reuse=0`）。
- `df` Avail：692G（使用率 28%）。
- `CASES` 的 found 结果：ll17=yes，d07=yes，af01=yes（三个用例的 ESL 缓存均命中，未重跑 ESL）。
- 本轮使用 R29 的新默认值：512 set L2 目录、每 pipeline 独立的协议队列 88、锁表 192、缺失缓冲 88、数据缓冲 256、合并缓冲共享 62、proxy 脏回写直达 HBM、主流水不计 5+12 周期、`dozeDirectBypass=false`。本轮只跑三个基线，没有运行变体。

## 2. CASE_STATUS

```
CASE_STATUS case=ll17 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=48720 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=35561 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=42001 esl_rc=0 moon_rc=0 diff_rc=0
```

本轮没有 `ABL_STATUS`。

## 3. SUMMARY_phase3.md（Step 5 打印原文）

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 18300.74 (1) | 359.34 / 1289.2 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13525.2 (1) | 16.932 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 24170.432 (1) | 2510.714 / 8858.4 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635508/642579/58912/12891 | 846925.2 vs 846926.0 | 12996.0 vs 9336.5 | 423417/12891 vs 423420/9157 | 872509 vs 865574 | 44365/272177 |
| d07 | 388/1117926/22106/22098 | 737451.2 vs 701159.1 | 22205.8 vs 15321.0 | 44/22098 vs 45/15890 | 44371 vs 32836 | 0/0 |
| ll17 | 2581044/1148/59402/109 | 860362.0 vs 860363.0 | 237.8 vs 318.0 | 1720359/109 vs 1720363/98 | 1720532 vs 1720712 | 194390/0 |
```

## 4. ABLATION_r29.md（Step 5 打印原文）

```markdown
# Round 29 Phase 3 Baseline Sweep (512-set directory, per-pipe pools, proxy writeback direct HBM, main pipeline no 5+12)

Variant overrides: none (baseline uses new defaults only)

Note: baseline-only round, no ablation variants.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 24170.432 | 19488.0 | 1043.2/2510.714/8858.4/17723.2 | 8.4/13330.8 | 587.14/614.711/1082.54/2724.96 | 1822.276/8110.08/13663.84 | 470.35 | 205.643 | 115.802 | 24.544 | 0.8788 | 6882042 | 7830819 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 758 | 5202124 | 1679160 | 1683535 | 11637 | 86045 | 1720359 | 109 | 59402 | 109 | 256 | 16 | 20 | 1523 | 124011 | 1475634 | 1104754 | 0 | 0 | 88 | 90 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 1690565 | 36117 | 3948 | 194390 | 0 | 860620 | 2493.336 | 236327 | 627934 | 1159932 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18300.74 | 16800.4 | 156.0/359.34/1289.2/10169.2 | 45.6/1044.4 | 286.34/683.832/3121.39/7676.13 | 103.294/449.39/9751.76 | 367.073 | 773.9 | 161.497 | 32.156 | 0.5725 | 3489982 | 6096240 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2659 | 3068757 | 418566 | 425883 | 11011 | 72578 | 423417 | 12891 | 58912 | 12891 | 256 | 200 | 770864 | 3999 | 322323 | 118915 | 138 | 1139899 | 326768 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 584862 | 13977 | 1150 | 44365 | 272177 | 430216 | 668.346 | 99159 | 148988 | 39645 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13525.2 | 14224.4 | 14.8/16.932/22.8/1226.0 | 2.4/908.0 | 330.27/342.703/628.28/1628.53 | 23.224/42.97/95.2 | 186.121 | 319.154 | 135.933 | 44.441 | 0.1817 | 176882 | 973693 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 164680 | 12202 | 12206 | 11 | 60576 | 44 | 22098 | 22106 | 22098 | 8 | 127 | 0 | 6362 | 502587 | 3824 | 0 | 78663 | 722806 | 58 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6124 | 80 | 0 | 0 | 0 | 380080 | 343.93 | 1124 | 0 | 0 |
```

## 5. 各用例关键摘要（Step 5 打印原文）

### REPORT_ll17.md

```
## Cross-Simulator Counters

- Total simulated ns: Moon 24170.432 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 24.03%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1720852/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581044/1148/59402/109 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 973/2580791 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720359/109 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2510.714 / 8858.4

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 50621.72 |
| READ_NO_SNP | 1722120 |
| READ_ONCE | 2799 |
| Total_delay_req_cnt_in_PQ | 996058 |
| WRITE_NO_SNP_FULL | 720 |
| coalesce_fail | 3505072 |
| coalesce_rate | 0.86 |
| coalesce_succ | 7576 |
| doze_bypass | 16528 |
| full | 19853 |
| hint_bypass | 10008 |
| input_req_bank0 | 877476 |
| input_req_bank1 | 878848 |
| interval_input_req_bw | 18.14 |
| interval_rx_Rd_bw | 18.1 |
| rd_miss_or_uc | 54850 |
| rsc_cnfl_bypass | 1441578 |
| rx_128B_Rd_req | 1721760 |
| rx_64B_Rd_req | 3159 |
| rx_64B_Wr_req | 720 |
| rx_Rd_bw | 18.2 |
| rx_coalescable_req | 1724919 |
| rx_dat_subchl_0 | 1714698 |
| rx_dat_subchl_1 | 1727682 |
| rx_req | 1725639 |
| rx_req_subchl_0 | 1725639 |
| rx_rsp_subchl_0 | 376 |
| rx_rsp_subchl_1 | 344 |
| send_dat_no_credit | 2435 |
| total_input_req | 1756324 |
| total_processed_req_cnt | 996058 |
| total_req | 1756324 |
| tx_dat_subchl_0 | 1714698 |
| tx_dat_subchl_1 | 1727682 |
| tx_req_subchl_0 | 857687 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 6161009 |
| pipeBufTxFlitCnt | 6161009 |
| rxBufRxFlitCnt | 6161009 |
| rxBufTxFlitCnt | 6161009 |
| txBufRxFlitCnt | 6161009 |
| txBufTxFlitCnt | 6161009 |

### hbmc

| Metric | Sum |
| --- | ---: |
| Active_cnt | 1720361 |
| Bank_slot_Backpress_Level | 2256 |
| Gbuf_read | 81 |
| Pd_Block_Read_cnt | 2030 |
| Read_cnt | 5161135 |
| Read_with_AP | 1720263 |
| Row_hit | 5161653 |
| Row_hit_ratio | 282 |
| Row_miss | 1720361 |
| Row_miss_ratio | 94 |
| Same_row_mask_read_cnt | 239213 |
| Same_row_mask_write_cnt | 12 |
| Total_Gbuf_read | 1720363 |
| Total_Gbuf_write | 98 |
| Total_Perf_wr_Timeout_cnt | 57 |
| Total_RW_switch_cnt | 193 |
| Total_access | 1720461 |
| Total_act_cnt | 1720361 |
| Total_bg_switch_cnt | 6858637 |
| Total_bp | 726939 |
| Total_bp_ratio | 9491.93 |
| Total_cmd_valid | 2447400 |
| Total_dummy_timeout_cnt | 21 |
| Total_fast_timeout_cnt | 59 |
| Total_read_cnt | 5161135 |
| Total_read_with_AP | 1720263 |
| Total_row_hit | 5161653 |
| Total_row_hit_ratio | 282 |
| Total_row_miss | 1720361 |
| Total_row_miss_ratio | 94 |
| Total_rw_idle_cnt | 5778 |
| Total_timeout_cnt | 59 |
| Total_write_cnt | 518 |
| Total_write_with_AP | 98 |
| Write_cnt | 518 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 16430 |
| Interval_Tx_ha_wrrsp_cnt | 16528 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 16456 |
| Total_Rx_ha_dat_cnt | 6882904 |
| Total_Rx_ha_snp_cnt | 2544 |
| Total_Tx_ha_dat_cnt | 616 |
| Total_Tx_ha_rdrsp_cnt | 1928 |
| Total_Tx_ha_wrrsp_cnt | 6882904 |
| Total_Tx_noc_dat_cnt | 1928 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 6882904 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 7128233 |
| Cycle_CHI_Flit | 3564134 |
| Cycle_DAT_Flit | 1720712 |
| Cycle_REQ_Flit | 435627 |
| Cycle_RSP_Flit | 972059 |
| Cycle_SNP_Flit | 435736 |
| DAT_Flit | 3441399 |
| Period_CHI_LAT | 1884.14 |
| Period_DAT_LAT | 961.18 |
| Period_IN_CHI_BW | 46.44 |
| Period_IN_DAT_BW | 44.48 |
| Period_IN_RSP_BW | 1.96 |
| Period_OUT_CHI_BW | 54.84 |
| Period_OUT_DAT_BW | 52.48 |
| Period_OUT_RSP_BW | 2.36 |
| Period_RSP_LAT | 1233.86 |
| REQ_Flit | 871254 |
| RSP_Flit | 1944108 |
| SNP_Flit | 871472 |
| Total_CHI_LAT | 1980.19 |
| Total_DAT_LAT | 2015.96 |
| Total_IN_CHI_BW | 7704.05 |
| Total_IN_DAT_BW | 6402.05 |
| Total_IN_REQ_BW | 430.6 |
| Total_IN_RSP_BW | 440.81 |
| Total_IN_SNP_BW | 430.7 |
| Total_OUT_CHI_BW | 7704.05 |
| Total_OUT_DAT_BW | 6402.05 |
| Total_OUT_REQ_BW | 430.6 |
| Total_OUT_RSP_BW | 440.81 |
| Total_OUT_SNP_BW | 430.7 |
| Total_REQ_LAT | 1949.82 |
| Total_RSP_LAT | 1950.46 |
| Total_SNP_LAT | 1949.79 |

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 24170.432 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725639 |
| stimResponses | 1725639 |
| cocReadsIn | 1724919 |
| cocReadsOut | 1720852 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587456 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 2493.336 |
| cocAvgWriteResidencyNs | 4.983 |
| cocCoalesceSucc | 4067 |
| cocCoalesceFail | 16820 |
| cocSchdBufFull | 1159932 |
| cocLockTableFull | 627934 |
| cocTxReqBufFull | 20880 |
| cocIoStallCycles | 284226 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 408427 |
| cocBypassSchdFull | 907668 |
| cocReschedules | 236327 |
| haReadsIn | 2581044 |
| haWritesIn | 1148 |
| haTagHit | 973 |
| haTagMiss | 2580791 |
| haEvictions | 59402 |
| haDirtyWritebacks | 109 |
| haL2bRdBytes | 60864 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204352 |
| haDmcWrBytes | 20992 |
| haHbmRdReqs | 1720359 |
| haHbmWrReqs | 109 |
| haHbmRdBytes | 220204352 |
| haHbmWrBytes | 20992 |
| haHbmRowHit | 5202124 |
| haHbmRowMiss | 1679160 |
| haHbmRowConflict | 758 |
| haHbmAct | 1683535 |
| haHbmPre | 11637 |
| haHbmRd | 6881386 |
| haHbmWr | 656 |
| haHbmRef | 86045 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 115.802 |
| haHbmAvgWriteLatencyNs | 24.544 |
| haHbmDataCycles | 6882042 |
| haHbmActiveCycles | 7830819 |
| haHbmEfficiency | 0.8788 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 16 |
| haHbmAxiStallCycles | 20 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 1523 |
| haHbmTdmWakeStallCycles | 124011 |
| haHbmReadLatencyCount | 1720359 |
| haHbmMaxReadLatencyNs | 536.368 |
| haRxFull | 1475634 |
| haPqFull | 1104754 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 2707 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 470.35 |
| haAvgWriteLatencyNs | 205.643 |
| dio3dTransactions | 4304524 |
| dio3dFlitsIn_REQ | 860637 |
| dio3dFlitsIn_SNP | 860935 |
| dio3dFlitsIn_DAT | 3442036 |
| dio3dCbusyMarks | 1630292 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.414 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581484 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430313 |
| sllcFlitsIn_RSP | 860620 |
| sllcFlitsIn_DAT | 1720532 |
| sllcPldUtil | 0.4019 |
| sllcTxBlockedCycles | 194390 |
| averageSllcTransitCycles_REQ | 19.204 |
| averageSllcTransitCycles_RSP | 19.142 |
| averageSllcTransitCycles_DAT | 29.878 |
| maxSllcTransitCycles_DAT | 16530 |
| ringHops | 0 |
| topFlitInjections | 5173756 |
| topFlitEjections | 5173758 |
| topEjectFailures | 1975 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 1 |
| topEtagHits | 78 |
| topHighwayValidUtilAvg | 0.0744 |
| die0_EjectFailures | 862033 |
| die7_EjectFailures | 828532 |
| botEjectFailures | 1690565 |
| botDetourFlits | 214111 |
| botL1SwapEntries | 36117 |
| botL2SwapEntries | 3948 |
| botItagIssued | 7228 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1471 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 1043.2 | 2510.714 | 8858.4 | 10910.0 | 17723.2 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 11.369 | 32.4 | 65.2 | 259.2 |
| s2_coc_fwd_ns | 1723591 | 0.0 | 3.2 | 22.874 | 8.4 | 59.2 | 13330.8 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.45 | 21.942 | 40.58 | 47.53 | 56.12 |
| s5_ha_mem_ns | 1725639 | 9.45 | 587.14 | 614.711 | 1082.54 | 1483.96 | 2724.96 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.97 | 224.9 | 1828.62 | 8116.43 | 10220.76 | 13669.44 |
| s6a_bot_ret_ns | 1725639 | 6.14 | 218.87 | 1822.276 | 8110.08 | 10215.02 | 13663.84 |
| s6a_local_ns | 865160 | 6.14 | 51.42 | 1743.278 | 8080.38 | 10192.66 | 13221.17 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 237.41 | 1806.907 | 8046.44 | 10165.9 | 13501.35 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.6 | 37.04 | 78.217 | 259.74 | 776.79 | 10400.27 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.12 | 16.579 | 17.79 | 64.5 | 9190.68 |
| s6a_remote_ns | 860479 | 22.8 | 316.74 | 1901.703 | 8137.18 | 10241.04 | 13663.84 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.126 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.468 | 2.0 | 2.0 | 6.4 |
| s7_top_ret_ns | 1725639 | 2.0 | 6.8 | 7.047 | 10.8 | 12.0 | 22.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2298 | 339.61 | 167.99 | 28.41 | 54.25 |
| 4000 | 239447 | 363.21 | 208.23 | 86.99 | 223.06 |
| 6000 | 297078 | 1556.18 | 499.23 | 964.55 | 9174.23 |
| 8000 | 288439 | 2978.9 | 580.07 | 2313.72 | 9650.61 |
| 10000 | 299719 | 3446.45 | 631.61 | 2743.68 | 8722.15 |
| 12000 | 305187 | 3375.05 | 802.87 | 2508.24 | 7449.43 |
| 14000 | 265855 | 2987.22 | 912.56 | 2015.3 | 6272.91 |
| 16000 | 27016 | 2442.63 | 660.82 | 1709.05 | 5650.64 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 160 | 9092 | 8662.31 | 13663.84 |
| 0 | 31 | 9112 | 6997.84 | 12220.35 |
| 0 | 43 | 9192 | 7190.8 | 12098.22 |
| 7 | 167 | 9124 | 7022.07 | 12057.0 |
| 7 | 155 | 9148 | 7642.76 | 11997.46 |
| 0 | 12 | 9168 | 6473.9 | 11463.44 |
| 0 | 7 | 9096 | 6179.52 | 11350.32 |
| 0 | 36 | 9204 | 6301.45 | 11266.57 |
| 0 | 30 | 9204 | 2412.69 | 11150.42 |
| 7 | 143 | 9072 | 6174.7 | 11147.32 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 18 | 117449 | 1287 | 84696 | 384612 |
| 0 | 14 | 109278 | 1150 | 77126 | 385309 |
| 0 | 17 | 98166 | 2287 | 73959 | 422790 |
| 7 | 8 | 97189 | 35 | 79575 | 168748 |
| 7 | 18 | 96816 | 507 | 85994 | 301568 |
| 7 | 21 | 91025 | 166 | 78033 | 392005 |
| 7 | 23 | 90577 | 698 | 80013 | 423319 |
| 7 | 14 | 90317 | 2207 | 113754 | 303295 |
| 0 | 24 | 82783 | 1998 | 66539 | 303448 |
| 0 | 13 | 80092 | 2821 | 60790 | 408123 |
```

### REPORT_d07.md

```
## Cross-Simulator Counters

- Total simulated ns: Moon 13525.2 ns vs ESL 14224.4 ns (exit cycle 35561 @ 2.5 GHz, diff 4.92%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=354/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 388/1117926/22106/22098 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 550/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/22098 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 16.932 / 22.8

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 5368.08 |
| READ_NO_SNP | 1800 |
| READ_ONCE | 1564 |
| Total_delay_req_cnt_in_PQ | 520 |
| WRITE_NO_SNP_FULL | 737880 |
| bypass_bw | 6979.8 |
| coalesce_fail | 1040 |
| coalesce_rate | 122.7 |
| coalesce_succ | 5688 |
| hint_bypass | 1475760 |
| input_req_bank0 | 1160 |
| input_req_bank1 | 2204 |
| interval_bypass_bw | 6979.8 |
| interval_rx_Wr_bw | 6979.8 |
| rx_128B_Rd_req | 1440 |
| rx_256B_Wr_req | 737280 |
| rx_64B_Rd_req | 1924 |
| rx_64B_Wr_req | 600 |
| rx_Wr_bw | 6979.8 |
| rx_coalescable_req | 3364 |
| rx_dat_subchl_0 | 1473613 |
| rx_dat_subchl_1 | 1473479 |
| rx_req | 741244 |
| rx_req_subchl_0 | 741244 |
| rx_rsp_subchl_0 | 368968 |
| rx_rsp_subchl_1 | 368912 |
| send_rsp_no_credit | 4 |
| total_input_req | 3364 |
| total_processed_req_cnt | 520 |
| total_req | 3364 |
| tx_dat_subchl_0 | 1473603 |
| tx_dat_subchl_1 | 1473466 |
| tx_req_subchl_0 | 369227 |
| tx_rsp_subchl_0 | 738139 |
| tx_rsp_subchl_1 | 261 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 4423805 |
| pipeBufTxFlitCnt | 4423700 |
| rxBufRxFlitCnt | 4423869 |
| rxBufTxFlitCnt | 4423805 |
| txBufRxFlitCnt | 4423700 |
| txBufTxFlitCnt | 4423676 |

### hbmc

| Metric | Sum |
| --- | ---: |
| Active_cnt | 15914 |
| Asref_Block_Read_cnt | 140 |
| Bank_slot_Backpress_Level | 2256 |
| Cmd_Met_Asref_cnt | 868 |
| Gbuf_write | 128 |
| Pd_Block_Read_cnt | 136 |
| Read_cnt | 92 |
| Read_with_AP | 24 |
| Row_hit | 111322 |
| Row_hit_ratio | 330.77 |
| Row_miss | 15914 |
| Row_miss_ratio | 45.23 |
| Same_row_mask_read_cnt | 3 |
| Same_row_mask_write_cnt | 1124 |
| Total_Gbuf_read | 45 |
| Total_Gbuf_write | 15890 |
| Total_RW_switch_cnt | 376 |
| Total_access | 15935 |
| Total_act_cnt | 15914 |
| Total_bg_switch_cnt | 106893 |
| Total_cmd_valid | 15935 |
| Total_read_cnt | 92 |
| Total_read_with_AP | 24 |
| Total_row_hit | 111322 |
| Total_row_hit_ratio | 330.77 |
| Total_row_miss | 15914 |
| Total_row_miss_ratio | 45.23 |
| Total_write_cnt | 111230 |
| Total_write_with_AP | 15890 |
| Write_cnt | 111230 |
| Write_with_AP | 15890 |
| inhere_latency | 18800 |
| int_cmd2dfi_average_latency | 1037.01 |
| max_latency | 1968.77 |
| min_latency | 1642.51 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 393289 |
| Interval_Rx_ha_snp_cnt | 47727 |
| Interval_Tx_ha_dat_cnt | 47493 |
| Interval_Tx_ha_wrrsp_cnt | 393281 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 393448 |
| Total_Rx_ha_dat_cnt | 5609273 |
| Total_Rx_ha_snp_cnt | 123363 |
| Total_Tx_ha_dat_cnt | 121270 |
| Total_Tx_ha_rdrsp_cnt | 1298 |
| Total_Tx_ha_wrrsp_cnt | 5608122 |
| Total_Tx_noc_dat_cnt | 1298 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 5609269 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 1718918 |
| Cycle_CHI_Flit | 859752 |
| Cycle_DAT_Flit | 32836 |
| Cycle_REQ_Flit | 188393 |
| Cycle_RSP_Flit | 450131 |
| Cycle_SNP_Flit | 188392 |
| DAT_Flit | 65450 |
| Period_CHI_LAT | 1990.8 |
| Period_DAT_LAT | 1996.89 |
| Period_IN_CHI_BW | 509.37 |
| Period_IN_DAT_BW | 459.84 |
| Period_IN_RSP_BW | 49.5 |
| Period_OUT_CHI_BW | 594.68 |
| Period_OUT_DAT_BW | 530.88 |
| Period_OUT_REQ_BW | 0.09 |
| Period_OUT_RSP_BW | 63.67 |
| Period_REQ_LAT | 36 |
| Period_RSP_LAT | 1984.57 |
| REQ_Flit | 376785 |
| RSP_Flit | 899899 |
| SNP_Flit | 376784 |
| Total_CHI_LAT | 1921.94 |
| Total_DAT_LAT | 2011.02 |
| Total_IN_CHI_BW | 944.35 |
| Total_IN_DAT_BW | 158.32 |
| Total_IN_REQ_BW | 254.19 |
| Total_IN_RSP_BW | 277.66 |
| Total_IN_SNP_BW | 254.12 |
| Total_OUT_CHI_BW | 944.35 |
| Total_OUT_DAT_BW | 158.32 |
| Total_OUT_REQ_BW | 254.19 |
| Total_OUT_RSP_BW | 277.66 |
| Total_OUT_SNP_BW | 254.12 |
| Total_REQ_LAT | 1917.74 |
| Total_RSP_LAT | 1919.15 |

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 13525.2 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 741244 |
| stimResponses | 741244 |
| cocReadsIn | 3364 |
| cocReadsOut | 354 |
| cocWritesIn | 737880 |
| cocWritesOut | 737880 |
| cocReadBytesIn | 307456 |
| cocWriteBytesIn | 188782080 |
| cocAvgReadResidencyNs | 343.93 |
| cocAvgWriteResidencyNs | 2.041 |
| cocCoalesceSucc | 3010 |
| cocCoalesceFail | 1124 |
| cocSchdBufFull | 0 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38661 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 0 |
| cocReschedules | 1124 |
| haReadsIn | 388 |
| haWritesIn | 1117926 |
| haTagHit | 550 |
| haTagMiss | 737718 |
| haEvictions | 22106 |
| haDirtyWritebacks | 22098 |
| haL2bRdBytes | 5684672 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3712 |
| haDmcWrBytes | 5656512 |
| haHbmRdReqs | 44 |
| haHbmWrReqs | 22098 |
| haHbmRdBytes | 3712 |
| haHbmWrBytes | 5656512 |
| haHbmRowHit | 164680 |
| haHbmRowMiss | 12202 |
| haHbmRowConflict | 0 |
| haHbmAct | 12206 |
| haHbmPre | 11 |
| haHbmRd | 116 |
| haHbmWr | 176766 |
| haHbmRef | 60576 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 135.933 |
| haHbmAvgWriteLatencyNs | 44.441 |
| haHbmDataCycles | 176882 |
| haHbmActiveCycles | 973693 |
| haHbmEfficiency | 0.1817 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 127 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 6362 |
| haHbmTdmWakeStallCycles | 502587 |
| haHbmReadLatencyCount | 44 |
| haHbmMaxReadLatencyNs | 260.894 |
| haRxFull | 3824 |
| haPqFull | 0 |
| haLockFull | 78663 |
| haMergeFull | 722806 |
| haLockConflicts | 1331 |
| haPqPeak | 58 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 186.121 |
| haAvgWriteLatencyNs | 319.154 |
| dio3dTransactions | 2214668 |
| dio3dFlitsIn_REQ | 369129 |
| dio3dFlitsIn_SNP | 369105 |
| dio3dFlitsIn_DAT | 2950218 |
| dio3dCbusyMarks | 3310026 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771276 |
| sllcFlitsIn_REQ | 190016 |
| sllcFlitsIn_SNP | 190064 |
| sllcFlitsIn_RSP | 380080 |
| sllcFlitsIn_DAT | 44371 |
| sllcPldUtil | 0.0576 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.069 |
| maxSllcTransitCycles_DAT | 25 |
| ringHops | 0 |
| topFlitInjections | 4433643 |
| topFlitEjections | 4433648 |
| topEjectFailures | 5844 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 10 |
| topHighwayValidUtilAvg | 0.1144 |
| die0_EjectFailures | 3144 |
| die7_EjectFailures | 2980 |
| botEjectFailures | 6124 |
| botDetourFlits | 64154 |
| botL1SwapEntries | 80 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1245 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 16.932 | 22.8 | 46.0 | 1226.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739940 | 0.0 | 2.0 | 2.609 | 2.4 | 5.2 | 908.0 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.809 | 40.48 | 47.41 | 51.46 |
| s5_ha_mem_ns | 741244 | 9.45 | 330.27 | 342.703 | 628.28 | 798.42 | 1628.53 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.97 | 34.46 | 35.901 | 61.34 | 85.21 | 102.0 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.39 | 23.224 | 42.97 | 49.3 | 95.2 |
| s6a_local_ns | 740949 | 6.12 | 23.39 | 23.211 | 42.96 | 49.3 | 54.75 |
| s6a_rem_ha_to_sllc_ns | 295 | 5.0 | 15.57 | 18.233 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 295 | 5.6 | 21.5 | 26.965 | 52.39 | 55.06 | 55.06 |
| s6a_rem_sllc_transit_ns | 295 | 10.56 | 10.56 | 10.564 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 295 | 31.26 | 51.34 | 55.761 | 80.64 | 95.2 | 95.2 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.03 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.8 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2401 | 399.92 | 187.03 | 29.35 | 54.54 |
| 4000 | 178865 | 17.13 | 147.93 | 23.18 | 42.95 |
| 6000 | 180816 | 15.33 | 277.72 | 23.2 | 42.96 |
| 8000 | 180003 | 14.81 | 399.77 | 23.21 | 42.96 |
| 10000 | 180000 | 14.79 | 522.98 | 23.21 | 42.96 |
| 12000 | 18559 | 14.81 | 576.54 | 23.21 | 42.97 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 84.88 | 95.2 |
| 7 | 177 | 70 | 37.17 | 80.2 |
| 7 | 94 | 63 | 41.26 | 80.08 |
| 0 | 47 | 70 | 32.28 | 76.81 |
| 7 | 135 | 70 | 35.0 | 66.99 |
| 7 | 156 | 70 | 29.73 | 60.68 |
| 0 | 79 | 210 | 28.51 | 58.76 |
| 7 | 140 | 70 | 28.2 | 56.8 |
| 0 | 6 | 280 | 33.7 | 54.75 |
| 7 | 187 | 200 | 35.13 | 54.22 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 23 | 250 | 0 | 0 | 233732 |
| 0 | 19 | 222 | 0 | 0 | 217789 |
| 0 | 17 | 221 | 0 | 0 | 233432 |
| 0 | 21 | 218 | 0 | 0 | 234268 |
| 0 | 25 | 215 | 0 | 0 | 234124 |
| 7 | 19 | 212 | 0 | 0 | 230295 |
| 0 | 13 | 210 | 0 | 0 | 231467 |
| 7 | 21 | 209 | 2 | 36 | 222466 |
| 0 | 18 | 209 | 0 | 0 | 218738 |
| 7 | 27 | 209 | 0 | 0 | 202287 |
```

### REPORT_af01.md

```
## Cross-Simulator Counters

- Total simulated ns: Moon 18300.74 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 8.93%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423791/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635508/642579/58912/12891 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 854/1058734 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423417/12891 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 359.34 / 1289.2

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 7435.01 |
| READ_NO_SNP | 425160 |
| READ_ONCE | 1701 |
| Total_delay_req_cnt_in_PQ | 398039 |
| WRITE_NO_SNP_FULL | 424080 |
| bypass_bw | 109.6 |
| coalesce_fail | 1229310 |
| coalesce_rate | 2.68 |
| coalesce_succ | 5714 |
| doze_bypass | 7010 |
| full | 230900 |
| hint_bypass | 880144 |
| input_req_bank0 | 308279 |
| input_req_bank1 | 309233 |
| interval_bypass_bw | 109.4 |
| interval_rx_Wr_bw | 109.4 |
| rd_miss_or_uc | 406276 |
| rsc_cnfl_bypass | 19946 |
| rx_128B_Rd_req | 1440 |
| rx_256B_Rd_req | 423360 |
| rx_256B_Wr_req | 423360 |
| rx_64B_Rd_req | 2061 |
| rx_64B_Wr_req | 720 |
| rx_Wr_bw | 109.6 |
| rx_coalescable_req | 426861 |
| rx_dat_subchl_0 | 1694096 |
| rx_dat_subchl_1 | 1694338 |
| rx_req | 850941 |
| rx_req_subchl_0 | 850941 |
| rx_rsp_subchl_0 | 212020 |
| rx_rsp_subchl_1 | 212060 |
| send_dat_no_credit | 272558 |
| total_input_req | 617512 |
| total_processed_req_cnt | 398039 |
| total_req | 617512 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 5058637 |
| pipeBufTxFlitCnt | 5058637 |
| rxBufRxFlitCnt | 5058637 |
| rxBufTxFlitCnt | 5058637 |
| txBufRxFlitCnt | 5058637 |
| txBufTxFlitCnt | 5058637 |

### hbmc

| Metric | Sum |
| --- | ---: |
| Active_cnt | 432549 |
| Bank_slot_Backpress_Level | 2256 |
| Pd_Block_Read_cnt | 2512 |
| Read_cnt | 2963634 |
| Read_with_AP | 423392 |
| Row_hit | 3027641 |
| Row_hit_ratio | 330.5 |
| Row_miss | 432549 |
| Row_miss_ratio | 45.5 |
| Same_row_mask_read_cnt | 51035 |
| Same_row_mask_write_cnt | 305 |
| Total_Gbuf_lvl1 | 632 |
| Total_Gbuf_lvl2 | 4 |
| Total_Gbuf_read | 423420 |
| Total_Gbuf_write | 9157 |
| Total_Perf_rd_timeout_cnt | 4 |
| Total_Perf_wr_Timeout_cnt | 259 |
| Total_RW_switch_cnt | 2808 |
| Total_access | 432577 |
| Total_act_cnt | 432549 |
| Total_bg_switch_cnt | 3345984 |
| Total_bp | 3165 |
| Total_bp_ratio | 239.85 |
| Total_cmd_valid | 435742 |
| Total_dummy_timeout_cnt | 25 |
| Total_fast_timeout_cnt | 367 |
| Total_read_cnt | 2963634 |
| Total_read_with_AP | 423392 |
| Total_row_hit | 3027641 |
| Total_row_hit_ratio | 330.5 |
| Total_row_miss | 432549 |
| Total_row_miss_ratio | 45.5 |
| Total_rw_idle_cnt | 217341 |
| Total_timeout_cnt | 367 |
| Total_write_cnt | 64007 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 11121 |
| Interval_Rx_ha_snp_cnt | 93 |
| Interval_Tx_ha_dat_cnt | 96 |
| Interval_Tx_ha_wrrsp_cnt | 11175 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 11122 |
| Total_Rx_ha_dat_cnt | 6775408 |
| Total_Rx_ha_snp_cnt | 74692 |
| Total_Tx_ha_dat_cnt | 73164 |
| Total_Tx_ha_rdrsp_cnt | 1528 |
| Total_Tx_ha_wrrsp_cnt | 6775408 |
| Total_Tx_noc_dat_cnt | 1528 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 6775408 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 3619737 |
| Cycle_CHI_Flit | 1809871 |
| Cycle_DAT_Flit | 865574 |
| Cycle_REQ_Flit | 218618 |
| Cycle_RSP_Flit | 507018 |
| Cycle_SNP_Flit | 218661 |
| DAT_Flit | 1731148 |
| Period_CHI_LAT | 239.5 |
| Period_IN_CHI_BW | 0.16 |
| Period_IN_RSP_BW | 0.16 |
| Period_OUT_CHI_BW | 0.36 |
| Period_OUT_RSP_BW | 0.36 |
| Period_RSP_LAT | 239.5 |
| REQ_Flit | 437236 |
| RSP_Flit | 1014031 |
| SNP_Flit | 437322 |
| Total_CHI_LAT | 2253.24 |
| Total_DAT_LAT | 2342.43 |
| Total_IN_CHI_BW | 4452.34 |
| Total_IN_DAT_BW | 3693.14 |
| Total_IN_REQ_BW | 247.75 |
| Total_IN_RSP_BW | 263.69 |
| Total_IN_SNP_BW | 247.8 |
| Total_OUT_CHI_BW | 4452.34 |
| Total_OUT_DAT_BW | 3693.14 |
| Total_OUT_REQ_BW | 247.75 |
| Total_OUT_RSP_BW | 263.69 |
| Total_OUT_SNP_BW | 247.8 |
| Total_REQ_LAT | 2211.97 |
| Total_RSP_LAT | 2157.72 |
| Total_SNP_LAT | 2165.59 |

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 18300.74 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423791 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 668.346 |
| cocAvgWriteResidencyNs | 2.47 |
| cocCoalesceSucc | 3070 |
| cocCoalesceFail | 1037 |
| cocSchdBufFull | 39645 |
| cocLockTableFull | 148988 |
| cocTxReqBufFull | 61270 |
| cocIoStallCycles | 78320 |
| cocRateLimitStallCycles | 153344 |
| cocBypassLockFull | 50866 |
| cocBypassSchdFull | 5070 |
| cocReschedules | 99159 |
| haReadsIn | 635508 |
| haWritesIn | 642579 |
| haTagHit | 854 |
| haTagMiss | 1058734 |
| haEvictions | 58912 |
| haDirtyWritebacks | 12891 |
| haL2bRdBytes | 3326976 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384704 |
| haDmcWrBytes | 3294720 |
| haHbmRdReqs | 423417 |
| haHbmWrReqs | 12891 |
| haHbmRdBytes | 108384704 |
| haHbmWrBytes | 3294720 |
| haHbmRowHit | 3068757 |
| haHbmRowMiss | 418566 |
| haHbmRowConflict | 2659 |
| haHbmAct | 425883 |
| haHbmPre | 11011 |
| haHbmRd | 3387022 |
| haHbmWr | 102960 |
| haHbmRef | 72578 |
| haHbmWrDrains | 16 |
| haHbmAvgReadLatencyNs | 161.497 |
| haHbmAvgWriteLatencyNs | 32.156 |
| haHbmDataCycles | 3489982 |
| haHbmActiveCycles | 6096240 |
| haHbmEfficiency | 0.5725 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 200 |
| haHbmAxiStallCycles | 770864 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 3999 |
| haHbmTdmWakeStallCycles | 322323 |
| haHbmReadLatencyCount | 423417 |
| haHbmMaxReadLatencyNs | 606.352 |
| haRxFull | 118915 |
| haPqFull | 138 |
| haLockFull | 1139899 |
| haMergeFull | 326768 |
| haLockConflicts | 1744 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 17 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 367.073 |
| haAvgWriteLatencyNs | 773.9 |
| dio3dTransactions | 2331896 |
| dio3dFlitsIn_REQ | 423959 |
| dio3dFlitsIn_SNP | 423912 |
| dio3dFlitsIn_DAT | 3388175 |
| dio3dCbusyMarks | 2702588 |
| dio3dTxBlockedCycles | 272177 |
| averageDio3dTransitCycles_DAT | 11.74 |
| maxDio3dTransitCycles_DAT | 4861 |
| sllcTransactions | 1078592 |
| sllcFlitsIn_REQ | 215154 |
| sllcFlitsIn_SNP | 215062 |
| sllcFlitsIn_RSP | 430216 |
| sllcFlitsIn_DAT | 872509 |
| sllcPldUtil | 0.2687 |
| sllcTxBlockedCycles | 44365 |
| averageSllcTransitCycles_REQ | 19.117 |
| averageSllcTransitCycles_RSP | 19.082 |
| averageSllcTransitCycles_DAT | 25.867 |
| maxSllcTransitCycles_DAT | 14361 |
| ringHops | 0 |
| topFlitInjections | 4667533 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3168 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 16 |
| topEtagHits | 50 |
| topHighwayValidUtilAvg | 0.0888 |
| die0_EjectFailures | 340662 |
| die7_EjectFailures | 244200 |
| botEjectFailures | 584862 |
| botDetourFlits | 107406 |
| botL1SwapEntries | 13977 |
| botL2SwapEntries | 1150 |
| botItagIssued | 3881 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1234 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 156.0 | 359.34 | 1289.2 | 3967.6 | 10169.2 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.83 | 48.8 | 87.6 | 270.4 |
| s2_coc_fwd_ns | 849597 | 0.0 | 3.6 | 9.357 | 45.6 | 164.0 | 1044.4 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.812 | 40.48 | 47.4 | 52.42 |
| s5_ha_mem_ns | 850941 | 9.45 | 286.34 | 683.832 | 3121.39 | 4710.99 | 7676.13 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.97 | 78.49 | 189.912 | 755.64 | 1634.62 | 9758.16 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.85 | 103.294 | 449.39 | 1171.58 | 9751.76 |
| s6a_local_ns | 638943 | 6.12 | 25.36 | 55.235 | 152.9 | 825.5 | 5502.74 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 40.03 | 156.271 | 629.95 | 1504.54 | 8409.5 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.6 | 40.2 | 77.491 | 267.45 | 770.97 | 8417.63 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 11.12 | 14.377 | 16.68 | 32.25 | 7984.71 |
| s6a_remote_ns | 211998 | 26.14 | 103.54 | 248.139 | 869.73 | 1912.36 | 9751.76 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.141 | 5.2 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.78 | 3.6 | 4.0 | 6.8 |
| s7_top_ret_ns | 850941 | 2.0 | 8.0 | 8.013 | 14.0 | 18.4 | 96.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2280 | 349.81 | 164.84 | 29.06 | 54.67 |
| 4000 | 168860 | 504.8 | 306.98 | 119.83 | 409.91 |
| 6000 | 201990 | 248.72 | 416.75 | 130.58 | 672.89 |
| 8000 | 150410 | 414.62 | 1058.23 | 124.8 | 611.08 |
| 10000 | 193218 | 493.69 | 906.52 | 91.77 | 351.04 |
| 12000 | 129972 | 88.82 | 846.22 | 35.52 | 66.01 |
| 14000 | 3611 | 14.1 | 302.93 | 23.47 | 43.03 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 155 | 2252 | 274.75 | 9751.76 |
| 7 | 145 | 2252 | 258.85 | 9699.43 |
| 7 | 152 | 2252 | 190.32 | 9673.32 |
| 7 | 143 | 2252 | 416.88 | 9644.73 |
| 7 | 142 | 2252 | 326.69 | 9616.26 |
| 7 | 144 | 2252 | 261.69 | 9616.18 |
| 7 | 159 | 2252 | 200.75 | 9592.81 |
| 7 | 153 | 2252 | 179.71 | 9573.83 |
| 7 | 147 | 2252 | 229.87 | 9464.87 |
| 7 | 146 | 2252 | 236.32 | 8726.81 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 10 | 47710 | 814 | 115188 | 135944 |
| 0 | 9 | 41432 | 951 | 110090 | 142730 |
| 0 | 20 | 35475 | 215 | 78682 | 223767 |
| 0 | 19 | 27869 | 230 | 72249 | 262280 |
| 0 | 6 | 27541 | 810 | 86290 | 127467 |
| 0 | 5 | 27165 | 683 | 83162 | 128725 |
| 0 | 13 | 21470 | 342 | 58215 | 284440 |
| 0 | 24 | 20557 | 190 | 49265 | 223519 |
| 0 | 15 | 19336 | 227 | 62737 | 263868 |
| 7 | 8 | 19094 | 629 | 63079 | 141379 |
```

## 6. 待带出文件清单与 sanitize 结果

| 文件 | 字节数 |
| --- | ---: |
| SUMMARY_phase3.md | 1243 |
| ABLATION_r29.md | 5007 |
| REPORT_ll17.md | 17291 |
| DIFF_ll17.json | 41751 |
| REPORT_d07.md | 16858 |
| DIFF_d07.json | 40547 |
| REPORT_af01.md | 17170 |
| DIFF_af01.json | 41658 |
| **合计** | **181525** |

```
[SAFE TO EXPORT] 8 file(s), total=181525 bytes (< 921600)
```

没有文件被 `REMOVED_UNSAFE` 剔除，总大小 181525 字节，低于 900 KB（921600）。导出目录内不含原始 CSV、`*_meta.txt` 和原始日志。

---

**本轮结论（R29 采用新默认，对比 R28，数值为 Moon ns / 相对 ESL 偏差）**

| 用例 | R28 | R29 | 变化 |
| --- | --- | --- | --- |
| ll17 | 23642.0（+21.32%） | 24170.432（+24.03%） | 慢 2.2%，偏差扩大 2.7 个百分点 |
| d07 | 14002.8（−1.56%） | 13525.2（−4.92%） | 快 3.4%，偏差扩大到 −4.92%（由偏快转为过度偏快） |
| af01 | 17424.0（+3.71%） | 18300.74（+8.93%） | 慢 5.0%，偏差扩大 5.2 个百分点 |

- **ll17**：HA 侧的队列已不再满：haLockFull=0、haMergeFull=0，haHbmEff 0.8788 高于 R28 的 0.8495；但 COC 侧的 cocSchdBufFull 从 940338 升到 1159932，s6a Bot Mean 从 940 升到 1822，瓶颈转移到回程（s6a）。s6a 的 P95 为 8110，说明 6–10 μs 的尾部延迟在 R29 中并未改善。s6a 是 HBM 数据返回时经过底部环、再经 COC 返回的路径；新一轮调整应优先关注回程环的拥塞和 COC 的返回队列。
- **d07**：改为直接写 HBM 后，hbmWr 从 12854 变为 22098（写入次数分拆改变），haHbmWrQueuePeak 从 108 变为 127，haMergeFull 仍为 722806，haMergePeak=62（合并缓冲满且打满）；偏快主要来自写路径整体变短，需要把合并缓冲满后的排队延迟补回来。
- **af01**：读请求保持 423417，写回从 6909 升到 12891，haHbmAxiStall 从 683447 升到 770864，dio3dTxBlocked 从 241838 升到 272177，3DIO 返回路径再次变慢；这同样指向写回直接进入 HBM 后与读流量争抢 AXI。
- 三个用例中，R29 的直接写 HBM 改动使 d07 和 af01 的写路径行为发生变化，ll17 则因写极少（109 次）几乎不受写回影响，其变化来自锁表、合并缓冲不再满之后，把压力转移到了 s6a 回程。
