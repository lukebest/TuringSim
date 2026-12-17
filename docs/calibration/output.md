脱敏校验通过：174,341 字节 < 900 KB，无文件被移除。现在打印汇总与关键段落。





Round 17 的四个步骤已经全部执行完毕，脱敏校验通过。

---

## 1. 执行状态

| Step | 内容 | 退出码 / 结果 |
|---|---|---|
| 1a | 源码同步检查（39 项，逐条直接执行） | **全部 rc=0** |
| 1b | `cmake` 配置 | 0 |
| 1c | `cmake --build --target simulator`（强制重新编译，12:54 完成链接；本次实际重建了 `HomeAgent.cpp` 与 `memsim` 库） | 0 |
| 1d | `simulator` / `$ESL_DIR/sim` 可执行 | 0 / 0 |
| 1e | 用例发现 | ll17 `found=yes`、d07 `found=yes`、af01 `found=yes` |
| 1f | `df -h` Avail | 733G（ESL_DIR 与 OUT_DIR 位于同一卷，均为 733G） |
| 2 | 三个用例双侧运行 + 配对差分 | 全部 0（均复用缓存 ESL 产物，`stim_sys=on`，未触发 fallback） |
| 3 | `--summarize-dir` 生成 `SUMMARY_phase3.md` | 0 |
| 4 | 打包 + `sanitize_check.py` | 0，`[SAFE TO EXPORT] 7 file(s), total=174341 bytes (< 921600)` |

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
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 19057.6 (1) | 644.575 / 2993.6 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13392.0 (1) | 17.427 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 26279.6 (1) | 2325.128 / 8536.8 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635528/642440/56316/12810 | 846925.2 vs 846926.0 | 12929.0 vs 9336.5 | 423418/12810 vs 423420/9157 | 871961 vs 865630 | 115194/904783 |
| d07 | 469/1117938/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44416 vs 32820 | 0/18857 |
| ll17 | 2581056/1146/59378/93 | 860362.0 vs 860362.2 | 227.5 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 69082/0 |
```

## 4. 各用例关键摘要（原样）

### === REPORT_ll17.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 26279.6 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 34.08%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720864/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581056/1146/59378/93 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 984/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/93 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2325.128 / 8536.8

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
| simulatedNs | 26279.6 |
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
| cocAvgReadResidencyNs | 2307.914 |
| cocAvgWriteResidencyNs | 4.558 |
| cocCoalesceSucc | 4056 |
| cocCoalesceFail | 12476 |
| cocSchdBufFull | 1236303 |
| cocLockTableFull | 552469 |
| cocTxReqBufFull | 18339 |
| cocIoStallCycles | 281227 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 344126 |
| cocBypassSchdFull | 972658 |
| cocReschedules | 220819 |
| haReadsIn | 2581056 |
| haWritesIn | 1146 |
| haTagHit | 984 |
| haTagMiss | 2580792 |
| haEvictions | 59378 |
| haDirtyWritebacks | 93 |
| haL2bRdBytes | 58240 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17664 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 93 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17664 |
| haHbmRowHit | 5238880 |
| haHbmRowMiss | 1635325 |
| haHbmRowConflict | 7735 |
| haHbmAct | 1657206 |
| haHbmPre | 28588 |
| haHbmRd | 6881388 |
| haHbmWr | 552 |
| haHbmRef | 89836 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 236.004 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haRxFull | 845750 |
| haPqFull | 343258 |
| haLockFull | 1839393 |
| haMergeFull | 0 |
| haLockConflicts | 57572 |
| haTxDatLimitStallCycles | 189064 |
| haTxDatFull | 3189078 |
| haDatBufFull | 219900 |
| haAvgReadLatencyNs | 1612.478 |
| haAvgWriteLatencyNs | 123.008 |
| dio3dTransactions | 4304560 |
| dio3dFlitsIn_REQ | 860638 |
| dio3dFlitsIn_SNP | 860946 |
| dio3dFlitsIn_DAT | 3442048 |
| dio3dCbusyMarks | 1718173 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.486 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581478 |
| sllcFlitsIn_REQ | 430308 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 860618 |
| sllcFlitsIn_DAT | 1720524 |
| sllcPldUtil | 0.3696 |
| sllcTxBlockedCycles | 69082 |
| averageSllcTransitCycles_REQ | 19.238 |
| averageSllcTransitCycles_RSP | 19.155 |
| averageSllcTransitCycles_DAT | 26.186 |
| maxSllcTransitCycles_DAT | 15192 |
| ringHops | 0 |
| topFlitInjections | 5173758 |
| topFlitEjections | 5173760 |
| topEjectFailures | 1896 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 1 |
| topEtagHits | 57 |
| topHighwayValidUtilAvg | 0.0685 |
| die0_EjectFailures | 618245 |
| die7_EjectFailures | 616572 |
| botEjectFailures | 1234817 |
| botDetourFlits | 214220 |
| botL1SwapEntries | 24824 |
| botL2SwapEntries | 2366 |
| botItagIssued | 3887 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1281 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 792.4 | 2325.128 | 8536.8 | 10941.6 | 19676.4 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.114 | 31.2 | 62.0 | 276.8 |
| s2_coc_fwd_ns | 1723680 | 0.0 | 2.4 | 23.18 | 7.2 | 41.2 | 15336.4 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.43 | 21.921 | 40.56 | 47.49 | 70.76 |
| s5_ha_mem_ns | 1725640 | 18.9 | 553.77 | 2139.997 | 8377.81 | 10590.14 | 15881.03 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 63.75 | 116.995 | 346.29 | 930.9 | 11805.03 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 58.08 | 111.332 | 340.53 | 925.2 | 11799.83 |
| s6a_local_ns | 865161 | 6.13 | 30.86 | 53.819 | 136.54 | 556.12 | 7489.41 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 38.92 | 103.765 | 318.59 | 809.53 | 11734.38 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 35.23 | 50.876 | 96.48 | 454.05 | 8851.6 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 12.23 | 14.515 | 17.23 | 21.13 | 8446.76 |
| s6a_remote_ns | 860479 | 22.8 | 93.2 | 169.157 | 438.78 | 1182.62 | 11799.83 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.152 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.474 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.061 | 10.8 | 12.0 | 20.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 542.8 | 389.82 | 84.89 | 242.44 |
| 6000 | 299505 | 1608.74 | 1344.69 | 147.05 | 422.11 |
| 8000 | 290348 | 2464.79 | 2261.24 | 138.25 | 467.24 |
| 10000 | 296178 | 3077.37 | 2902.76 | 111.21 | 366.64 |
| 12000 | 302268 | 3157.89 | 2994.36 | 99.61 | 311.14 |
| 14000 | 268862 | 2820.78 | 2675.89 | 83.69 | 268.62 |
| 16000 | 25833 | 2291.37 | 2136.42 | 75.59 | 253.61 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 82 | 9246 | 86.77 | 11799.83 |
| 0 | 81 | 9358 | 94.98 | 11797.25 |
| 0 | 79 | 9326 | 101.01 | 11789.23 |
| 0 | 80 | 9080 | 104.03 | 11778.63 |
| 0 | 78 | 9184 | 109.7 | 11764.03 |
| 0 | 77 | 9338 | 91.21 | 11658.24 |
| 0 | 76 | 9208 | 99.2 | 11640.52 |
| 0 | 83 | 9184 | 106.58 | 11625.2 |
| 0 | 74 | 9116 | 100.17 | 11519.24 |
| 0 | 72 | 9148 | 108.55 | 11492.02 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 18 | 106841 | 2088 | 71301 | 384935 |
| 7 | 18 | 85092 | 793 | 84871 | 301389 |
| 0 | 14 | 75055 | 1624 | 47040 | 386251 |
| 7 | 14 | 72061 | 2161 | 81879 | 303156 |
| 0 | 17 | 67477 | 2581 | 49217 | 423483 |
| 0 | 8 | 60098 | 234 | 144738 | 181913 |
| 7 | 8 | 58575 | 125 | 73205 | 172752 |
| 7 | 12 | 57436 | 1547 | 44789 | 373386 |
| 0 | 24 | 50815 | 1782 | 57369 | 303673 |
| 7 | 21 | 49177 | 79 | 41904 | 389932 |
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

- Total simulated ns: Moon 19057.6 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 13.44%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423811/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635528/642440/56316/12810 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 873/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/12810 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 644.575 / 2993.6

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
| Total_Perf_Wr_Timeout_cnt | 259 |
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
| simulatedNs | 19057.6 |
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
| cocAvgReadResidencyNs | 1237.262 |
| cocAvgWriteResidencyNs | 2.5 |
| cocCoalesceSucc | 3050 |
| cocCoalesceFail | 1141 |
| cocSchdBufFull | 42155 |
| cocLockTableFull | 256247 |
| cocTxReqBufFull | 56397 |
| cocIoStallCycles | 76664 |
| cocRateLimitStallCycles | 151809 |
| cocBypassLockFull | 133721 |
| cocBypassSchdFull | 5779 |
| cocReschedules | 123667 |
| haReadsIn | 635528 |
| haWritesIn | 642440 |
| haTagHit | 873 |
| haTagMiss | 1058735 |
| haEvictions | 56316 |
| haDirtyWritebacks | 12810 |
| haL2bRdBytes | 3309824 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3276288 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 12810 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3276288 |
| haHbmRowHit | 3068590 |
| haHbmRowMiss | 418449 |
| haHbmRowConflict | 2369 |
| haHbmAct | 425114 |
| haHbmPre | 10614 |
| haHbmRd | 3387024 |
| haHbmWr | 102384 |
| haHbmRef | 78944 |
| haHbmWrDrains | 7 |
| haHbmAvgReadLatencyNs | 189.544 |
| haHbmAvgWriteLatencyNs | 36.354 |
| haRxFull | 314490 |
| haPqFull | 0 |
| haLockFull | 201663 |
| haMergeFull | 325429 |
| haLockConflicts | 2314 |
| haTxDatLimitStallCycles | 62525 |
| haTxDatFull | 2727722 |
| haDatBufFull | 22034 |
| haAvgReadLatencyNs | 887.838 |
| haAvgWriteLatencyNs | 1203.308 |
| dio3dTransactions | 2331956 |
| dio3dFlitsIn_REQ | 423967 |
| dio3dFlitsIn_SNP | 423924 |
| dio3dFlitsIn_DAT | 3388196 |
| dio3dCbusyMarks | 2748986 |
| dio3dTxBlockedCycles | 904783 |
| averageDio3dTransitCycles_DAT | 14.605 |
| maxDio3dTransitCycles_DAT | 2769 |
| sllcTransactions | 1078175 |
| sllcFlitsIn_REQ | 214970 |
| sllcFlitsIn_SNP | 215107 |
| sllcFlitsIn_RSP | 430077 |
| sllcFlitsIn_DAT | 871961 |
| sllcPldUtil | 0.2578 |
| sllcTxBlockedCycles | 115194 |
| averageSllcTransitCycles_REQ | 19.123 |
| averageSllcTransitCycles_RSP | 19.074 |
| averageSllcTransitCycles_DAT | 30.677 |
| maxSllcTransitCycles_DAT | 16431 |
| ringHops | 0 |
| topFlitInjections | 4667525 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3077 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 22 |
| topEtagHits | 52 |
| topHighwayValidUtilAvg | 0.0853 |
| die0_EjectFailures | 544329 |
| die7_EjectFailures | 508044 |
| botEjectFailures | 1052373 |
| botDetourFlits | 107183 |
| botL1SwapEntries | 17619 |
| botL2SwapEntries | 2035 |
| botItagIssued | 6012 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1272 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 172.0 | 644.575 | 2993.6 | 6063.6 | 10651.2 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.875 | 48.8 | 88.4 | 264.4 |
| s2_coc_fwd_ns | 849666 | 0.0 | 3.6 | 9.427 | 44.4 | 164.0 | 4376.0 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.808 | 40.48 | 47.4 | 54.56 |
| s5_ha_mem_ns | 850941 | 9.45 | 530.98 | 1132.954 | 3695.74 | 5766.27 | 10103.63 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 88.14 | 204.339 | 742.31 | 1581.48 | 10192.03 |
| s6a_bot_ret_ns | 850941 | 6.12 | 32.99 | 110.643 | 458.92 | 1187.65 | 10185.63 |
| s6a_local_ns | 638943 | 6.12 | 26.18 | 54.863 | 212.22 | 697.38 | 6466.49 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 48.37 | 151.319 | 529.31 | 1029.16 | 9642.71 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 40.97 | 110.276 | 475.43 | 1252.27 | 9915.38 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 17.163 | 17.24 | 96.75 | 9135.63 |
| s6a_remote_ns | 211998 | 26.14 | 128.57 | 278.758 | 943.34 | 1993.36 | 10185.63 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.112 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.741 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.801 | 13.2 | 16.8 | 104.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.26 | 238.03 | 29.22 | 54.74 |
| 4000 | 168860 | 613.35 | 381.35 | 146.64 | 427.33 |
| 6000 | 201990 | 726.33 | 838.45 | 136.16 | 630.56 |
| 8000 | 150410 | 796.76 | 1592.18 | 120.7 | 574.47 |
| 10000 | 193218 | 807.55 | 1476.94 | 98.27 | 423.77 |
| 12000 | 129972 | 161.82 | 1546.07 | 35.19 | 80.09 |
| 14000 | 3611 | 14.1 | 1056.04 | 23.63 | 43.13 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 165 | 2252 | 249.29 | 10185.63 |
| 7 | 146 | 2252 | 321.28 | 10141.67 |
| 7 | 150 | 2252 | 344.37 | 10122.06 |
| 7 | 142 | 2252 | 362.53 | 10109.76 |
| 7 | 152 | 2252 | 307.94 | 10109.46 |
| 7 | 147 | 2252 | 334.09 | 10109.22 |
| 7 | 151 | 2252 | 319.67 | 10107.72 |
| 7 | 156 | 2322 | 300.95 | 10100.14 |
| 7 | 162 | 2252 | 318.26 | 10086.17 |
| 7 | 144 | 2252 | 323.54 | 10063.36 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 20 | 67024 | 1094 | 104650 | 264975 |
| 0 | 10 | 60413 | 716 | 139419 | 136816 |
| 7 | 9 | 57885 | 997 | 153934 | 138199 |
| 0 | 9 | 54596 | 908 | 140263 | 140357 |
| 7 | 10 | 52829 | 766 | 109200 | 151510 |
| 0 | 20 | 51644 | 232 | 114113 | 224065 |
| 7 | 24 | 48479 | 962 | 66302 | 263504 |
| 7 | 6 | 44140 | 697 | 120098 | 128588 |
| 0 | 19 | 43074 | 333 | 113751 | 262268 |
| 7 | 22 | 40014 | 753 | 94228 | 224134 |
```
```

## 5. 待带出文件清单

| 文件 | 字节数 | sanitize_check.py |
|---|---:|---|
| `SUMMARY_phase3.md` | 1,243 | `[SAFE TO EXPORT]` |
| `REPORT_ll17.md` | 16,817 | `[SAFE TO EXPORT]` |
| `DIFF_ll17.json` | 41,071 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 16,458 | `[SAFE TO EXPORT]` |
| `DIFF_d07.json` | 40,035 | `[SAFE TO EXPORT]` |
| `REPORT_af01.md` | 16,990 | `[SAFE TO EXPORT]` |
| `DIFF_af01.json` | 41,727 | `[SAFE TO EXPORT]` |
| **合计** | **174,341** | 门禁输出：`[SAFE TO EXPORT] 7 file(s), total=174341 bytes (< 921600)` |

`export_ready` 内为这 7 个文件，无 `REMOVED_UNSAFE`；不含任何 CSV、`*_meta.txt` 或原始日志，总大小 174,341 字节，严格小于 900 KB。

## 数据侧要点（供你判断，非执行结论）

- **ll17（相对于 Round 16 的锁表 ×3 版本）**：总时长从 27144.476 ns 回落到 26279.6 ns，与 ESL 偏差从 38.49% 收窄回 **34.08%**；E2E 均值从 2688.894 ns 降到 2325.128 ns。`haLockFull` 从 0 回到 1,839,393，说明锁表已恢复为每 pipeline 192 的容量口径；`haAvgReadLatencyNs` 从 1869.247 ns 降到 **1612.478 ns**（本轮目标正是回退这一退化）。对照 Round 15（精确 1:2 权重、dat buf 已加）的 26,281.564 ns / 34.09% / 1222.535 ns：本轮时长与偏差基本持平，但读延迟仍偏高 390 ns，这部分残差可以结合 V-ring 2:3 权重默认开启来理解。
- **d07**：13,392.0 ns、偏差 5.85%，与 Round 16 完全一致，符合预期，因为该用例几乎无远端流量，`haLockFull`/`haDatBufFull` 均为 0。
- **af01**：19,057.6 ns、偏差 **13.44%**（Round 16 为 19,402.732 ns / 15.49%），小幅改善；`haLockFull` 201,663（Round 16 为 0）。
- 本轮只改动了锁表折算，V-ring 2:3 保持默认开启；如果要单独量化 2:3 的净效应，下一步可以把 `detour.cfg` 中的 `d2d_sllc_pg_vring_boost 0` 作为 A/B 对照组再运行一轮。
- 粘贴以打印输出为准，个别行的空白字符可能被规范化为单空格，数值与结构未改动；如需逐字节一致，直接取 `export_ready/` 下的原文件。
