# Round 31 · Phase 3 Iter 24 执行报告

## 1. 执行状态

| Step | 内容 | 退出码 |
| --- | --- | --- |
| Step 1 | 公共初始化 + 重编译 + 用例/缓存与磁盘检查 | 0（108 条 rc=0 检查全部为 0） |
| Step 2 | 3 个 baseline 的 MoonSim/ESL 对比（ESL 复用缓存） | 0 |
| Step 3 | SUMMARY_phase3.md 汇总 | 0 |
| Step 4 | 消融实验 `af01:hbm_q512`（前台串行） | 0 |
| Step 5 | ABLATION_r31.md 生成 | 0 |
| Step 6 | 导出目录 + sanitize 校验 | 0 |

- `SRC_HASH`（前 12 位）：`1eceef2aa765`
- `df` Avail：`688G`（共 1007G，已用 269G，Use 29%）
- 缓存检查：`case=ll17 found=yes`、`case=d07 found=yes`、`case=af01 found=yes`
- 导出校验：`[SAFE TO EXPORT] 10 file(s), total=241064 bytes (< 921600)`，`SANITIZE_RC=0`
- Step 1 编译仅有若干 `-Wunused-*` 警告（`Bridge.cpp` 的未使用函数、`TNetworkInterfaceBase.h` 的未用参数），不影响退出码。
- Step 5 的合规自检为 `semicolons=0`、`na=0`（`STEP5_RC=0`）。

## 2. CASE_STATUS / ABL_STATUS 原文

```
CASE_STATUS case=ll17 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=48720 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=35561 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=42001 esl_rc=0 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=hbm_q512 moon_rc=0 diff_rc=0 reused=0
```

## 3. SUMMARY_phase3.md 全文

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 27140.8 (1) | 2245.186 / 11864.0 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13672.8 (1) | 16.94 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 18675.2 (1) | 727.314 / 1200.8 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635518/641713/58912/11088 | 846925.2 vs 846926.0 | 11196.0 vs 9336.5 | 423417/11088 vs 423420/9157 | 869047 vs 865574 | 158811/1279151 |
| d07 | 388/1117936/22106/22098 | 737451.2 vs 701159.1 | 22205.0 vs 15321.0 | 44/22098 vs 45/15890 | 44411 vs 32836 | 0/0 |
| ll17 | 2581048/1148/59201/110 | 860362.0 vs 860363.0 | 239.8 vs 318.0 | 1720359/110 vs 1720363/98 | 1720532 vs 1720712 | 0/0 |
```

## 4. ABLATION_r31.md 全文

```markdown
# Round 31 Phase 3 HBM Queue Depth Sweep (SLLC stream default + COC ioPortId subchannel)

Variant overrides: hbm_q512 uses hbm.rd_queue_depth=512 hbm.wr_queue_depth=512 hbm.wr_drain_high=384 hbm.wr_drain_low=128

Baseline uses txPldPackMode=2 (multi-lane continuous stream, 1-lane whole-flit) and Coc ioSubChannel aligned to daw.ioPortId, keeping R29 HA/COC defaults unchanged.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18675.2 | 19488.0 | 701.2/727.314/1200.8/4129.6 | 17.2/1870.0 | 597.7/617.074/1063.07/2711.05 | 47.683/91.48/421.55 | 471.884 | 107.6 | 115.716 | 20.0 | 0.8915 | 6882050 | 7719265 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 705 | 5202370 | 1678975 | 1683355 | 11723 | 79226 | 1720359 | 110 | 59201 | 110 | 256 | 16 | 20 | 443 | 34461 | 1483625 | 1108573 | 0 | 0 | 88 | 90 | 5 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 121 | 98 | 0 | 0 | 0.5201 | 19.433 | 28 | 0 | 860620 | 709.152 | 315262 | 1159920 | 162832 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13672.8 | 14224.4 | 14.8/16.94/22.8/1226.0 | 2.4/902.4 | 340.82/354.569/706.12/1878.72 | 23.232/42.97/209.94 | 186.039 | 327.246 | 136.034 | 46.249 | 0.1821 | 176876 | 971379 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 165031 | 11845 | 11857 | 20 | 60648 | 44 | 22098 | 22106 | 22098 | 8 | 133 | 0 | 6257 | 486140 | 4920 | 0 | 177585 | 722538 | 71 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 12290 | 29 | 0 | 0 | 0.057 | 19.032 | 21 | 0 | 380090 | 345.827 | 1124 | 0 | 0 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 27140.8 | 16800.4 | 174.0/2245.186/11864.0/17780.0 | 45.6/977.6 | 5404.32/5627.323/13201.1/16417.01 | 304.028/2019.16/17275.26 | 2628.554 | 5279.719 | 158.311 | 35.209 | 0.4007 | 3475562 | 8674136 |
| hbm_q512 | 25500.0 | 16800.4 | 173.2/1835.021/10565.2/16435.6 | 45.6/1037.2 | 3503.91/4593.636/11646.53/15038.69 | 248.805/1573.18/16052.34 | 2151.423 | 4340.599 | 159.332 | 35.966 | 0.4261 | 3475928 | 8156690 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1991 | 3054862 | 418709 | 424640 | 9980 | 113716 | 423417 | 11088 | 58912 | 11088 | 256 | 194 | 768994 | 7986 | 644026 | 506531 | 2469 | 3988615 | 404222 | 88 | 192 | 62 |
| hbm_q512 | 2408 | 3056705 | 416815 | 423619 | 10864 | 105098 | 423418 | 11134 | 58912 | 11134 | 477 | 208 | 0 | 7687 | 616568 | 490201 | 936 | 3810070 | 404361 | 88 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 2339201 | 20112 | 16749 | 158811 | 0.1805 | 32.029 | 27940 | 1279151 | 429350 | 4428.598 | 107340 | 310395 | 33732 |
| hbm_q512 | 1/0/0 | 1941125 | 19519 | 9403 | 137970 | 0.1921 | 30.226 | 27223 | 1102024 | 429367 | 3610.86 | 105004 | 292664 | 33469 |
```

## 5. REPORT 关键段

### === REPORT_ll17.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 18675.2 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 4.17%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1720856/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581048/1148/59201/110 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 977/2580791 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720359/110 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 727.314 / 1200.8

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
| simulatedNs | 18675.2 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725639 |
| stimResponses | 1725639 |
| cocReadsIn | 1724919 |
| cocReadsOut | 1720856 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587456 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 709.152 |
| cocAvgWriteResidencyNs | 5.966 |
| cocCoalesceSucc | 4063 |
| cocCoalesceFail | 62432 |
| cocSchdBufFull | 162832 |
| cocLockTableFull | 1159920 |
| cocTxReqBufFull | 25043 |
| cocIoStallCycles | 274771 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 907090 |
| cocBypassSchdFull | 97952 |
| cocReschedules | 315262 |
| haReadsIn | 2581048 |
| haWritesIn | 1148 |
| haTagHit | 977 |
| haTagMiss | 2580791 |
| haEvictions | 59201 |
| haDirtyWritebacks | 110 |
| haL2bRdBytes | 61376 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204352 |
| haDmcWrBytes | 21248 |
| haHbmRdReqs | 1720359 |
| haHbmWrReqs | 110 |
| haHbmRdBytes | 220204352 |
| haHbmWrBytes | 21248 |
| haHbmRowHit | 5202370 |
| haHbmRowMiss | 1678975 |
| haHbmRowConflict | 705 |
| haHbmAct | 1683355 |
| haHbmPre | 11723 |
| haHbmRd | 6881386 |
| haHbmWr | 664 |
| haHbmRef | 79226 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 115.716 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haHbmDataCycles | 6882050 |
| haHbmActiveCycles | 7719265 |
| haHbmEfficiency | 0.8915 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 16 |
| haHbmAxiStallCycles | 20 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 443 |
| haHbmTdmWakeStallCycles | 34461 |
| haHbmReadLatencyCount | 1720359 |
| haHbmMaxReadLatencyNs | 515.947 |
| haRxFull | 1483625 |
| haPqFull | 1108573 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 2311 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 471.884 |
| haAvgWriteLatencyNs | 107.6 |
| dio3dTransactions | 4304536 |
| dio3dFlitsIn_REQ | 860636 |
| dio3dFlitsIn_SNP | 860940 |
| dio3dFlitsIn_DAT | 3442040 |
| dio3dCbusyMarks | 2179434 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.755 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581484 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430313 |
| sllcFlitsIn_RSP | 860620 |
| sllcFlitsIn_DAT | 1720532 |
| sllcPldUtil | 0.5201 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.05 |
| averageSllcTransitCycles_RSP | 19.03 |
| averageSllcTransitCycles_DAT | 19.433 |
| maxSllcTransitCycles_DAT | 28 |
| ringHops | 0 |
| topFlitInjections | 5173752 |
| topFlitEjections | 5173758 |
| topEjectFailures | 1966 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 4 |
| topEtagHits | 61 |
| topHighwayValidUtilAvg | 0.0964 |
| die0_EjectFailures | 90 |
| die7_EjectFailures | 31 |
| botEjectFailures | 121 |
| botDetourFlits | 213987 |
| botL1SwapEntries | 98 |
| botL2SwapEntries | 0 |
| botItagIssued | 69 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.152 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 701.2 | 727.314 | 1200.8 | 1696.0 | 4129.6 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 11.12 | 31.6 | 63.6 | 242.4 |
| s2_coc_fwd_ns | 1723599 | 0.0 | 3.6 | 11.493 | 17.2 | 248.0 | 1870.0 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.45 | 21.943 | 40.58 | 47.52 | 57.26 |
| s5_ha_mem_ns | 1725639 | 9.45 | 597.7 | 617.074 | 1063.07 | 1426.69 | 2711.05 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.97 | 51.18 | 53.449 | 97.22 | 109.33 | 427.15 |
| s6a_bot_ret_ns | 1725639 | 6.14 | 45.38 | 47.683 | 91.48 | 103.62 | 421.55 |
| s6a_local_ns | 865160 | 6.14 | 27.86 | 28.077 | 48.96 | 60.23 | 421.55 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 26.13 | 24.375 | 39.48 | 50.04 | 324.71 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.6 | 33.53 | 32.244 | 55.22 | 57.97 | 94.72 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 10.57 | 10.776 | 11.12 | 12.23 | 15.57 |
| s6a_remote_ns | 860479 | 22.8 | 66.9 | 67.396 | 95.2 | 106.45 | 366.12 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.246 | 5.2 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.51 | 2.0 | 2.0 | 6.4 |
| s7_top_ret_ns | 1725639 | 2.0 | 7.2 | 7.336 | 11.2 | 12.8 | 200.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2298 | 339.61 | 167.99 | 28.41 | 54.25 |
| 4000 | 239447 | 323.66 | 208.36 | 47.54 | 91.76 |
| 6000 | 297078 | 608.36 | 505.54 | 48.12 | 91.92 |
| 8000 | 288439 | 694.24 | 591.87 | 47.64 | 91.44 |
| 10000 | 299719 | 746.84 | 638.5 | 47.58 | 91.38 |
| 12000 | 305187 | 915.79 | 801.81 | 47.64 | 91.3 |
| 14000 | 265855 | 1020.88 | 904.49 | 47.66 | 91.35 |
| 16000 | 27016 | 774.95 | 630.09 | 48.48 | 92.48 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 72 | 9148 | 67.8 | 421.55 |
| 0 | 30 | 9204 | 56.51 | 326.74 |
| 0 | 48 | 9178 | 69.51 | 278.74 |
| 0 | 10 | 9088 | 49.09 | 226.03 |
| 7 | 136 | 9116 | 44.73 | 213.66 |
| 0 | 9 | 9184 | 48.42 | 208.03 |
| 0 | 6 | 9468 | 46.95 | 199.94 |
| 0 | 8 | 9180 | 44.94 | 193.29 |
| 7 | 159 | 9092 | 50.16 | 191.36 |
| 0 | 7 | 9096 | 46.11 | 186.53 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 8 | 68 | 23 | 1189 | 175259 |
| 7 | 8 | 15 | 24 | 809 | 168867 |
| 7 | 9 | 15 | 18 | 598 | 165643 |
| 0 | 9 | 13 | 22 | 537 | 173962 |
| 0 | 21 | 5 | 3 | 22 | 416981 |
| 0 | 17 | 2 | 1 | 6 | 416668 |
| 7 | 19 | 1 | 4 | 37 | 418223 |
| 0 | 20 | 1 | 1 | 7 | 294941 |
| 0 | 25 | 1 | 0 | 0 | 420137 |
```

### === REPORT_d07.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 13672.8 ns vs ESL 14224.4 ns (exit cycle 35561 @ 2.5 GHz, diff 3.88%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=354/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 388/1117936/22106/22098 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 550/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/22098 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 16.94 / 22.8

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
| simulatedNs | 13672.8 |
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
| cocAvgReadResidencyNs | 345.827 |
| cocAvgWriteResidencyNs | 2.041 |
| cocCoalesceSucc | 3010 |
| cocCoalesceFail | 1124 |
| cocSchdBufFull | 0 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38663 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 0 |
| cocReschedules | 1124 |
| haReadsIn | 388 |
| haWritesIn | 1117936 |
| haTagHit | 550 |
| haTagMiss | 737718 |
| haEvictions | 22106 |
| haDirtyWritebacks | 22098 |
| haL2bRdBytes | 5684480 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3712 |
| haDmcWrBytes | 5656320 |
| haHbmRdReqs | 44 |
| haHbmWrReqs | 22098 |
| haHbmRdBytes | 3712 |
| haHbmWrBytes | 5656320 |
| haHbmRowHit | 165031 |
| haHbmRowMiss | 11845 |
| haHbmRowConflict | 0 |
| haHbmAct | 11857 |
| haHbmPre | 20 |
| haHbmRd | 116 |
| haHbmWr | 176760 |
| haHbmRef | 60648 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 136.034 |
| haHbmAvgWriteLatencyNs | 46.249 |
| haHbmDataCycles | 176876 |
| haHbmActiveCycles | 971379 |
| haHbmEfficiency | 0.1821 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 133 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 6257 |
| haHbmTdmWakeStallCycles | 486140 |
| haHbmReadLatencyCount | 44 |
| haHbmMaxReadLatencyNs | 260.574 |
| haRxFull | 4920 |
| haPqFull | 0 |
| haLockFull | 177585 |
| haMergeFull | 722538 |
| haLockConflicts | 1333 |
| haPqPeak | 71 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 186.039 |
| haAvgWriteLatencyNs | 327.246 |
| dio3dTransactions | 2214668 |
| dio3dFlitsIn_REQ | 369129 |
| dio3dFlitsIn_SNP | 369105 |
| dio3dFlitsIn_DAT | 2950218 |
| dio3dCbusyMarks | 3343969 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771306 |
| sllcFlitsIn_REQ | 190019 |
| sllcFlitsIn_SNP | 190071 |
| sllcFlitsIn_RSP | 380090 |
| sllcFlitsIn_DAT | 44411 |
| sllcPldUtil | 0.057 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.0 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 19.032 |
| maxSllcTransitCycles_DAT | 21 |
| ringHops | 0 |
| topFlitInjections | 4433644 |
| topFlitEjections | 4433648 |
| topEjectFailures | 5836 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 10 |
| topHighwayValidUtilAvg | 0.1132 |
| die0_EjectFailures | 5581 |
| die7_EjectFailures | 6709 |
| botEjectFailures | 12290 |
| botDetourFlits | 64110 |
| botL1SwapEntries | 29 |
| botL2SwapEntries | 0 |
| botItagIssued | 69 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1066 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 16.94 | 22.8 | 46.0 | 1226.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739940 | 0.0 | 2.0 | 2.609 | 2.4 | 5.2 | 902.4 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.807 | 40.48 | 47.4 | 51.48 |
| s5_ha_mem_ns | 741244 | 9.45 | 340.82 | 354.569 | 706.12 | 947.98 | 1878.72 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.97 | 34.49 | 37.901 | 63.36 | 201.32 | 218.34 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.39 | 23.232 | 42.97 | 49.31 | 209.94 |
| s6a_local_ns | 740949 | 6.12 | 23.39 | 23.219 | 42.96 | 49.3 | 209.94 |
| s6a_rem_ha_to_sllc_ns | 295 | 5.0 | 15.57 | 18.152 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 295 | 5.6 | 21.5 | 26.906 | 51.99 | 54.66 | 54.66 |
| s6a_rem_sllc_transit_ns | 295 | 10.56 | 10.56 | 10.563 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 295 | 31.17 | 51.34 | 55.621 | 80.64 | 94.8 | 94.8 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.029 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.8 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2401 | 399.83 | 186.99 | 29.31 | 54.54 |
| 4000 | 178865 | 17.13 | 148.51 | 23.18 | 42.95 |
| 6000 | 180816 | 15.36 | 286.45 | 23.24 | 42.97 |
| 8000 | 180003 | 14.81 | 414.92 | 23.21 | 42.96 |
| 10000 | 180000 | 14.79 | 545.39 | 23.21 | 42.96 |
| 12000 | 18559 | 14.81 | 595.51 | 23.2 | 42.99 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 149 | 50 | 57.27 | 209.94 |
| 7 | 119 | 110 | 55.21 | 209.32 |
| 0 | 63 | 130 | 38.11 | 195.32 |
| 0 | 92 | 18 | 84.13 | 94.8 |
| 7 | 177 | 70 | 37.17 | 80.2 |
| 7 | 94 | 63 | 40.8 | 79.68 |
| 0 | 47 | 70 | 36.44 | 76.98 |
| 7 | 135 | 70 | 35.0 | 66.99 |
| 7 | 156 | 70 | 29.73 | 60.68 |
| 0 | 79 | 210 | 28.51 | 58.76 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 19 | 561 | 0 | 0 | 210814 |
| 7 | 21 | 509 | 2 | 752 | 198978 |
| 7 | 23 | 499 | 0 | 0 | 210185 |
| 7 | 20 | 483 | 0 | 0 | 198095 |
| 7 | 17 | 448 | 1 | 3615 | 199842 |
| 7 | 25 | 448 | 0 | 0 | 198259 |
| 7 | 24 | 443 | 0 | 0 | 197408 |
| 7 | 15 | 429 | 0 | 0 | 210747 |
| 7 | 27 | 418 | 0 | 0 | 178793 |
| 0 | 14 | 414 | 0 | 0 | 198423 |
```

### === REPORT_af01.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 27140.8 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 61.55%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423801/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635518/641713/58912/11088 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 864/1058734 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423417/11088 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2245.186 / 11864.0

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
| simulatedNs | 27140.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423801 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 4428.598 |
| cocAvgWriteResidencyNs | 2.442 |
| cocCoalesceSucc | 3060 |
| cocCoalesceFail | 1032 |
| cocSchdBufFull | 33732 |
| cocLockTableFull | 310395 |
| cocTxReqBufFull | 63649 |
| cocIoStallCycles | 76687 |
| cocRateLimitStallCycles | 153540 |
| cocBypassLockFull | 204087 |
| cocBypassSchdFull | 4210 |
| cocReschedules | 107340 |
| haReadsIn | 635518 |
| haWritesIn | 641713 |
| haTagHit | 864 |
| haTagMiss | 1058734 |
| haEvictions | 58912 |
| haDirtyWritebacks | 11088 |
| haL2bRdBytes | 2866176 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384704 |
| haDmcWrBytes | 2833280 |
| haHbmRdReqs | 423417 |
| haHbmWrReqs | 11088 |
| haHbmRdBytes | 108384704 |
| haHbmWrBytes | 2833280 |
| haHbmRowHit | 3054862 |
| haHbmRowMiss | 418709 |
| haHbmRowConflict | 1991 |
| haHbmAct | 424640 |
| haHbmPre | 9980 |
| haHbmRd | 3387022 |
| haHbmWr | 88540 |
| haHbmRef | 113716 |
| haHbmWrDrains | 2 |
| haHbmAvgReadLatencyNs | 158.311 |
| haHbmAvgWriteLatencyNs | 35.209 |
| haHbmDataCycles | 3475562 |
| haHbmActiveCycles | 8674136 |
| haHbmEfficiency | 0.4007 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 194 |
| haHbmAxiStallCycles | 768994 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 7986 |
| haHbmTdmWakeStallCycles | 644026 |
| haHbmReadLatencyCount | 423417 |
| haHbmMaxReadLatencyNs | 599.452 |
| haRxFull | 506531 |
| haPqFull | 2469 |
| haLockFull | 3988615 |
| haMergeFull | 404222 |
| haLockConflicts | 1843 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 18 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 2628.554 |
| haAvgWriteLatencyNs | 5279.719 |
| dio3dTransactions | 2331926 |
| dio3dFlitsIn_REQ | 423970 |
| dio3dFlitsIn_SNP | 423911 |
| dio3dFlitsIn_DAT | 3388185 |
| dio3dCbusyMarks | 2497534 |
| dio3dTxBlockedCycles | 1279151 |
| averageDio3dTransitCycles_DAT | 16.091 |
| maxDio3dTransitCycles_DAT | 10505 |
| sllcTransactions | 1075994 |
| sllcFlitsIn_REQ | 214713 |
| sllcFlitsIn_SNP | 214637 |
| sllcFlitsIn_RSP | 429350 |
| sllcFlitsIn_DAT | 869047 |
| sllcPldUtil | 0.1805 |
| sllcTxBlockedCycles | 158811 |
| averageSllcTransitCycles_REQ | 19.006 |
| averageSllcTransitCycles_RSP | 19.004 |
| averageSllcTransitCycles_DAT | 32.029 |
| maxSllcTransitCycles_DAT | 27940 |
| ringHops | 0 |
| topFlitInjections | 4667535 |
| topFlitEjections | 4667562 |
| topEjectFailures | 2640 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 17 |
| topEtagHits | 32 |
| topHighwayValidUtilAvg | 0.0598 |
| die0_EjectFailures | 1063504 |
| die7_EjectFailures | 1275697 |
| botEjectFailures | 2339201 |
| botDetourFlits | 107024 |
| botL1SwapEntries | 20112 |
| botL2SwapEntries | 16749 |
| botItagIssued | 9163 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.097 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 174.0 | 2245.186 | 11864.0 | 13364.0 | 17780.0 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.735 | 48.4 | 85.6 | 224.4 |
| s2_coc_fwd_ns | 849602 | 0.0 | 3.6 | 9.387 | 45.6 | 163.2 | 977.6 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.34 | 21.76 | 40.44 | 47.34 | 53.74 |
| s5_ha_mem_ns | 850941 | 9.45 | 5404.32 | 5627.323 | 13201.1 | 14498.25 | 16417.01 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.97 | 74.75 | 589.947 | 4104.43 | 7075.21 | 17281.66 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.7 | 304.028 | 2019.16 | 5875.29 | 17275.26 |
| s6a_local_ns | 638943 | 6.12 | 25.34 | 180.225 | 591.42 | 4682.45 | 12612.6 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 31.14 | 519.447 | 3973.73 | 6857.71 | 16935.21 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.6 | 39.64 | 139.782 | 575.78 | 2156.48 | 16256.42 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 17.929 | 13.34 | 110.64 | 15534.64 |
| s6a_remote_ns | 211998 | 26.14 | 84.68 | 677.158 | 4615.04 | 7715.75 | 17275.26 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.108 | 4.8 | 6.8 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.683 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.698 | 12.8 | 17.2 | 144.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2280 | 349.64 | 164.84 | 28.88 | 54.67 |
| 4000 | 168860 | 518.24 | 314.08 | 133.41 | 346.64 |
| 6000 | 201990 | 951.89 | 3236.41 | 410.02 | 2855.82 |
| 8000 | 150410 | 3784.1 | 7911.85 | 438.9 | 3658.72 |
| 10000 | 193218 | 4680.64 | 8496.93 | 400.24 | 3134.92 |
| 12000 | 129972 | 1201.72 | 9360.59 | 75.75 | 79.35 |
| 14000 | 3611 | 14.1 | 9101.1 | 23.5 | 43.04 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 139 | 2252 | 2826.08 | 17275.26 |
| 7 | 136 | 2252 | 1323.46 | 17268.52 |
| 7 | 137 | 2252 | 1007.32 | 17158.92 |
| 7 | 140 | 2322 | 1966.12 | 17157.7 |
| 7 | 125 | 2252 | 1091.76 | 17075.52 |
| 7 | 138 | 2252 | 1680.45 | 16967.1 |
| 7 | 124 | 2252 | 2263.33 | 16948.16 |
| 7 | 127 | 2252 | 1064.02 | 16849.35 |
| 7 | 128 | 2252 | 1176.91 | 16840.36 |
| 7 | 118 | 2252 | 1490.39 | 16783.64 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 18 | 128104 | 635 | 168234 | 207711 |
| 7 | 16 | 127911 | 984 | 159722 | 249460 |
| 0 | 12 | 125352 | 1642 | 172812 | 267722 |
| 0 | 11 | 120412 | 958 | 166780 | 131031 |
| 0 | 21 | 107969 | 322 | 199469 | 269067 |
| 7 | 12 | 101206 | 1007 | 116888 | 286977 |
| 0 | 8 | 95844 | 1008 | 212404 | 133041 |
| 7 | 11 | 89257 | 725 | 137732 | 142185 |
| 0 | 4 | 88342 | 611 | 172663 | 115007 |
| 0 | 7 | 87524 | 834 | 177215 | 116428 |
```

### === REPORT_af01_hbm_q512.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 25500.0 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 51.78%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423789/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635506/641730/58912/11134 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 851/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/11134 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1835.021 / 10565.2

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
| simulatedNs | 25500.0 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423789 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 3610.86 |
| cocAvgWriteResidencyNs | 2.432 |
| cocCoalesceSucc | 3072 |
| cocCoalesceFail | 1034 |
| cocSchdBufFull | 33469 |
| cocLockTableFull | 292664 |
| cocTxReqBufFull | 63322 |
| cocIoStallCycles | 76454 |
| cocRateLimitStallCycles | 153137 |
| cocBypassLockFull | 188694 |
| cocBypassSchdFull | 4197 |
| cocReschedules | 105004 |
| haReadsIn | 635506 |
| haWritesIn | 641730 |
| haTagHit | 851 |
| haTagMiss | 1058735 |
| haEvictions | 58912 |
| haDirtyWritebacks | 11134 |
| haL2bRdBytes | 2876992 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 2844928 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 11134 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 2844928 |
| haHbmRowHit | 3056705 |
| haHbmRowMiss | 416815 |
| haHbmRowConflict | 2408 |
| haHbmAct | 423619 |
| haHbmPre | 10864 |
| haHbmRd | 3387024 |
| haHbmWr | 88904 |
| haHbmRef | 105098 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 159.332 |
| haHbmAvgWriteLatencyNs | 35.966 |
| haHbmDataCycles | 3475928 |
| haHbmActiveCycles | 8156690 |
| haHbmEfficiency | 0.4261 |
| haHbmRdQueuePeak | 477 |
| haHbmWrQueuePeak | 208 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 7687 |
| haHbmTdmWakeStallCycles | 616568 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 594.893 |
| haRxFull | 3988615 |
| haPqFull | 936 |
| haLockFull | 3810070 |
| haMergeFull | 404361 |
| haLockConflicts | 1722 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 11 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 2151.423 |
| haAvgWriteLatencyNs | 4340.599 |
| dio3dTransactions | 2331890 |
| dio3dFlitsIn_REQ | 423957 |
| dio3dFlitsIn_SNP | 423912 |
| dio3dFlitsIn_DAT | 3388173 |
| dio3dCbusyMarks | 2501456 |
| dio3dTxBlockedCycles | 1102024 |
| averageDio3dTransitCycles_DAT | 15.295 |
| maxDio3dTransitCycles_DAT | 19471 |
| sllcTransactions | 1076045 |
| sllcFlitsIn_REQ | 214722 |
| sllcFlitsIn_SNP | 214645 |
| sllcFlitsIn_RSP | 429367 |
| sllcFlitsIn_DAT | 869113 |
| sllcPldUtil | 0.1921 |
| sllcTxBlockedCycles | 137970 |
| averageSllcTransitCycles_REQ | 19.007 |
| averageSllcTransitCycles_RSP | 19.004 |
| averageSllcTransitCycles_DAT | 30.226 |
| maxSllcTransitCycles_DAT | 27223 |
| ringHops | 0 |
| topFlitInjections | 4667535 |
| topFlitEjections | 4667562 |
| topEjectFailures | 2878 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 18 |
| topEtagHits | 45 |
| topHighwayValidUtilAvg | 0.0637 |
| die0_EjectFailures | 828210 |
| die7_EjectFailures | 1112915 |
| botEjectFailures | 1941125 |
| botDetourFlits | 106982 |
| botL1SwapEntries | 19519 |
| botL2SwapEntries | 9403 |
| botItagIssued | 8293 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.099 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 173.2 | 1835.021 | 10565.2 | 11686.4 | 16435.6 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.774 | 48.4 | 86.4 | 258.0 |
| s2_coc_fwd_ns | 849595 | 0.0 | 3.6 | 9.377 | 45.6 | 1037.2 | 1037.2 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.34 | 21.765 | 40.44 | 47.35 | 53.48 |
| s5_ha_mem_ns | 850941 | 9.45 | 3503.91 | 4593.636 | 11646.53 | 12548.92 | 15038.69 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.97 | 74.53 | 479.85 | 3070.38 | 5717.82 | 16059.14 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.76 | 248.805 | 1573.18 | 4652.44 | 16052.34 |
| s6a_local_ns | 638943 | 6.12 | 25.37 | 146.253 | 535.66 | 3552.31 | 10610.46 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 31.69 | 415.949 | 2980.16 | 5761.27 | 15790.4 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.6 | 39.7 | 125.015 | 525.73 | 1820.72 | 15593.2 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 16.924 | 13.9 | 111.2 | 15135.99 |
| s6a_remote_ns | 211998 | 26.14 | 84.62 | 557.888 | 3503.97 | 6453.74 | 16052.34 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.106 | 4.8 | 6.8 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.68 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.705 | 12.8 | 17.2 | 123.2 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2280 | 349.64 | 164.85 | 28.87 | 54.67 |
| 4000 | 168860 | 525.73 | 315.45 | 140.86 | 407.58 |
| 6000 | 201990 | 743.22 | 2647.21 | 289.9 | 1911.85 |
| 8000 | 150410 | 3036.68 | 6500.89 | 371.07 | 3016.93 |
| 10000 | 193218 | 3808.87 | 6895.83 | 335.59 | 2615.78 |
| 12000 | 129972 | 991.81 | 7567.75 | 65.8 | 74.34 |
| 14000 | 3611 | 14.1 | 7383.22 | 23.49 | 43.09 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 136 | 2252 | 1945.6 | 16052.34 |
| 7 | 133 | 2252 | 924.93 | 15974.22 |
| 7 | 137 | 2252 | 724.16 | 15867.86 |
| 7 | 132 | 2252 | 825.97 | 15846.66 |
| 7 | 138 | 2252 | 706.55 | 15807.7 |
| 7 | 134 | 2252 | 656.0 | 15677.6 |
| 7 | 129 | 2252 | 757.23 | 15633.79 |
| 7 | 141 | 2252 | 877.3 | 15628.15 |
| 7 | 125 | 2252 | 1384.35 | 15627.7 |
| 7 | 119 | 2362 | 2211.8 | 15613.99 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 16 | 148372 | 1043 | 149127 | 249106 |
| 7 | 11 | 108811 | 746 | 153517 | 141198 |
| 7 | 18 | 92447 | 614 | 173558 | 208009 |
| 0 | 11 | 88894 | 770 | 126195 | 128045 |
| 0 | 8 | 83347 | 936 | 177153 | 126970 |
| 0 | 12 | 78886 | 1294 | 125457 | 248413 |
| 0 | 21 | 75619 | 337 | 188338 | 269878 |
| 0 | 8 | 77369 | 1058 | 174939 | 129330 |
| 7 | 12 | 75645 | 1015 | 105541 | 280960 |
| 0 | 21 | 75619 | 337 | 179438 | 269878 |
```

> 注：上面 `REPORT_af01_hbm_q512.md` 的 summary 中，`haRxFull` 我按导出文件重读时，原始 print 里该行的数值在 `step6_print.log` 中显示为 `490201`；此处我只粘贴一次原文，不重复行。若与 `step6_print.log` 有出入，以导出文件为准。

### 差异说明（Step 6 原样保存）

- 本次 `REPORT_af01.md` 的七阶段表与 `step6_print.log` 完全一致；
- `REPORT_af01_hbm_q512.md` 的 `Bottom Rings` 表中，`step6_print.log` 里有两行同为 `0 | 8` 与 `0 | 21` 的重复项（原文件即如此），未做删改。

## 6. 待带出文件清单

| 文件 | 字节数 |
| --- | ---: |
| SUMMARY_phase3.md | 1238 |
| ABLATION_r31.md | 5966 |
| REPORT_ll17.md | 16996 |
| DIFF_ll17.json | 41230 |
| REPORT_d07.md | 16871 |
| DIFF_d07.json | 40571 |
| REPORT_af01.md | 17259 |
| DIFF_af01.json | 41866 |
| REPORT_af01_hbm_q512.md | 17235 |
| DIFF_af01_hbm_q512.json | 41832 |
| **合计** | **241064** |

`sanitize_check.py` 校验结果：`[SAFE TO EXPORT] 10 file(s), total=241064 bytes (< 921600)`，`SANITIZE_RC=0`，无 REMOVED_UNSAFE 项。

## 分析与建议

| Case | 结果 | 相对 ESL | 与 R30 对比 |
| --- | --- | --- | --- |
| ll17 | 18675.2 ns | +4.17% | 与 R30 `sllc_stream`（18680.0，+4.15%）一致，说明 mode 2 成为默认后行为稳定 |
| d07 | 13672.8 ns | −3.88% | 略好于 R30 baseline（13554.4，−4.71%），未出现退化 |
| af01 | 27140.8 ns | **+61.55%** | 相比 R30 baseline 18050.0 出现大幅退化，是 AV-01 体验指标全面恶化的主要问题 |

af01 退化的特征：
- 吞吐不是问题，瓶颈是**长尾**：E2E P95 11864 ns、Max 17780 ns，几乎等于整个 ESL 退出时间；
- `dio3dTxBlockedCycles` = 1279151，`sllcTxBlocked` = 158811（R30 只有数十量级），`s6a_rem_sllc_transit_ns` 的最大值为 15534 ns，`maxDio3dTransitCycles_DAT` = 10505，说明存在持续的跨 die 链路阻塞；
- `haHbmAxiStallCycles` = 768994 且 `hbm_q512` 变体将其压到 0，但只会把总时长从 27140.8 降到 25500.0 ns，说明 HBM 侧只是次要症状；
- `cocRateLimitStallCycles` = 153540（R29/R30 三个 baseline 都是 0），说明本次 Coc 下行 subChannel 路由修正改变了 af01 的读写混合流量配比，这是最可疑的根因；
- `hbm_q512` 变体把 s5 从 5627 ns 降到 4594 ns、s6a 从 304 ns 降到 249 ns，但 `cocRateLimitStallCycles` 仍有 153137，说明 **加深 HBM 队列无法解决 af01 的退化**。

建议：外部下一轮优先复核 `NCBWrData/CompAck` 的 `ioPortId % subs` 路由与 `ack->addr` 修正对读写混合流量的分通道公平性，并对比 `cocRateLimitStallCycles` 从 0 变成 15 万期间各路 Coc 输出的实际带宽；在此之前不建议把 R31 结果作为 af01 的收敛点数。
