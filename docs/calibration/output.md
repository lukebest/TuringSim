脱敏校验已通过：174,022 字节 < 900 KB，无文件被移除。现在打印汇总表和各用例的关键段落。





Round 15 四个步骤全部执行完成，脱敏校验通过。检查项已按更新后的标准全部通过。

---

## 1. 执行状态

| Step | 内容 | 退出码 / 结果 |
|---|---|---|
| 1a | 源码同步检查（37 项，逐条直接执行） | **全部 rc=0**（含 `pgVringBoost` 三项、`include/fabric/Endpoint.h` 的 `setOnSend`、`Endpoint.cpp` 的 `onSend_`） |
| 1b | `cmake` 配置 | 0 |
| 1c | `cmake --build --target simulator`（强制重编，09:30 链接出全新二进制） | 0 |
| 1d | `simulator` / `$ESL_DIR/sim` 可执行 | 0 / 0 |
| 1e | 用例发现 | ll17 `found=yes`、d07 `found=yes`、af01 `found=yes` |
| 1f | `df -h` Avail | 733G（ESL_DIR 与 OUT_DIR 同卷，均为 733G） |
| 2 | 三个用例的双侧重放与配对差分 | 全部 0（三个用例都复用缓存 ESL 产物，`stim_sys=on`，未触发 fallback） |
| 3 | `--summarize-dir` 生成 `SUMMARY_phase3.md` | 0 |
| 4 | 打包 `export_ready` + `sanitize_check.py` | 0，`[SAFE TO EXPORT] 7 file(s), total=174022 bytes (< 921600)` |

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
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 19402.4 (1) | 608.957 / 2868.0 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13382.364 (1) | 17.427 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 26281.564 (1) | 1755.441 / 8998.8 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635525/642674/56316/13225 | 846925.2 vs 846926.0 | 13343.2 vs 9336.5 | 423418/13225 vs 423420/9157 | 872897 vs 865630 | 115512/866360 |
| d07 | 469/1117937/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44412 vs 32820 | 0/18438 |
| ll17 | 2581066/1146/59530/93 | 860362.0 vs 860362.2 | 230.0 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 0/0 |
```

## 4. 各用例关键摘要（原样）

### === REPORT_ll17.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 26281.564 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 34.09%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720874/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581066/1146/59530/93 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 994/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/93 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1755.441 / 8998.8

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
| simulatedNs | 26281.564 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720874 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 1737.956 |
| cocAvgWriteResidencyNs | 3.552 |
| cocCoalesceSucc | 4046 |
| cocCoalesceFail | 13109 |
| cocSchdBufFull | 1100129 |
| cocLockTableFull | 581476 |
| cocTxReqBufFull | 17965 |
| cocIoStallCycles | 279120 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 375620 |
| cocBypassSchdFull | 859294 |
| cocReschedules | 218965 |
| haReadsIn | 2581066 |
| haWritesIn | 1146 |
| haTagHit | 994 |
| haTagMiss | 2580792 |
| haEvictions | 59530 |
| haDirtyWritebacks | 93 |
| haL2bRdBytes | 58880 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17664 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 93 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17664 |
| haHbmRowHit | 5240283 |
| haHbmRowMiss | 1633702 |
| haHbmRowConflict | 7955 |
| haHbmAct | 1656140 |
| haHbmPre | 29223 |
| haHbmRd | 6881388 |
| haHbmWr | 552 |
| haHbmRef | 85182 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 239.474 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haRxFull | 567052 |
| haPqFull | 231301 |
| haLockFull | 1431323 |
| haMergeFull | 0 |
| haLockConflicts | 30253 |
| haTxDatLimitStallCycles | 90253 |
| haTxDatFull | 2099545 |
| haDatBufFull | 160826 |
| haAvgReadLatencyNs | 1222.535 |
| haAvgWriteLatencyNs | 121.902 |
| dio3dTransactions | 4304590 |
| dio3dFlitsIn_REQ | 860643 |
| dio3dFlitsIn_SNP | 860951 |
| dio3dFlitsIn_DAT | 3442058 |
| dio3dCbusyMarks | 1755430 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.559 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581478 |
| sllcFlitsIn_REQ | 430308 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 860618 |
| sllcFlitsIn_DAT | 1720524 |
| sllcPldUtil | 0.3696 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.241 |
| averageSllcTransitCycles_RSP | 19.155 |
| averageSllcTransitCycles_DAT | 23.284 |
| maxSllcTransitCycles_DAT | 55 |
| ringHops | 0 |
| topFlitInjections | 5173760 |
| topFlitEjections | 5173760 |
| topEjectFailures | 1892 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 68 |
| topHighwayValidUtilAvg | 0.0685 |
| die0_EjectFailures | 412680 |
| die7_EjectFailures | 477242 |
| botEjectFailures | 889922 |
| botDetourFlits | 178310 |
| botL1SwapEntries | 17833 |
| botL2SwapEntries | 137 |
| botItagIssued | 2421 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1211 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 542.0 | 1755.441 | 8998.8 | 11067.2 | 19969.2 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.085 | 31.2 | 62.0 | 233.2 |
| s2_coc_fwd_ns | 1723685 | 0.0 | 3.6 | 21.195 | 7.6 | 42.8 | 13058.0 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.44 | 21.929 | 40.56 | 47.51 | 62.08 |
| s5_ha_mem_ns | 1725640 | 18.9 | 385.31 | 1594.044 | 8828.72 | 10907.05 | 13459.65 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 60.76 | 95.194 | 289.46 | 441.89 | 6087.26 |
| s6a_bot_ret_ns | 1725640 | 6.12 | 55.08 | 89.503 | 283.72 | 436.16 | 6081.66 |
| s6a_local_ns | 865161 | 6.12 | 30.05 | 40.638 | 99.19 | 229.44 | 4782.16 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 35.58 | 91.02 | 284.11 | 457.04 | 6045.39 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 34.59 | 34.725 | 57.85 | 98.47 | 1041.51 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.68 | 12.889 | 17.23 | 18.34 | 30.58 |
| s6a_remote_ns | 860479 | 22.8 | 89.68 | 138.634 | 334.99 | 511.21 | 6081.66 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.175 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.488 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.123 | 10.8 | 12.0 | 20.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 664.97 | 521.25 | 75.87 | 228.74 |
| 6000 | 299505 | 1733.44 | 1510.17 | 110.53 | 326.4 |
| 8000 | 290348 | 1985.41 | 1825.42 | 93.78 | 291.18 |
| 10000 | 296178 | 2034.03 | 1879.93 | 90.34 | 287.54 |
| 12000 | 302268 | 2047.56 | 1903.02 | 86.02 | 279.22 |
| 14000 | 268862 | 1897.77 | 1759.77 | 80.02 | 265.58 |
| 16000 | 25833 | 1605.07 | 1457.89 | 60.8 | 185.36 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 53 | 9128 | 108.76 | 6081.66 |
| 0 | 48 | 9178 | 133.21 | 5752.21 |
| 0 | 51 | 9196 | 72.66 | 5589.14 |
| 0 | 52 | 9168 | 116.83 | 5279.56 |
| 0 | 50 | 9104 | 121.5 | 5184.71 |
| 7 | 113 | 9218 | 85.55 | 4809.78 |
| 0 | 54 | 9148 | 88.82 | 4782.16 |
| 7 | 160 | 9092 | 86.07 | 4690.98 |
| 0 | 43 | 9192 | 78.78 | 4644.46 |
| 0 | 32 | 9128 | 108.98 | 4523.38 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 15 | 62577 | 1254 | 37353 | 434948 |
| 0 | 17 | 60148 | 1387 | 35405 | 432295 |
| 7 | 23 | 56567 | 785 | 35933 | 434120 |
| 7 | 19 | 55768 | 1093 | 40155 | 432620 |
| 0 | 13 | 54662 | 1307 | 30226 | 416305 |
| 7 | 24 | 54106 | 794 | 31385 | 378906 |
| 0 | 18 | 53820 | 1285 | 30746 | 382739 |
| 0 | 21 | 53792 | 1182 | 37050 | 432811 |
| 7 | 16 | 52922 | 1187 | 34580 | 382729 |
| 7 | 20 | 52268 | 853 | 30853 | 382475 |
```

### === REPORT_d07.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 13382.364 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 5.92%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=435/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 469/1117937/22075/22070 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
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
| simulatedNs | 13382.364 |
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
| cocAvgReadResidencyNs | 452.43 |
| cocAvgWriteResidencyNs | 2.044 |
| cocCoalesceSucc | 2929 |
| cocCoalesceFail | 1086 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38673 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1086 |
| haReadsIn | 469 |
| haWritesIn | 1117937 |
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
| haHbmRowHit | 163957 |
| haHbmRowMiss | 12689 |
| haHbmRowConflict | 2 |
| haHbmAct | 12697 |
| haHbmPre | 16 |
| haHbmRd | 112 |
| haHbmWr | 176536 |
| haHbmRef | 60621 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 139.607 |
| haHbmAvgWriteLatencyNs | 44.001 |
| haRxFull | 4376 |
| haPqFull | 550 |
| haLockFull | 0 |
| haMergeFull | 604502 |
| haLockConflicts | 2965 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 388.488 |
| haAvgWriteLatencyNs | 314.566 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3347907 |
| dio3dTxBlockedCycles | 18438 |
| averageDio3dTransitCycles_DAT | 10.108 |
| maxDio3dTransitCycles_DAT | 65 |
| sllcTransactions | 771309 |
| sllcFlitsIn_REQ | 190010 |
| sllcFlitsIn_SNP | 190081 |
| sllcFlitsIn_RSP | 380091 |
| sllcFlitsIn_DAT | 44412 |
| sllcPldUtil | 0.0583 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.067 |
| maxSllcTransitCycles_DAT | 23 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6097 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 11 |
| topHighwayValidUtilAvg | 0.1157 |
| die0_EjectFailures | 3762 |
| die7_EjectFailures | 3823 |
| botEjectFailures | 7585 |
| botDetourFlits | 53292 |
| botL1SwapEntries | 86 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1258 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.427 | 22.8 | 46.0 | 1857.6 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739967 | 0.0 | 2.0 | 2.708 | 2.4 | 5.2 | 1381.2 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.813 | 40.48 | 47.41 | 55.57 |
| s5_ha_mem_ns | 741244 | 9.45 | 197.94 | 210.605 | 469.82 | 527.65 | 1606.84 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.26 | 35.612 | 61.56 | 85.44 | 102.17 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.61 | 23.584 | 43.1 | 50.08 | 95.37 |
| s6a_local_ns | 740974 | 6.12 | 23.6 | 23.572 | 43.1 | 50.05 | 56.86 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.572 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.535 | 52.0 | 55.94 | 55.94 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.52 | 51.4 | 56.673 | 84.3 | 95.37 | 95.37 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.032 | 4.4 | 4.4 | 6.0 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.734 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.56 | 287.08 | 29.01 | 54.54 |
| 4000 | 178865 | 17.13 | 43.36 | 23.53 | 43.08 |
| 6000 | 180817 | 15.4 | 142.01 | 23.55 | 43.09 |
| 8000 | 180002 | 14.8 | 257.75 | 23.56 | 43.09 |
| 10000 | 180000 | 14.79 | 374.95 | 23.6 | 43.11 |
| 12000 | 18559 | 14.81 | 428.53 | 23.56 | 43.12 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 84.82 | 95.37 |
| 7 | 94 | 63 | 42.11 | 84.3 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 0 | 47 | 70 | 31.72 | 76.01 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 7 | 119 | 110 | 26.45 | 56.48 |
| 0 | 6 | 280 | 33.72 | 54.87 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 19 | 363 | 1 | 14 | 216824 |
| 0 | 18 | 341 | 1 | 11 | 218340 |
| 7 | 19 | 310 | 0 | 0 | 232062 |
| 7 | 15 | 277 | 0 | 0 | 235871 |
| 7 | 27 | 274 | 0 | 0 | 204294 |
| 0 | 13 | 259 | 0 | 0 | 232954 |
| 0 | 25 | 257 | 0 | 0 | 236137 |
| 7 | 13 | 250 | 0 | 0 | 219793 |
| 7 | 25 | 250 | 0 | 0 | 221637 |
| 0 | 17 | 249 | 0 | 0 | 234985 |
```

### === REPORT_af01.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 19402.4 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 15.49%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423808/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635525/642674/56316/13225 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 870/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/13225 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 608.957 / 2868.0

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
| simulatedNs | 19402.4 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423808 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1166.136 |
| cocAvgWriteResidencyNs | 2.509 |
| cocCoalesceSucc | 3053 |
| cocCoalesceFail | 1141 |
| cocSchdBufFull | 47337 |
| cocLockTableFull | 246960 |
| cocTxReqBufFull | 55539 |
| cocIoStallCycles | 76864 |
| cocRateLimitStallCycles | 151589 |
| cocBypassLockFull | 122728 |
| cocBypassSchdFull | 6851 |
| cocReschedules | 125373 |
| haReadsIn | 635525 |
| haWritesIn | 642674 |
| haTagHit | 870 |
| haTagMiss | 1058735 |
| haEvictions | 56316 |
| haDirtyWritebacks | 13225 |
| haL2bRdBytes | 3415872 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3382528 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 13225 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3382528 |
| haHbmRowHit | 3071567 |
| haHbmRowMiss | 418780 |
| haHbmRowConflict | 2381 |
| haHbmAct | 425502 |
| haHbmPre | 10650 |
| haHbmRd | 3387024 |
| haHbmWr | 105704 |
| haHbmRef | 80093 |
| haHbmWrDrains | 9 |
| haHbmAvgReadLatencyNs | 189.754 |
| haHbmAvgWriteLatencyNs | 35.53 |
| haRxFull | 252211 |
| haPqFull | 0 |
| haLockFull | 213147 |
| haMergeFull | 300539 |
| haLockConflicts | 2288 |
| haTxDatLimitStallCycles | 64483 |
| haTxDatFull | 2617659 |
| haDatBufFull | 23920 |
| haAvgReadLatencyNs | 845.341 |
| haAvgWriteLatencyNs | 1114.314 |
| dio3dTransactions | 2331947 |
| dio3dFlitsIn_REQ | 423966 |
| dio3dFlitsIn_SNP | 423922 |
| dio3dFlitsIn_DAT | 3388193 |
| dio3dCbusyMarks | 2724288 |
| dio3dTxBlockedCycles | 866360 |
| averageDio3dTransitCycles_DAT | 14.413 |
| maxDio3dTransitCycles_DAT | 4455 |
| sllcTransactions | 1078877 |
| sllcFlitsIn_REQ | 215089 |
| sllcFlitsIn_SNP | 215222 |
| sllcFlitsIn_RSP | 430311 |
| sllcFlitsIn_DAT | 872897 |
| sllcPldUtil | 0.2535 |
| sllcTxBlockedCycles | 115512 |
| averageSllcTransitCycles_REQ | 19.121 |
| averageSllcTransitCycles_RSP | 19.076 |
| averageSllcTransitCycles_DAT | 30.663 |
| maxSllcTransitCycles_DAT | 17012 |
| ringHops | 0 |
| topFlitInjections | 4667535 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3246 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 14 |
| topEtagHits | 65 |
| topHighwayValidUtilAvg | 0.0838 |
| die0_EjectFailures | 547202 |
| die7_EjectFailures | 480498 |
| botEjectFailures | 1027700 |
| botDetourFlits | 89234 |
| botL1SwapEntries | 17577 |
| botL2SwapEntries | 2252 |
| botItagIssued | 6064 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1242 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 170.0 | 608.957 | 2868.0 | 6324.0 | 11361.2 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.942 | 49.2 | 89.6 | 267.6 |
| s2_coc_fwd_ns | 849666 | 0.0 | 3.6 | 9.393 | 44.0 | 164.0 | 1272.0 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.808 | 40.47 | 47.4 | 52.91 |
| s5_ha_mem_ns | 850941 | 9.45 | 404.21 | 1038.206 | 3982.07 | 5974.22 | 10810.86 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 88.02 | 197.275 | 696.63 | 1564.46 | 10226.68 |
| s6a_bot_ret_ns | 850941 | 6.12 | 33.11 | 107.109 | 439.49 | 1144.49 | 10219.88 |
| s6a_local_ns | 638943 | 6.12 | 26.22 | 54.143 | 206.08 | 656.71 | 3648.06 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 44.48 | 142.702 | 498.73 | 998.02 | 9816.74 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 40.66 | 106.887 | 455.6 | 1221.22 | 9949.24 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 17.153 | 17.24 | 100.08 | 9458.67 |
| s6a_remote_ns | 211998 | 26.14 | 119.74 | 266.742 | 890.83 | 1965.2 | 10219.88 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.106 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.736 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.791 | 13.2 | 16.8 | 72.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.27 | 238.07 | 29.19 | 54.74 |
| 4000 | 168860 | 697.82 | 480.73 | 131.67 | 400.38 |
| 6000 | 201990 | 602.34 | 634.2 | 123.67 | 552.79 |
| 8000 | 150410 | 681.15 | 1330.4 | 120.7 | 583.06 |
| 10000 | 193218 | 797.32 | 1381.18 | 106.3 | 468.34 |
| 12000 | 129972 | 160.59 | 1561.02 | 35.51 | 81.9 |
| 14000 | 3611 | 14.1 | 1001.71 | 23.59 | 43.13 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 162 | 2252 | 262.22 | 10219.88 |
| 7 | 151 | 2252 | 342.93 | 10127.24 |
| 7 | 157 | 2252 | 242.69 | 10109.92 |
| 7 | 145 | 2252 | 280.96 | 10101.41 |
| 7 | 165 | 2252 | 215.77 | 10086.33 |
| 7 | 148 | 2252 | 371.65 | 10099.81 |
| 7 | 156 | 2322 | 256.16 | 10099.23 |
| 7 | 160 | 2252 | 296.08 | 10091.52 |
| 7 | 152 | 2252 | 284.13 | 10077.55 |
| 7 | 153 | 2252 | 279.95 | 10073.23 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 20 | 68486 | 984 | 100984 | 262810 |
| 0 | 10 | 61703 | 848 | 146449 | 134868 |
| 0 | 9 | 56460 | 1020 | 143574 | 138853 |
| 7 | 9 | 56117 | 951 | 149818 | 135102 |
| 7 | 10 | 55665 | 767 | 116277 | 149590 |
| 0 | 20 | 54781 | 241 | 128786 | 219765 |
| 0 | 19 | 46595 | 295 | 127535 | 260682 |
| 0 | 5 | 43818 | 893 | 112641 | 128574 |
| 0 | 13 | 43462 | 656 | 98218 | 293129 |
| 7 | 19 | 42310 | 458 | 76114 | 287102 |
```
```

## 5. 待带出文件清单

| 文件 | 字节数 | sanitize_check.py |
|---|---:|---|
| `SUMMARY_phase3.md` | 1,243 | `[SAFE TO EXPORT]` |
| `REPORT_ll17.md` | 16,795 | `[SAFE TO EXPORT]` |
| `DIFF_ll17.json` | 41,056 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 16,467 | `[SAFE TO EXPORT]` |
| `DIFF_d07.json` | 40,045 | `[SAFE TO EXPORT]` |
| `REPORT_af01.md` | 16,984 | `[SAFE TO EXPORT]` |
| `DIFF_af01.json` | 41,432 | `[SAFE TO EXPORT]` |
| **合计** | **174,022** | 脱敏门禁：`[SAFE TO EXPORT] 7 file(s), total=174022 bytes (< 921600)` |

`export_ready` 内共 7 个文件，没有 `REMOVED_UNSAFE`；不包含任何 CSV、`*_meta.txt` 或原始日志，总大小为 174,022 字节，严格小于 900 KB。

## 数据侧要点（供你判断，非执行结论）

- ll17 的 Moon 仿真总时长从上一轮的 27,826.688 ns 降到 26,281.564 ns，与 ESL 的差异从 41.97% 收窄到 34.09%，E2E 均值从 2501.157 ns 降到 1755.441 ns。`haDatBufFull` 新计数器在该用例为 160,826 且 `haTxDatFull` 为 2,099,545，说明 dat buffer 与 TX DAT 两条背压路径都已被触发。
- af01 的总时长从 18,666.8 ns 升至 19,402.4 ns，与 ESL 的差异从 11.11% 升到 15.49%；`haDatBufFull` 为 23,920。d07 基本持平（13,382.364 vs 上一轮 13,382.4，差异 5.92%，`haDatBufFull` 为 0）。
- `export_ready` 已被 Step 4 清空并重建，内容为本轮产物。我粘贴第 3、4 节时以打印输出为准，仅个别行的空白字符在转写时可能被规范化为单空格，数值与结构未改动。如需完全逐字节一致的文本，请直接取 `export_ready/` 下的原文件。
