三个用例全部完成（`esl_rc=0 / moon_rc=0 / diff_rc=0`）。执行 Step 3。







## 1. 执行状态

- **Step 1：退出码 0**。Round 10 代码标记检查（`WriteBackFull`、`p_write_bypass_en`、`p_dir_global_set_en`、`writeBackDmc`、`multiDieD2d`、`[progress]`、`slotAvailable`、`close_page_ap`、`hbm.close_page_ap=1`、`case/mbtest_`、`haProxy=auto`）全部 rc=0；CMake 配置 rc=0；`simulator` **实际重编 14 个目标**（含 HbmConfig、Dmc、Hbm、HomeAgent、环网接口）并链接成功；MoonSim simulator、ESL sim 可执行检查 rc=0。
  - 用例发现：`ll17 found=yes`、`d07 found=yes`、`af01 found=yes`
  - `df` Avail：ESL 侧 **733G**，OUT_DIR 侧 **733G**
- **Step 2：退出码 0**。三份 ESL 全量产物均完整并命中复用（`reuse=1`），仅重跑 MoonSim 与配对差分；三个用例均 `esl_rc=0 / moon_rc=0 / diff_rc=0`，且 **三例均已正常排空（drained=1）**：
  - `ll17`：Moon 26268.4 ns（ESL 19600.0 ns，diff 34.02%）
  - `d07`：Moon 13504.4 ns（ESL 14224.0 ns，diff 5.06%）
  - `af01`：Moon 17506.216 ns（ESL 16800.0 ns，diff 4.2%）；上一轮在 60000 ns 上限仍未排空，本轮已正常收尾。
  - 执行前已清理上一轮遗留的 DIFF/REPORT/SUMMARY，避免旧结果污染本轮汇总。
- **Step 3：退出码 0**。生成 `SUMMARY_phase3.md`（`Cases summarized: 3`）。
- **Step 4：退出码 0**。`sanitize_check.py` 全部通过，待带出文件共 7 个、总计 **168,561 bytes**（严格小于 900 KB）。

## 2. 逐用例 `CASE_STATUS` 清单

```text
CASE_STATUS case=ll17 reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 reuse=1 stim_sys=on exit_cycle=42000 esl_rc=0 moon_rc=0 diff_rc=0
```

## 3. `SUMMARY_phase3.md` 完整内容

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 17506.216 (1) | 443.178 / 1725.2 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13504.4 (1) | 17.429 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 26268.4 (1) | 2488.437 / 8472.4 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635523/642152/56317/12098 | 846925.5 vs 846926.0 | 12216.2 vs 9336.5 | 423420/12098 vs 423420/9157 | 870811 vs 865630 | 67170/268478 |
| d07 | 468/1117934/22075/22070 | 737451.2 vs 700904.0 | 22217.8 vs 15325.9 | 44/22070 vs 45/15890 | 44400 vs 32820 | 0/0 |
| ll17 | 2581060/1146/59259/93 | 860362.0 vs 860362.2 | 228.5 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 200892/0 |
```

## 4. 各用例关键摘要正文

```text
=== REPORT_ll17.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 26268.4 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 34.02%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720868/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581060/1146/59259/93 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 988/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/93 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2488.437 / 8472.4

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
| simulatedNs | 26268.4 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720868 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 2471.205 |
| cocAvgWriteResidencyNs | 6.553 |
| cocCoalesceSucc | 4052 |
| cocCoalesceFail | 36587 |
| cocSchdBufFull | 1014938 |
| cocLockTableFull | 793526 |
| cocTxReqBufFull | 14717 |
| cocIoStallCycles | 276930 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 538235 |
| cocBypassSchdFull | 772929 |
| cocReschedules | 291878 |
| haReadsIn | 2581060 |
| haWritesIn | 1146 |
| haTagHit | 988 |
| haTagMiss | 2580792 |
| haEvictions | 59259 |
| haDirtyWritebacks | 93 |
| haL2bRdBytes | 58496 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17664 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 93 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17664 |
| haHbmRowHit | 5194636 |
| haHbmRowMiss | 1686917 |
| haHbmRowConflict | 387 |
| haHbmAct | 1689348 |
| haHbmPre | 8996 |
| haHbmRd | 6881388 |
| haHbmWr | 552 |
| haHbmRef | 90536 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 108.299 |
| haHbmAvgWriteLatencyNs | 27.221 |
| haRxFull | 1562062 |
| haPqFull | 1272239 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 3898 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 876.269 |
| haAvgWriteLatencyNs | 221.825 |
| dio3dTransactions | 4304572 |
| dio3dFlitsIn_REQ | 860639 |
| dio3dFlitsIn_SNP | 860949 |
| dio3dFlitsIn_DAT | 3442052 |
| dio3dCbusyMarks | 1589181 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.434 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 3441670 |
| sllcFlitsIn_REQ | 430308 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 1720810 |
| sllcFlitsIn_DAT | 1720524 |
| sllcPldUtil | 0.3846 |
| sllcTxBlockedCycles | 200892 |
| averageSllcTransitCycles_REQ | 19.291 |
| averageSllcTransitCycles_RSP | 21.067 |
| averageSllcTransitCycles_DAT | 30.164 |
| maxSllcTransitCycles_DAT | 5065 |
| ringHops | 0 |
| topFlitInjections | 5173748 |
| topFlitEjections | 5173760 |
| topEjectFailures | 3024 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 7 |
| topEtagHits | 102 |
| topHighwayValidUtilAvg | 0.0686 |
| die0_EjectFailures | 710821 |
| die7_EjectFailures | 738064 |
| botEjectFailures | 1448885 |
| botDetourFlits | 289837 |
| botL1SwapEntries | 35652 |
| botL2SwapEntries | 3486 |
| botItagIssued | 5454 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1531 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1560.0 | 2488.437 | 8472.4 | 11089.2 | 19111.2 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.231 | 31.6 | 64.8 | 340.0 |
| s2_coc_fwd_ns | 1723703 | 0.0 | 3.6 | 23.585 | 10.0 | 314.4 | 14411.2 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.44 | 21.923 | 40.56 | 47.51 | 70.89 |
| s5_ha_mem_ns | 1725640 | 18.9 | 1155.37 | 1218.777 | 2243.46 | 4141.09 | 5147.45 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 11.02 | 104.47 | 1201.497 | 6855.1 | 9715.66 | 14262.96 |
| s6a_bot_ret_ns | 1725640 | 6.12 | 98.7 | 1195.404 | 6848.53 | 9709.79 | 14257.76 |
| s6a_local_ns | 865161 | 6.12 | 39.49 | 1103.996 | 6779.0 | 9608.81 | 14160.26 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 179.03 | 1201.557 | 6839.35 | 9708.87 | 14142.42 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.66 | 35.79 | 69.015 | 239.28 | 755.86 | 10546.44 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 12.23 | 16.737 | 19.46 | 89.52 | 2816.14 |
| s6a_remote_ns | 860479 | 22.82 | 235.27 | 1287.309 | 6920.23 | 9813.23 | 14257.76 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.131 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.473 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 6.8 | 7.029 | 10.8 | 12.0 | 18.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.68 | 249.05 | 29.35 | 53.08 |
| 2000 | 2298 | 417.34 | 218.16 | 28.41 | 54.32 |
| 4000 | 239748 | 404.39 | 272.88 | 63.45 | 200.17 |
| 6000 | 299505 | 1183.29 | 763.42 | 349.8 | 676.83 |
| 8000 | 290348 | 2307.61 | 1062.57 | 1162.42 | 9131.32 |
| 10000 | 296178 | 3304.19 | 1339.42 | 1880.03 | 8418.09 |
| 12000 | 302268 | 3754.12 | 1714.6 | 1968.45 | 7097.73 |
| 14000 | 268862 | 3630.1 | 1996.51 | 1568.18 | 5763.69 |
| 16000 | 25833 | 3184.18 | 1864.78 | 1231.88 | 4899.79 |

=== REPORT_d07.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 13504.4 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 5.06%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=434/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 468/1117934/22075/22070 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 630/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/22070 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.429 / 22.8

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
| simulatedNs | 13504.4 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 741244 |
| stimResponses | 741244 |
| cocReadsIn | 3364 |
| cocReadsOut | 434 |
| cocWritesIn | 737880 |
| cocWritesOut | 737880 |
| cocReadBytesIn | 307456 |
| cocWriteBytesIn | 188782080 |
| cocAvgReadResidencyNs | 452.245 |
| cocAvgWriteResidencyNs | 2.047 |
| cocCoalesceSucc | 2930 |
| cocCoalesceFail | 1088 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38677 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1088 |
| haReadsIn | 468 |
| haWritesIn | 1117934 |
| haTagHit | 630 |
| haTagMiss | 737718 |
| haEvictions | 22075 |
| haDirtyWritebacks | 22070 |
| haL2bRdBytes | 5687744 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3584 |
| haDmcWrBytes | 5649152 |
| haHbmRdReqs | 44 |
| haHbmWrReqs | 22070 |
| haHbmRdBytes | 3584 |
| haHbmWrBytes | 5649152 |
| haHbmRowHit | 164497 |
| haHbmRowMiss | 12149 |
| haHbmRowConflict | 2 |
| haHbmAct | 12157 |
| haHbmPre | 15 |
| haHbmRd | 112 |
| haHbmWr | 176536 |
| haHbmRef | 60598 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 140.214 |
| haHbmAvgWriteLatencyNs | 44.339 |
| haRxFull | 236726 |
| haPqFull | 586 |
| haLockFull | 0 |
| haMergeFull | 723183 |
| haLockConflicts | 2983 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 389.119 |
| haAvgWriteLatencyNs | 326.775 |
| dio3dTransactions | 2214908 |
| dio3dFlitsIn_REQ | 369167 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950379 |
| dio3dCbusyMarks | 3312200 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771334 |
| sllcFlitsIn_REQ | 190018 |
| sllcFlitsIn_SNP | 190070 |
| sllcFlitsIn_RSP | 380122 |
| sllcFlitsIn_DAT | 44400 |
| sllcPldUtil | 0.0577 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.091 |
| maxSllcTransitCycles_DAT | 26 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6097 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 11 |
| topHighwayValidUtilAvg | 0.1146 |
| die0_EjectFailures | 3227 |
| die7_EjectFailures | 3200 |
| botEjectFailures | 6427 |
| botDetourFlits | 65554 |
| botL1SwapEntries | 56 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1252 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.429 | 22.8 | 46.0 | 1856.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739966 | 0.0 | 2.0 | 2.711 | 2.4 | 5.2 | 1380.4 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.81 | 40.48 | 47.4 | 53.25 |
| s5_ha_mem_ns | 741244 | 9.45 | 338.05 | 350.817 | 643.85 | 812.87 | 1602.95 |
| s6_bot_3dio_coc_ret_ns | 3364 | 11.02 | 34.31 | 35.612 | 61.27 | 86.01 | 100.97 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.72 | 23.725 | 43.37 | 50.21 | 94.17 |
| s6a_local_ns | 740974 | 6.12 | 23.72 | 23.713 | 43.2 | 50.18 | 54.87 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.563 | 37.25 | 37.81 | 37.81 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.66 | 32.48 | 27.677 | 51.91 | 55.28 | 55.28 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 35.92 | 51.4 | 56.806 | 80.82 | 94.17 | 94.17 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.031 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.733 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.68 | 249.05 | 29.35 | 53.08 |
| 2000 | 2401 | 529.56 | 287.05 | 29.02 | 54.54 |
| 4000 | 178865 | 17.13 | 155.76 | 23.64 | 43.16 |
| 6000 | 180817 | 15.41 | 285.65 | 23.71 | 43.38 |
| 8000 | 180002 | 14.8 | 407.11 | 23.72 | 43.21 |
| 10000 | 180000 | 14.79 | 530.91 | 23.74 | 43.21 |
| 12000 | 18559 | 14.81 | 584.54 | 23.65 | 43.16 |

=== REPORT_af01.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 17506.216 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 4.2%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423806/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635523/642152/56317/12098 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 866/1058737 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423420/12098 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 443.178 / 1725.2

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
| simulatedNs | 17506.216 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423806 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 835.27 |
| cocAvgWriteResidencyNs | 2.518 |
| cocCoalesceSucc | 3055 |
| cocCoalesceFail | 1144 |
| cocSchdBufFull | 55294 |
| cocLockTableFull | 217537 |
| cocTxReqBufFull | 52440 |
| cocIoStallCycles | 77108 |
| cocRateLimitStallCycles | 148857 |
| cocBypassLockFull | 83405 |
| cocBypassSchdFull | 8672 |
| cocReschedules | 135276 |
| haReadsIn | 635523 |
| haWritesIn | 642152 |
| haTagHit | 866 |
| haTagMiss | 1058737 |
| haEvictions | 56317 |
| haDirtyWritebacks | 12098 |
| haL2bRdBytes | 3127360 |
| haL2bWrBytes | 216812928 |
| haDmcRdBytes | 108384896 |
| haDmcWrBytes | 3094272 |
| haHbmRdReqs | 423420 |
| haHbmWrReqs | 12098 |
| haHbmRdBytes | 108384896 |
| haHbmWrBytes | 3094272 |
| haHbmRowHit | 3061180 |
| haHbmRowMiss | 420052 |
| haHbmRowConflict | 2492 |
| haHbmAct | 426593 |
| haHbmPre | 10510 |
| haHbmRd | 3387028 |
| haHbmWr | 96696 |
| haHbmRef | 72389 |
| haHbmWrDrains | 16 |
| haHbmAvgReadLatencyNs | 149.062 |
| haHbmAvgWriteLatencyNs | 31.324 |
| haRxFull | 476758 |
| haPqFull | 88982 |
| haLockFull | 0 |
| haMergeFull | 296717 |
| haLockConflicts | 2245 |
| haTxDatLimitStallCycles | 35 |
| haAvgReadLatencyNs | 463.667 |
| haAvgWriteLatencyNs | 737.348 |
| dio3dTransactions | 2331941 |
| dio3dFlitsIn_REQ | 423969 |
| dio3dFlitsIn_SNP | 423917 |
| dio3dFlitsIn_DAT | 3388191 |
| dio3dCbusyMarks | 2657701 |
| dio3dTxBlockedCycles | 268478 |
| averageDio3dTransitCycles_DAT | 11.675 |
| maxDio3dTransitCycles_DAT | 5253 |
| sllcTransactions | 1289028 |
| sllcFlitsIn_REQ | 214952 |
| sllcFlitsIn_SNP | 214837 |
| sllcFlitsIn_RSP | 641506 |
| sllcFlitsIn_DAT | 870811 |
| sllcPldUtil | 0.2858 |
| sllcTxBlockedCycles | 67170 |
| averageSllcTransitCycles_REQ | 19.159 |
| averageSllcTransitCycles_RSP | 19.216 |
| averageSllcTransitCycles_DAT | 27.187 |
| maxSllcTransitCycles_DAT | 2200 |
| ringHops | 0 |
| topFlitInjections | 4667518 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3391 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 26 |
| topEtagHits | 81 |
| topHighwayValidUtilAvg | 0.0928 |
| die0_EjectFailures | 347927 |
| die7_EjectFailures | 204271 |
| botEjectFailures | 552198 |
| botDetourFlits | 126267 |
| botL1SwapEntries | 11672 |
| botL2SwapEntries | 786 |
| botItagIssued | 3667 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1355 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 168.8 | 443.178 | 1725.2 | 3215.2 | 5591.2 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 15.033 | 49.2 | 91.6 | 303.2 |
| s2_coc_fwd_ns | 849669 | 0.0 | 3.6 | 9.389 | 44.0 | 166.0 | 1171.2 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.811 | 40.48 | 47.41 | 68.17 |
| s5_ha_mem_ns | 850941 | 9.45 | 434.24 | 733.366 | 2855.62 | 3671.82 | 5026.24 |
| s6_bot_3dio_coc_ret_ns | 426861 | 11.02 | 79.41 | 212.35 | 950.88 | 1650.08 | 5087.81 |
| s6a_bot_ret_ns | 850941 | 6.12 | 32.0 | 114.698 | 591.9 | 1349.58 | 5081.41 |
| s6a_local_ns | 638943 | 6.12 | 25.76 | 59.517 | 179.78 | 1006.61 | 3912.14 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 40.59 | 180.973 | 826.21 | 1442.82 | 3643.46 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.66 | 41.52 | 84.937 | 346.43 | 861.94 | 3867.66 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 11.12 | 15.099 | 17.79 | 76.73 | 1223.2 |
| s6a_remote_ns | 211998 | 26.18 | 109.14 | 281.01 | 1082.32 | 1803.77 | 5081.41 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.121 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.764 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.89 | 13.6 | 17.2 | 54.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.68 | 249.05 | 29.35 | 53.08 |
| 2000 | 2280 | 466.93 | 238.6 | 29.3 | 54.74 |
| 4000 | 168860 | 644.99 | 400.89 | 182.99 | 791.35 |
| 6000 | 201990 | 375.3 | 656.69 | 162.81 | 917.14 |
| 8000 | 150410 | 541.34 | 1126.95 | 75.21 | 232.17 |
| 10000 | 193218 | 503.73 | 796.89 | 90.33 | 346.0 |
| 12000 | 129972 | 94.92 | 758.82 | 37.55 | 67.06 |
| 14000 | 3611 | 14.1 | 253.74 | 23.48 | 43.06 |
```

## 5. 待带出文件清单

| 文件名 | 字节数 | `sanitize_check.py` 校验结果 |
| --- | ---: | --- |
| `DIFF_af01.json` | 40,113 | `[SAFE TO EXPORT]` |
| `DIFF_d07.json` | 38,804 | `[SAFE TO EXPORT]` |
| `DIFF_ll17.json` | 39,951 | `[SAFE TO EXPORT]` |
| `REPORT_af01.md` | 16,306 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 15,920 | `[SAFE TO EXPORT]` |
| `REPORT_ll17.md` | 16,226 | `[SAFE TO EXPORT]` |
| `SUMMARY_phase3.md` | 1,241 | `[SAFE TO EXPORT]` |

- 合计：**168,561 bytes < 921,600 bytes（900 KB）**，目录内共 7 个文件。
- `$EXPORT_DIR` 内无任何原始 CSV、`*_meta.txt` 或原始日志（已审计：0 个）。
- 本次未读取或引用内部 ESL 源码，未修改任何内部 ESL 源码或 MoonSim 源码。
