脱敏检查已通过：173,973 字节 < 900 KB，也没有文件被移除。现在打印汇总和各用例的关键章节。





Round 16 的四个步骤已全部执行完成，脱敏校验通过。

---

## 1. 执行状态

| Step | 内容 | 退出码 / 结果 |
|---|---|---|
| 1a | 源码同步检查（39 项，逐条直接执行） | **全部 rc=0**（含新增的 `lockTablePerPipeCount` / `p_lock_table_per_pipe`，以及 `pgVringBoost = true`） |
| 1b | `cmake` 配置 | 0 |
| 1c | `cmake --build --target simulator`（强制重编，11:13 链接出全新二进制） | 0 |
| 1d | `simulator` / `$ESL_DIR/sim` 可执行 | 0 / 0 |
| 1e | 用例发现 | ll17 `found=yes`、d07 `found=yes`、af01 `found=yes` |
| 1f | `df -h` Avail | 733G（两处同一卷，均为 733G） |
| 2 | 三个用例双侧运行 + 配对差分 | 全部 0（均复用缓存 ESL 产物，`stim_sys=on`，未触发 fallback） |
| 3 | `--summarize-dir` 生成 `SUMMARY_phase3.md` | 0 |
| 4 | 打包 + `sanitize_check.py` | 0，`[SAFE TO EXPORT] 7 file(s), total=173973 bytes (< 921600)` |

## 2. 逐用例 CASE_STATUS

```
CASE_STATUS case=ll17 reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 reuse=1 stim_sys=on exit_cycle=42000 esl_rc=0 moon_rc=0 diff_rc=0
```

## 3. SUMMARY_phase3.md（原样）

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 19402.732 (1) | 626.087 / 2914.4 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13392.0 (1) | 17.427 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 27144.476 (1) | 2688.894 / 9427.2 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635528/642429/56316/12815 | 846925.2 vs 846926.0 | 12934.0 vs 9336.5 | 423418/12815 vs 423420/9157 | 871917 vs 865630 | 119765/860988 |
| d07 | 469/1117938/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44416 vs 32820 | 0/18857 |
| ll17 | 2581056/1146/59415/93 | 860362.0 vs 860362.2 | 227.5 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 85218/0 |
```

## 4. 各用例关键摘要（原样）

### === REPORT_ll17.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 27144.476 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 38.49%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720864/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581056/1146/59415/93 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 984/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/93 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2688.894 / 9427.2

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 50628.37 |
| READ_NO_SNP | 1722120 |
| READ_ONCE | 2800 |
| Total_delay_req_cnt_in_PQ | 996759 |
| WRITE_NO_SNP_FULL | 720 |
| coalesce_fail | 3499070 |
| coalesce_rate | 0.86 |
| coalesce_succ | 7592 |
| doze_bypass | 15062 |
| full | 15877 |
| hint_bypass | 8406 |
| input_req_bank0 | 876023 |
| input_req_bank1 | 877308 |
| interval_input_req_bw | 87.8 |
| interval_rx_Rd_bw | 87.2 |
| rd_miss_or_uc | 48726 |
| rsc_cnfl_bypass | 1441764 |
| rx_128B_Rd_req | 1721760 |
| rx_64B_Rd_req | 3160 |
| rx_64B_Wr_req | 720 |
| rx_Rd_bw | 87.6 |
| rx_coalescable_req | 1724920 |
| rx_dat_subchl_0 | 1714686 |
| rx_dat_subchl_1 | 1727687 |
| rx_req | 1725640 |
| rx_req_subchl_0 | 1725640 |
| rx_rsp_subchl_0 | 376 |
| rx_rsp_subchl_1 | 344 |
| send_dat_no_credit | 2414 |
| total_input_req | 1753331 |
| total_processed_req_cnt | 996759 |
| total_req | 1753331 |
| tx_dat_subchl_0 | 1714686 |
| tx_dat_subchl_1 | 1727687 |
| tx_req_subchl_0 | 857675 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 6161696 |
| pipeBufTxFlitCnt | 6161696 |
| rxBufRxFlitCnt | 6161696 |
| rxBufTxFlitCnt | 6161696 |
| txBufRxFlitCnt | 6161696 |
| txBufTxFlitCnt | 6161696 |

### hbmc

| Metric | Sum |
| --- | ---: |
| Active_cnt | 1720325 |
| Bank_slot_Backpress_Level | 2256 |
| Gbuf_read | 485 |
| Pd_Block_Read_cnt | 3256 |
| Read_cnt | 5161171 |
| Read_with_AP | 1720227 |
| Row_hit | 5161689 |
| Row_hit_ratio | 282 |
| Row_miss | 1720325 |
| Row_miss_ratio | 94 |
| Same_row_mask_read_cnt | 238997 |
| Same_row_mask_write_cnt | 9 |
| Total_Gbuf_read | 1720363 |
| Total_Gbuf_write | 98 |
| Total_Perf_wr_Timeout_cnt | 53 |
| Total_RW_switch_cnt | 192 |
| Total_access | 1720461 |
| Total_act_cnt | 1720325 |
| Total_bg_switch_cnt | 6856331 |
| Total_bp | 728711 |
| Total_bp_ratio | 9531.71 |
| Total_cmd_valid | 2449172 |
| Total_dummy_timeout_cnt | 19 |
| Total_fast_timeout_cnt | 58 |
| Total_read_cnt | 5161171 |
| Total_read_with_AP | 1720227 |
| Total_row_hit | 5161689 |
| Total_row_hit_ratio | 282 |
| Total_row_miss | 1720325 |
| Total_row_miss_ratio | 94 |
| Total_rw_idle_cnt | 5309 |
| Total_timeout_cnt | 58 |
| Total_write_cnt | 518 |
| Total_write_with_AP | 98 |
| Write_cnt | 518 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 19460 |
| Interval_Tx_ha_wrrsp_cnt | 19569 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 19487 |
| Total_Rx_ha_dat_cnt | 6882898 |
| Total_Rx_ha_snp_cnt | 2530 |
| Total_Tx_ha_dat_cnt | 616 |
| Total_Tx_ha_rdrsp_cnt | 1914 |
| Total_Tx_ha_wrrsp_cnt | 6882898 |
| Total_Tx_noc_dat_cnt | 1914 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 6882898 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 7127879 |
| Cycle_CHI_Flit | 3563940 |
| Cycle_DAT_Flit | 1720552 |
| Cycle_REQ_Flit | 435665 |
| Cycle_RSP_Flit | 972027 |
| Cycle_SNP_Flit | 435696 |
| DAT_Flit | 3441103 |
| Period_CHI_LAT | 136 |
| Period_DAT_LAT | 136 |
| Period_IN_CHI_BW | 0.96 |
| Period_IN_DAT_BW | 0.96 |
| Period_OUT_CHI_BW | 1.28 |
| Period_OUT_DAT_BW | 1.28 |
| REQ_Flit | 871330 |
| RSP_Flit | 1944054 |
| SNP_Flit | 871392 |
| Total_CHI_LAT | 1980.27 |
| Total_DAT_LAT | 2016.14 |
| Total_IN_CHI_BW | 7615.56 |
| Total_IN_DAT_BW | 6328.44 |
| Total_IN_REQ_BW | 425.67 |
| Total_IN_RSP_BW | 435.7 |
| Total_IN_SNP_BW | 425.64 |
| Total_OUT_CHI_BW | 7615.56 |
| Total_OUT_DAT_BW | 6328.44 |
| Total_OUT_REQ_BW | 425.67 |
| Total_OUT_RSP_BW | 435.7 |
| Total_OUT_SNP_BW | 425.64 |
| Total_REQ_LAT | 1949.79 |
| Total_RSP_LAT | 1950.51 |
| Total_SNP_LAT | 1949.82 |

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 27144.476 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720864 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 2671.86 |
| cocAvgWriteResidencyNs | 4.558 |
| cocCoalesceSucc | 4056 |
| cocCoalesceFail | 11053 |
| cocSchdBufFull | 1284894 |
| cocLockTableFull | 518648 |
| cocTxReqBufFull | 18339 |
| cocIoStallCycles | 281023 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 314654 |
| cocBypassSchdFull | 1016034 |
| cocReschedules | 215047 |
| haReadsIn | 2581056 |
| haWritesIn | 1146 |
| haTagHit | 984 |
| haTagMiss | 2580792 |
| haEvictions | 59415 |
| haDirtyWritebacks | 93 |
| haL2bRdBytes | 58240 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17664 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 93 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17664 |
| haHbmRowHit | 5235411 |
| haHbmRowMiss | 1639414 |
| haHbmRowConflict | 7115 |
| haHbmAct | 1659798 |
| haHbmPre | 26970 |
| haHbmRd | 6881388 |
| haHbmWr | 552 |
| haHbmRef | 93143 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 226.021 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haRxFull | 838378 |
| haPqFull | 88488 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 80636 |
| haTxDatLimitStallCycles | 206879 |
| haTxDatFull | 3681976 |
| haDatBufFull | 260831 |
| haAvgReadLatencyNs | 1869.247 |
| haAvgWriteLatencyNs | 126.885 |
| dio3dTransactions | 4304560 |
| dio3dFlitsIn_REQ | 860638 |
| dio3dFlitsIn_SNP | 860946 |
| dio3dFlitsIn_DAT | 3442048 |
| dio3dCbusyMarks | 1640952 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.42 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581478 |
| sllcFlitsIn_REQ | 430308 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 860618 |
| sllcFlitsIn_DAT | 1720524 |
| sllcPldUtil | 0.3578 |
| sllcTxBlockedCycles | 85218 |
| averageSllcTransitCycles_REQ | 19.229 |
| averageSllcTransitCycles_RSP | 19.148 |
| averageSllcTransitCycles_DAT | 26.573 |
| maxSllcTransitCycles_DAT | 14892 |
| ringHops | 0 |
| topFlitInjections | 5173758 |
| topFlitEjections | 5173760 |
| topEjectFailures | 1853 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 1 |
| topEtagHits | 54 |
| topHighwayValidUtilAvg | 0.0663 |
| die0_EjectFailures | 738127 |
| die7_EjectFailures | 595611 |
| botEjectFailures | 1333738 |
| botDetourFlits | 214146 |
| botL1SwapEntries | 25082 |
| botL2SwapEntries | 3140 |
| botItagIssued | 4427 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1257 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 792.4 | 2688.894 | 9427.2 | 12014.0 | 20660.4 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.118 | 31.2 | 62.0 | 276.8 |
| s2_coc_fwd_ns | 1723680 | 0.0 | 2.4 | 24.031 | 7.2 | 36.4 | 16766.0 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.42 | 21.907 | 40.55 | 47.48 | 70.76 |
| s5_ha_mem_ns | 1725640 | 18.9 | 547.11 | 2499.063 | 9256.28 | 11714.37 | 17319.95 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 62.54 | 120.888 | 348.92 | 1045.24 | 12314.63 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 56.95 | 115.255 | 343.22 | 1038.97 | 12309.03 |
| s6a_local_ns | 865161 | 6.13 | 30.81 | 56.768 | 144.09 | 596.68 | 8260.72 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 36.7 | 105.973 | 321.92 | 940.2 | 12215.88 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 35.14 | 53.359 | 98.02 | 487.76 | 8581.87 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.68 | 14.73 | 17.23 | 20.57 | 8279.96 |
| s6a_remote_ns | 860479 | 22.8 | 90.9 | 174.061 | 437.79 | 1397.36 | 12309.03 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.13 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.464 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 6.8 | 7.029 | 10.8 | 12.0 | 22.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 560.2 | 407.74 | 84.5 | 242.68 |
| 6000 | 299505 | 1675.97 | 1409.33 | 142.54 | 390.39 |
| 8000 | 290348 | 2669.48 | 2459.66 | 144.54 | 442.83 |
| 10000 | 296178 | 3666.54 | 3466.3 | 130.57 | 410.04 |
| 12000 | 302268 | 3809.98 | 3649.96 | 102.48 | 313.74 |
| 14000 | 268862 | 3411.55 | 3269.03 | 83.49 | 269.16 |
| 16000 | 25833 | 2815.9 | 2670.75 | 69.48 | 217.18 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 82 | 9246 | 102.49 | 12309.03 |
| 0 | 81 | 9358 | 102.72 | 12306.05 |
| 0 | 79 | 9326 | 122.59 | 12300.03 |
| 0 | 78 | 9184 | 127.84 | 12288.43 |
| 0 | 80 | 9080 | 125.06 | 12283.43 |
| 0 | 77 | 9338 | 96.64 | 12157.84 |
| 0 | 83 | 9184 | 112.35 | 12151.2 |
| 0 | 76 | 9208 | 99.51 | 12140.52 |
| 0 | 72 | 9148 | 116.03 | 12011.62 |
| 0 | 74 | 9116 | 115.17 | 11999.24 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 14 | 116475 | 2113 | 70896 | 385968 |
| 0 | 18 | 115834 | 2205 | 72385 | 385104 |
| 0 | 17 | 73187 | 2775 | 53576 | 423350 |
| 0 | 24 | 64629 | 2252 | 63484 | 303666 |
| 7 | 14 | 63535 | 1817 | 82357 | 303275 |
| 0 | 8 | 61126 | 217 | 162457 | 181749 |
| 7 | 18 | 59396 | 478 | 65421 | 302309 |
| 0 | 13 | 58695 | 1660 | 37466 | 407854 |
| 7 | 8 | 55421 | 149 | 71823 | 172747 |
| 7 | 23 | 55298 | 429 | 47222 | 422949 |
```

### === REPORT_d07.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 13392.0 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 5.85%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=435/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 469/1117938/22075/22070 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 631/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/22070 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.427 / 22.8

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 5368.08 |
| READ_NO_SNP | 1800 |
| READ_ONCE | 1564 |
| Total_delay_req_cnt_in_PQ | 520 |
| WRITE_NO_SNP_FULL | 737880 |
| bypass_bw | 6983.7 |
| coalesce_fail | 1040 |
| coalesce_rate | 122.7 |
| coalesce_succ | 5688 |
| hint_bypass | 1475760 |
| input_req_bank0 | 1160 |
| input_req_bank1 | 2204 |
| interval_bypass_bw | 6983.2 |
| interval_rx_Wr_bw | 6983.2 |
| rx_128B_Rd_req | 1440 |
| rx_256B_Wr_req | 737280 |
| rx_64B_Rd_req | 1924 |
| rx_64B_Wr_req | 600 |
| rx_Wr_bw | 6983.7 |
| rx_coalescable_req | 3364 |
| rx_dat_subchl_0 | 1473234 |
| rx_dat_subchl_1 | 1473135 |
| rx_req | 741244 |
| rx_req_subchl_0 | 741244 |
| rx_rsp_subchl_0 | 368968 |
| rx_rsp_subchl_1 | 368912 |
| send_rsp_no_credit | 4 |
| total_input_req | 3364 |
| total_processed_req_cnt | 520 |
| total_req | 3364 |
| tx_dat_subchl_0 | 1473221 |
| tx_dat_subchl_1 | 1473124 |
| tx_req_subchl_0 | 369227 |
| tx_rsp_subchl_0 | 738139 |
| tx_rsp_subchl_1 | 261 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 4423082 |
| pipeBufTxFlitCnt | 4422965 |
| rxBufRxFlitCnt | 4423147 |
| rxBufTxFlitCnt | 4423082 |
| txBufRxFlitCnt | 4422965 |
| txBufTxFlitCnt | 4422941 |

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
| Total_bg_switch_cnt | 107003 |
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
| int_cmd2dfi_average_latency | 1038.57 |
| max_latency | 1969.39 |
| min_latency | 1646.25 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 394512 |
| Interval_Rx_ha_snp_cnt | 47757 |
| Interval_Tx_ha_dat_cnt | 47544 |
| Interval_Tx_ha_wrrsp_cnt | 394595 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 394647 |
| Total_Rx_ha_dat_cnt | 5607232 |
| Total_Rx_ha_snp_cnt | 123385 |
| Total_Tx_ha_dat_cnt | 121309 |
| Total_Tx_ha_rdrsp_cnt | 1298 |
| Total_Tx_ha_wrrsp_cnt | 5606226 |
| Total_Tx_noc_dat_cnt | 1298 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 5607232 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 1718606 |
| Cycle_CHI_Flit | 859597 |
| Cycle_DAT_Flit | 32820 |
| Cycle_REQ_Flit | 188392 |
| Cycle_RSP_Flit | 449993 |
| Cycle_SNP_Flit | 188392 |
| DAT_Flit | 65422 |
| Period_CHI_LAT | 1991.02 |
| Period_DAT_LAT | 1996.72 |
| Period_IN_CHI_BW | 505.01 |
| Period_IN_DAT_BW | 456 |
| Period_IN_RSP_BW | 48.99 |
| Period_OUT_CHI_BW | 589.3 |
| Period_OUT_DAT_BW | 525.76 |
| Period_OUT_RSP_BW | 63.49 |
| Period_RSP_LAT | 1985.26 |
| REQ_Flit | 376784 |
| RSP_Flit | 899616 |
| SNP_Flit | 376784 |
| Total_CHI_LAT | 1921.89 |
| Total_DAT_LAT | 2010.76 |
| Total_IN_CHI_BW | 944.25 |
| Total_IN_DAT_BW | 158.33 |
| Total_IN_REQ_BW | 254.19 |
| Total_IN_RSP_BW | 277.56 |
| Total_IN_SNP_BW | 254.12 |
| Total_OUT_CHI_BW | 944.25 |
| Total_OUT_DAT_BW | 158.33 |
| Total_OUT_REQ_BW | 254.19 |
| Total_OUT_RSP_BW | 277.56 |
| Total_OUT_SNP_BW | 254.12 |
| Total_REQ_LAT | 1917.77 |
| Total_RSP_LAT | 1919.13 |
| Total_SNP_LAT | 1917.63 |

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 13392.0 |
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
| cocAvgReadResidencyNs | 452.455 |
| cocAvgWriteResidencyNs | 2.044 |
| cocCoalesceSucc | 2929 |
| cocCoalesceFail | 1086 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38674 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1086 |
| haReadsIn | 469 |
| haWritesIn | 1117938 |
| haTagHit | 631 |
| haTagMiss | 737718 |
| haEvictions | 22075 |
| haDirtyWritebacks | 22070 |
| haL2bRdBytes | 5687808 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3584 |
| haDmcWrBytes | 5649152 |
| haHbmRdReqs | 44 |
| haHbmWrReqs | 22070 |
| haHbmRdBytes | 3584 |
| haHbmWrBytes | 5649152 |
| haHbmRowHit | 163979 |
| haHbmRowMiss | 12668 |
| haHbmRowConflict | 1 |
| haHbmAct | 12673 |
| haHbmPre | 12 |
| haHbmRd | 112 |
| haHbmWr | 176536 |
| haHbmRef | 60612 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 139.569 |
| haHbmAvgWriteLatencyNs | 43.839 |
| haRxFull | 4334 |
| haPqFull | 556 |
| haLockFull | 0 |
| haMergeFull | 604431 |
| haLockConflicts | 2971 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 388.57 |
| haAvgWriteLatencyNs | 314.525 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3347761 |
| dio3dTxBlockedCycles | 18857 |
| averageDio3dTransitCycles_DAT | 10.111 |
| maxDio3dTransitCycles_DAT | 91 |
| sllcTransactions | 771312 |
| sllcFlitsIn_REQ | 190013 |
| sllcFlitsIn_SNP | 190079 |
| sllcFlitsIn_RSP | 380092 |
| sllcFlitsIn_DAT | 44416 |
| sllcPldUtil | 0.0582 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 19.062 |
| maxSllcTransitCycles_DAT | 23 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6095 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 11 |
| topHighwayValidUtilAvg | 0.1156 |
| die0_EjectFailures | 3701 |
| die7_EjectFailures | 3596 |
| botEjectFailures | 7297 |
| botDetourFlits | 64138 |
| botL1SwapEntries | 83 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1258 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.427 | 22.8 | 46.0 | 1854.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739967 | 0.0 | 2.0 | 2.708 | 2.4 | 5.2 | 1380.0 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.813 | 40.48 | 47.41 | 54.4 |
| s5_ha_mem_ns | 741244 | 9.45 | 197.94 | 210.548 | 469.82 | 527.65 | 1600.17 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.3 | 35.587 | 61.57 | 85.44 | 100.97 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.6 | 23.585 | 43.1 | 50.07 | 94.17 |
| s6a_local_ns | 740974 | 6.12 | 23.6 | 23.573 | 43.09 | 50.04 | 59.21 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.505 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.485 | 51.91 | 54.65 | 54.65 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.52 | 51.4 | 56.557 | 81.9 | 94.17 | 94.17 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.032 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.734 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.55 | 287.08 | 29.0 | 54.54 |
| 4000 | 178865 | 17.13 | 43.37 | 23.53 | 43.07 |
| 6000 | 180817 | 15.4 | 141.94 | 23.55 | 43.08 |
| 8000 | 180002 | 14.8 | 257.68 | 23.57 | 43.08 |
| 10000 | 180000 | 14.79 | 374.86 | 23.6 | 43.11 |
| 12000 | 18559 | 14.81 | 428.26 | 23.56 | 43.11 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 84.42 | 94.17 |
| 7 | 94 | 63 | 41.73 | 81.9 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 0 | 47 | 70 | 32.18 | 76.01 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 119 | 110 | 26.55 | 56.95 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 0 | 6 | 280 | 33.72 | 54.87 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 18 | 339 | 1 | 8 | 218750 |
| 0 | 19 | 338 | 3 | 22 | 217814 |
| 7 | 19 | 284 | 0 | 0 | 230381 |
| 0 | 13 | 265 | 0 | 0 | 231506 |
| 0 | 25 | 262 | 0 | 0 | 234370 |
| 0 | 17 | 245 | 0 | 0 | 233271 |
| 7 | 27 | 243 | 0 | 0 | 202283 |
| 7 | 24 | 240 | 0 | 0 | 221125 |
| 7 | 23 | 238 | 0 | 0 | 233693 |
| 7 | 25 | 231 | 0 | 0 | 221977 |
```

### === REPORT_af01.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 19402.732 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 15.49%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423811/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635528/642429/56316/12815 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 873/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/12815 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 626.087 / 2914.4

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
| Gbuf_write | 109 |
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

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 11129 |
| Interval_Rx_ha_snp_cnt | 93 |
| Interval_Tx_ha_dat_cnt | 96 |
| Interval_Tx_ha_wrrsp_cnt | 11180 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 11129 |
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
| CHI_Flit | 3620274 |
| Cycle_CHI_Flit | 1810155 |
| Cycle_DAT_Flit | 865630 |
| Cycle_REQ_Flit | 218637 |
| Cycle_RSP_Flit | 507208 |
| Cycle_SNP_Flit | 218680 |
| DAT_Flit | 1731253 |
| Period_CHI_LAT | 1924.66 |
| Period_DAT_LAT | 559.13 |
| Period_IN_CHI_BW | 25.36 |
| Period_IN_DAT_BW | 15.68 |
| Period_IN_REQ_BW | 1.25 |
| Period_IN_RSP_BW | 7.29 |
| Period_IN_SNP_BW | 1.33 |
| Period_OUT_CHI_BW | 29.35 |
| Period_OUT_DAT_BW | 17.92 |
| Period_OUT_REQ_BW | 1.69 |
| Period_OUT_RSP_BW | 8.25 |
| Period_OUT_SNP_BW | 1.68 |
| Period_REQ_LAT | 590.5 |
| Period_RSP_LAT | 1919.38 |
| Period_SNP_LAT | 549.5 |
| REQ_Flit | 437269 |
| RSP_Flit | 1014396 |
| SNP_Flit | 437356 |
| Total_CHI_LAT | 2253.24 |
| Total_DAT_LAT | 2342.43 |
| Total_IN_CHI_BW | 4512.51 |
| Total_IN_DAT_BW | 3742.98 |
| Total_IN_REQ_BW | 251.1 |
| Total_IN_RSP_BW | 267.19 |
| Total_IN_SNP_BW | 251.2 |
| Total_OUT_CHI_BW | 4512.51 |
| Total_OUT_DAT_BW | 3742.98 |
| Total_OUT_REQ_BW | 251.1 |

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 19402.732 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423811 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1200.396 |
| cocAvgWriteResidencyNs | 2.5 |
| cocCoalesceSucc | 3050 |
| cocCoalesceFail | 1141 |
| cocSchdBufFull | 42154 |
| cocLockTableFull | 250648 |
| cocTxReqBufFull | 56418 |
| cocIoStallCycles | 76799 |
| cocRateLimitStallCycles | 151800 |
| cocBypassLockFull | 128493 |
| cocBypassSchdFull | 5778 |
| cocReschedules | 123296 |
| haReadsIn | 635528 |
| haWritesIn | 642429 |
| haTagHit | 873 |
| haTagMiss | 1058735 |
| haEvictions | 56316 |
| haDirtyWritebacks | 12815 |
| haL2bRdBytes | 3311104 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3277568 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 12815 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3277568 |
| haHbmRowHit | 3068543 |
| haHbmRowMiss | 418653 |
| haHbmRowConflict | 2252 |
| haHbmAct | 425054 |
| haHbmPre | 10455 |
| haHbmRd | 3387024 |
| haHbmWr | 102424 |
| haHbmRef | 78878 |
| haHbmWrDrains | 8 |
| haHbmAvgReadLatencyNs | 189.287 |
| haHbmAvgWriteLatencyNs | 35.769 |
| haRxFull | 289539 |
| haPqFull | 0 |
| haLockFull | 0 |
| haMergeFull | 325765 |
| haLockConflicts | 2314 |
| haTxDatLimitStallCycles | 62591 |
| haTxDatFull | 2691014 |
| haDatBufFull | 23031 |
| haAvgReadLatencyNs | 867.444 |
| haAvgWriteLatencyNs | 1165.599 |
| dio3dTransactions | 2331956 |
| dio3dFlitsIn_REQ | 423967 |
| dio3dFlitsIn_SNP | 423924 |
| dio3dFlitsIn_DAT | 3388196 |
| dio3dCbusyMarks | 2745457 |
| dio3dTxBlockedCycles | 860988 |
| averageDio3dTransitCycles_DAT | 14.408 |
| maxDio3dTransitCycles_DAT | 2691 |
| sllcTransactions | 1078142 |
| sllcFlitsIn_REQ | 214971 |
| sllcFlitsIn_SNP | 215095 |
| sllcFlitsIn_RSP | 430066 |
| sllcFlitsIn_DAT | 871917 |
| sllcPldUtil | 0.2532 |
| sllcTxBlockedCycles | 119765 |
| averageSllcTransitCycles_REQ | 19.122 |
| averageSllcTransitCycles_RSP | 19.076 |
| averageSllcTransitCycles_DAT | 31.125 |
| maxSllcTransitCycles_DAT | 17355 |
| ringHops | 0 |
| topFlitInjections | 4667525 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3066 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 22 |
| topEtagHits | 52 |
| topHighwayValidUtilAvg | 0.0837 |
| die0_EjectFailures | 552041 |
| die7_EjectFailures | 425905 |
| botEjectFailures | 977946 |
| botDetourFlits | 107279 |
| botL1SwapEntries | 16529 |
| botL2SwapEntries | 1912 |
| botItagIssued | 5598 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1233 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 170.8 | 626.087 | 2914.4 | 6340.0 | 10923.6 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.875 | 48.8 | 88.4 | 264.4 |
| s2_coc_fwd_ns | 849666 | 0.0 | 3.6 | 9.429 | 44.4 | 164.0 | 4752.0 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.808 | 40.48 | 47.4 | 54.56 |
| s5_ha_mem_ns | 850941 | 9.45 | 502.62 | 1090.289 | 3841.41 | 6072.08 | 10806.42 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 87.42 | 199.648 | 716.63 | 1567.32 | 10333.8 |
| s6a_bot_ret_ns | 850941 | 6.12 | 32.64 | 108.288 | 443.44 | 1149.62 | 10327.4 |
| s6a_local_ns | 638943 | 6.12 | 25.96 | 53.767 | 206.34 | 684.28 | 3690.44 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 48.37 | 148.209 | 515.41 | 1007.47 | 10030.8 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 40.42 | 106.986 | 456.61 | 1204.65 | 10036.48 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 17.414 | 17.24 | 93.4 | 9649.38 |
| s6a_remote_ns | 211998 | 26.14 | 127.12 | 272.609 | 916.07 | 1960.57 | 10327.4 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.111 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.742 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.807 | 13.2 | 16.8 | 104.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.26 | 238.03 | 29.22 | 54.74 |
| 4000 | 168860 | 616.81 | 384.62 | 146.84 | 427.06 |
| 6000 | 201990 | 716.54 | 824.52 | 133.63 | 616.28 |
| 8000 | 150410 | 771.45 | 1522.12 | 119.25 | 551.05 |
| 10000 | 193218 | 759.93 | 1371.58 | 92.75 | 394.53 |
| 12000 | 129972 | 151.58 | 1523.47 | 33.33 | 77.36 |
| 14000 | 3611 | 14.1 | 1004.15 | 23.65 | 43.07 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 163 | 2252 | 259.24 | 10327.4 |
| 7 | 162 | 2252 | 283.71 | 10295.83 |
| 7 | 152 | 2252 | 292.97 | 10255.76 |
| 7 | 155 | 2252 | 275.64 | 10229.98 |
| 7 | 151 | 2252 | 332.09 | 10204.4 |
| 7 | 165 | 2252 | 238.09 | 10197.23 |
| 7 | 158 | 2252 | 254.08 | 10194.34 |
| 7 | 159 | 2252 | 260.1 | 10188.88 |
| 7 | 145 | 2252 | 305.54 | 10188.74 |
| 7 | 147 | 2252 | 339.21 | 10188.52 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 20 | 66488 | 974 | 90557 | 264914 |
| 0 | 10 | 59774 | 773 | 137855 | 136751 |
| 0 | 9 | 56177 | 891 | 132358 | 141959 |
| 0 | 20 | 50736 | 259 | 124732 | 224149 |
| 7 | 9 | 49959 | 758 | 134195 | 138393 |
| 0 | 19 | 45517 | 301 | 116311 | 262318 |
| 7 | 24 | 41735 | 948 | 53284 | 263638 |
| 0 | 6 | 41692 | 1041 | 129069 | 127556 |
| 0 | 13 | 41267 | 631 | 98670 | 289279 |
| 0 | 5 | 40048 | 973 | 126532 | 129939 |
```
```

## 5. 待带出文件清单

| 文件 | 字节数 | sanitize_check.py |
|---|---:|---|
| `SUMMARY_phase3.md` | 1,247 | `[SAFE TO EXPORT]` |
| `REPORT_ll17.md` | 16,819 | `[SAFE TO EXPORT]` |
| `DIFF_ll17.json` | 41,029 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 16,458 | `[SAFE TO EXPORT]` |
| `DIFF_d07.json` | 40,035 | `[SAFE TO EXPORT]` |
| `REPORT_af01.md` | 16,981 | `[SAFE TO EXPORT]` |
| `DIFF_af01.json` | 41,404 | `[SAFE TO EXPORT]` |
| **合计** | **173,973** | 门禁输出：`[SAFE TO EXPORT] 7 file(s), total=173973 bytes (< 921600)` |

`export_ready` 中只有这 7 个文件，没有 `REMOVED_UNSAFE`；其中不含 CSV、`*_meta.txt` 或原始日志，总大小 173,973 字节，严格小于 900 KB。

## 数据侧要点（供你判断，不是执行结论）

- **ll17 与上一轮对比**：Moon 总时长从 26,281.564 ns 升至 27,144.476 ns，与 ESL 的偏差从 34.09% 扩大到 38.49%；E2E 均值从 1755.441 ns 升到 2688.894 ns。`haDatBufFull` 从 160,826 升到 260,831，`haTxDatFull` 从 2,099,545 升到 3,681,976，`haAvgReadLatencyNs` 从 1222.535 升到 1869.247。Top 10 慢 HA 全部落在 die 0（ID 72–83 段）；Bottom Ring 的 EjectFailures 也集中在 die 0 的 ring 14、18——与上一轮集中在 die 7 不同。
- **af01**：总时长 19,402.732 ns、与 ESL 偏差 15.49%，与上一轮（19,402.4 ns、15.49%）基本持平；`haDatBufFull` 23,031（上一轮 23,920）。
- **d07**：总时长 13,392.0 ns、与 ESL 偏差 5.85%（上一轮 13,382.364 ns、5.92%）；`haDatBufFull` 仍为 0，没有背压。
- 本轮硬性要求把 `pgVringBoost` 的默认值改为 true、让 2:3 权重扩展默认开启，这与上一轮“精确 1:2”成立的前提相反，ll17 的退化可能与该改动有关，建议由操作者结合 A/B 数据判断。
- 粘贴时以打印输出为准，个别行的空白字符可能被规范化为单空格，数值和结构未改动；如需逐字节一致，请直接取 `export_ready/` 下的原文件。
