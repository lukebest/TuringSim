三个用例全部完成（`esl_rc=0 / moon_rc=0 / diff_rc=0`），已生成 3 份 REPORT 与 DIFF。继续 Step 3。





三个用例已全部完成并生成报告。做最后的逐文件脱敏审计，然后按模板汇报。







## 1. 执行状态

- **Step 1：退出码 0**。Round 9 代码标记检查（`WriteBackFull`、`p_write_bypass_en`、`p_dir_global_set_en`、`writeBackDmc`、`multiDieD2d`、`[progress]`、`case/mbtest_`、`haProxy=auto`）全部 rc=0；CMake 配置 rc=0；`simulator` **实际重编 5 个目标**（含 HomeAgent、CoreProtocol、SllcLink）并链接成功；MoonSim simulator、ESL sim 可执行检查 rc=0。
  - 用例发现：`ll17 found=yes`、`d07 found=yes`、`af01 found=yes`
  - `df` Avail：ESL 侧 **735G**，OUT_DIR 侧 **735G**
- **Step 2：退出码 0**。三份 ESL 全量产物均完整并命中复用（`reuse=1`），仅重跑 MoonSim 与配对差分；三个用例均 `esl_rc=0 / moon_rc=0 / diff_rc=0`。
  - `ll17`：MoonSim 正常排空（drained=1），模拟时长 22747.2 ns，diff 正常。
  - `d07`：MoonSim 正常排空（drained=1），模拟时长 13545.828 ns，diff 正常。
  - `af01`：MoonSim 在 `maxNs=60000` 上限收尾（drained=0，inFlightAtEnd=3191，leakedFlits=3014），模拟时长 60000.0 ns；进程正常退出并产出统计，diff 正常完成。该用例在本轮上限内仍未排空，建议结合报告关注其 HA/远端路径。
- **Step 3：退出码 0**。生成 `SUMMARY_phase3.md`（`Cases summarized: 3`）。
- **Step 4：退出码 0**。`sanitize_check.py` 全部通过，待带出文件共 7 个、总计 **168,455 bytes**（严格小于 900 KB）。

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
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 60000.0 (0) | 844.556 / 3860.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13545.828 (1) | 17.367 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 22747.2 (1) | 1958.975 / 3590.8 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 632853/628515/48656/10178 | 812039.2 vs 846926.0 | 10298.0 vs 191.0 | 418060/10036 vs 423420/64007 | 850473 vs 865630 | 245004/1564952 |
| d07 | 468/1117936/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 162.2 | 43/22070 vs 45/111230 | 44408 vs 32820 | 0/0 |
| ll17 | 2581069/1145/59195/92 | 860362.0 vs 860362.2 | 230.0 vs 239.2 | 1720359/92 vs 1720363/518 | 1720520 vs 1720552 | 20039/0 |
```

## 4. 各用例关键摘要正文

```text
=== REPORT_ll17.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 22747.2 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 16.06%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720877/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581069/1145/59195/92 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 998/2580791 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720359/92 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1958.975 / 3590.8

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
| simulatedNs | 22747.2 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720877 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 1941.356 |
| cocAvgWriteResidencyNs | 4.338 |
| cocCoalesceSucc | 4043 |
| cocCoalesceFail | 42463 |
| cocSchdBufFull | 983482 |
| cocLockTableFull | 841598 |
| cocTxReqBufFull | 11906 |
| cocIoStallCycles | 276972 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 571571 |
| cocBypassSchdFull | 739864 |
| cocReschedules | 312490 |
| haReadsIn | 2581069 |
| haWritesIn | 1145 |
| haTagHit | 998 |
| haTagMiss | 2580791 |
| haEvictions | 59195 |
| haDirtyWritebacks | 92 |
| haL2bRdBytes | 58880 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204352 |
| haDmcWrBytes | 17408 |
| haHbmRdReqs | 1720359 |
| haHbmWrReqs | 92 |
| haHbmRdBytes | 220204352 |
| haHbmWrBytes | 17408 |
| haHbmRowHit | 5258233 |
| haHbmRowMiss | 77931 |
| haHbmRowConflict | 1545766 |
| haHbmAct | 1624727 |
| haHbmPre | 1608327 |
| haHbmRd | 6881386 |
| haHbmWr | 544 |
| haHbmRef | 90477 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 121.228 |
| haHbmAvgWriteLatencyNs | 20.386 |
| haRxFull | 1571336 |
| haPqFull | 1452358 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 3877 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 1216.035 |
| haAvgWriteLatencyNs | 152.318 |
| dio3dTransactions | 4304599 |
| dio3dFlitsIn_REQ | 860642 |
| dio3dFlitsIn_SNP | 860955 |
| dio3dFlitsIn_DAT | 3442061 |
| dio3dCbusyMarks | 1687042 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.492 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 3441667 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 1720809 |
| sllcFlitsIn_DAT | 1720520 |
| sllcPldUtil | 0.4441 |
| sllcTxBlockedCycles | 20039 |
| averageSllcTransitCycles_REQ | 19.299 |
| averageSllcTransitCycles_RSP | 20.541 |
| averageSllcTransitCycles_DAT | 23.827 |
| maxSllcTransitCycles_DAT | 63 |
| ringHops | 0 |
| topFlitInjections | 5173744 |
| topFlitEjections | 5173760 |
| topEjectFailures | 3735 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 10 |
| topEtagHits | 138 |
| topHighwayValidUtilAvg | 0.0792 |
| die0_EjectFailures | 141153 |
| die7_EjectFailures | 172545 |
| botEjectFailures | 313698 |
| botDetourFlits | 289920 |
| botL1SwapEntries | 22630 |
| botL2SwapEntries | 0 |
| botItagIssued | 629 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1569 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1823.6 | 1958.975 | 3590.8 | 6270.0 | 14508.4 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.318 | 32.0 | 66.8 | 362.0 |
| s2_coc_fwd_ns | 1723716 | 0.0 | 3.6 | 21.501 | 10.8 | 553.6 | 10844.0 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.42 | 21.908 | 40.54 | 47.5 | 70.89 |
| s5_ha_mem_ns | 1725640 | 18.9 | 1655.22 | 1721.1 | 3164.19 | 5002.89 | 5987.0 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 11.02 | 54.64 | 171.212 | 347.16 | 3659.85 | 10539.2 |
| s6a_bot_ret_ns | 1725640 | 6.21 | 49.02 | 165.518 | 341.44 | 3653.08 | 10530.4 |
| s6a_local_ns | 865161 | 6.21 | 28.08 | 120.393 | 57.36 | 3635.7 | 10459.01 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 30.58 | 165.405 | 408.11 | 3628.46 | 10471.71 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.66 | 33.65 | 32.302 | 55.19 | 57.64 | 176.34 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 12.23 | 13.181 | 17.79 | 20.01 | 35.03 |
| s6a_remote_ns | 860479 | 22.8 | 79.81 | 210.888 | 456.56 | 3673.81 | 10530.4 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.148 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.487 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.11 | 10.8 | 12.0 | 21.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 318.68 | 245.05 | 29.35 | 53.08 |
| 2000 | 2298 | 403.55 | 208.13 | 28.41 | 54.32 |
| 4000 | 239748 | 437.66 | 312.23 | 56.73 | 135.43 |
| 6000 | 299505 | 1117.02 | 952.24 | 99.26 | 258.07 |
| 8000 | 290348 | 1686.99 | 1442.86 | 173.16 | 352.06 |
| 10000 | 296178 | 2213.06 | 1914.81 | 221.72 | 574.96 |
| 12000 | 302268 | 2801.68 | 2493.24 | 234.55 | 835.41 |
| 14000 | 268862 | 3222.55 | 2955.22 | 192.2 | 871.38 |
| 16000 | 25833 | 3148.56 | 2906.7 | 143.04 | 433.91 |

=== REPORT_d07.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 13545.828 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 4.77%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=434/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 468/1117936/22075/22070 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 631/737717 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 43/22070 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.367 / 22.8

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
| simulatedNs | 13545.828 |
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
| cocAvgReadResidencyNs | 438.522 |
| cocAvgWriteResidencyNs | 2.047 |
| cocCoalesceSucc | 2930 |
| cocCoalesceFail | 1088 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38668 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1088 |
| haReadsIn | 468 |
| haWritesIn | 1117936 |
| haTagHit | 631 |
| haTagMiss | 737717 |
| haEvictions | 22075 |
| haDirtyWritebacks | 22070 |
| haL2bRdBytes | 5687808 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3520 |
| haDmcWrBytes | 5649152 |
| haHbmRdReqs | 43 |
| haHbmWrReqs | 22070 |
| haHbmRdBytes | 3520 |
| haHbmWrBytes | 5649152 |
| haHbmRowHit | 165649 |
| haHbmRowMiss | 9049 |
| haHbmRowConflict | 1948 |
| haHbmAct | 11003 |
| haHbmPre | 5098 |
| haHbmRd | 110 |
| haHbmWr | 176536 |
| haHbmRef | 60558 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 129.077 |
| haHbmAvgWriteLatencyNs | 44.582 |
| haRxFull | 236363 |
| haPqFull | 548 |
| haLockFull | 0 |
| haMergeFull | 723176 |
| haLockConflicts | 2970 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 376.375 |
| haAvgWriteLatencyNs | 326.762 |
| dio3dTransactions | 2214908 |
| dio3dFlitsIn_REQ | 369167 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950379 |
| dio3dCbusyMarks | 3313548 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771340 |
| sllcFlitsIn_REQ | 190019 |
| sllcFlitsIn_SNP | 190071 |
| sllcFlitsIn_RSP | 380124 |
| sllcFlitsIn_DAT | 44408 |
| sllcPldUtil | 0.0576 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.089 |
| maxSllcTransitCycles_DAT | 24 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6094 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 12 |
| topHighwayValidUtilAvg | 0.1143 |
| die0_EjectFailures | 3232 |
| die7_EjectFailures | 3148 |
| botEjectFailures | 6380 |
| botDetourFlits | 65569 |
| botL1SwapEntries | 65 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1248 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.367 | 22.8 | 46.0 | 1828.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739966 | 0.0 | 2.0 | 2.698 | 2.4 | 5.2 | 1359.6 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.81 | 40.48 | 47.39 | 52.15 |
| s5_ha_mem_ns | 741244 | 9.45 | 338.05 | 350.732 | 643.29 | 812.87 | 1576.26 |
| s6_bot_3dio_coc_ret_ns | 3364 | 11.02 | 34.23 | 35.561 | 61.34 | 85.61 | 101.7 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.72 | 23.725 | 43.38 | 50.21 | 94.9 |
| s6a_local_ns | 740974 | 6.12 | 23.72 | 23.713 | 43.21 | 50.19 | 55.3 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.508 | 37.25 | 37.81 | 38.36 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.66 | 32.53 | 27.656 | 52.64 | 55.85 | 55.85 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.78 | 51.4 | 56.729 | 80.87 | 94.9 | 94.9 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.03 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.738 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 318.68 | 245.05 | 29.35 | 53.08 |
| 2000 | 2401 | 512.34 | 273.98 | 28.99 | 54.54 |
| 4000 | 178865 | 17.13 | 155.7 | 23.64 | 43.17 |
| 6000 | 180817 | 15.4 | 285.59 | 23.71 | 43.38 |
| 8000 | 180002 | 14.8 | 407.0 | 23.72 | 43.38 |
| 10000 | 180000 | 14.79 | 530.96 | 23.74 | 43.38 |
| 12000 | 18559 | 14.81 | 584.61 | 23.64 | 43.14 |

=== REPORT_af01.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 60000.0 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 257.14%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423804/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 632853/628515/48656/10178 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 867/1021180 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 418060/10036 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 844.556 / 3860.8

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
| simulatedNs | 60000.0 |
| drained | 0 |
| inFlightAtEnd | 3191 |
| leakedFlits | 3014 |
| stimInjected | 850941 |
| stimResponses | 843232 |
| cocReadsIn | 426861 |
| cocReadsOut | 423804 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1650.795 |
| cocAvgWriteResidencyNs | 2.54 |
| cocCoalesceSucc | 3057 |
| cocCoalesceFail | 1144 |
| cocSchdBufFull | 54979 |
| cocLockTableFull | 297242 |
| cocTxReqBufFull | 51804 |
| cocIoStallCycles | 76120 |
| cocRateLimitStallCycles | 148746 |
| cocBypassLockFull | 154956 |
| cocBypassSchdFull | 8779 |
| cocReschedules | 143430 |
| haReadsIn | 632853 |
| haWritesIn | 628515 |
| haTagHit | 867 |
| haTagMiss | 1021180 |
| haEvictions | 48656 |
| haDirtyWritebacks | 10178 |
| haL2bRdBytes | 2636288 |
| haL2bWrBytes | 207882048 |
| haDmcRdBytes | 107013312 |
| haDmcWrBytes | 2566784 |
| haHbmRdReqs | 418060 |
| haHbmWrReqs | 10036 |
| haHbmRdBytes | 107013312 |
| haHbmWrBytes | 2566784 |
| haHbmRowHit | 3039477 |
| haHbmRowMiss | 69638 |
| haHbmRowConflict | 315263 |
| haHbmAct | 387737 |
| haHbmPre | 381381 |
| haHbmRd | 3344166 |
| haHbmWr | 80212 |
| haHbmRef | 99576 |
| haHbmWrDrains | 9 |
| haHbmAvgReadLatencyNs | 156.249 |
| haHbmAvgWriteLatencyNs | 32.176 |
| haRxFull | 675241 |
| haPqFull | 91909 |
| haLockFull | 0 |
| haMergeFull | 379291 |
| haLockConflicts | 2141 |
| haTxDatLimitStallCycles | 24 |
| haAvgReadLatencyNs | 1000.059 |
| haAvgWriteLatencyNs | 2170.365 |
| dio3dTransactions | 2267924 |
| dio3dFlitsIn_REQ | 423959 |
| dio3dFlitsIn_SNP | 423925 |
| dio3dFlitsIn_DAT | 3246570 |
| dio3dCbusyMarks | 2286081 |
| dio3dTxBlockedCycles | 1564952 |
| averageDio3dTransitCycles_DAT | 14.052 |
| maxDio3dTransitCycles_DAT | 10021 |
| sllcTransactions | 1248521 |
| sllcFlitsIn_REQ | 206773 |
| sllcFlitsIn_SNP | 206711 |
| sllcFlitsIn_RSP | 622388 |
| sllcFlitsIn_DAT | 850473 |
| sllcPldUtil | 0.0813 |
| sllcTxBlockedCycles | 245004 |
| averageSllcTransitCycles_REQ | 19.117 |
| averageSllcTransitCycles_RSP | 19.159 |
| averageSllcTransitCycles_DAT | 28.631 |
| maxSllcTransitCycles_DAT | 2756 |
| ringHops | 0 |
| topFlitInjections | 4636691 |
| topFlitEjections | 4636726 |
| topEjectFailures | 3004 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 18 |
| topEtagHits | 65 |
| topHighwayValidUtilAvg | 0.0269 |
| die0_EjectFailures | 504180 |
| die7_EjectFailures | 3084744 |
| botEjectFailures | 3588924 |
| botDetourFlits | 123518 |
| botL1SwapEntries | 17539 |
| botL2SwapEntries | 76924 |
| botItagIssued | 7671 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.0553 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 843232 | 6.0 | 127.6 | 844.556 | 3860.8 | 6100.0 | 43071.2 |
| s1_top_fwd_ns | 843232 | 2.0 | 9.2 | 15.03 | 49.2 | 92.4 | 266.0 |
| s2_coc_fwd_ns | 841962 | 0.0 | 3.6 | 9.435 | 44.4 | 166.4 | 1042.8 |
| s3_3dio_fwd_ns | 843232 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 843232 | 4.45 | 22.36 | 21.79 | 40.46 | 47.38 | 71.72 |
| s5_ha_mem_ns | 817889 | 9.45 | 1144.8 | 2130.623 | 5700.12 | 25492.6 | 47147.13 |
| s6_bot_3dio_coc_ret_ns | 419152 | 11.02 | 78.37 | 255.246 | 1146.09 | 2577.08 | 6524.1 |
| s6a_bot_ret_ns | 817888 | 6.12 | 32.27 | 138.651 | 675.68 | 1939.49 | 6517.7 |
| s6a_local_ns | 610342 | 6.12 | 25.72 | 72.143 | 248.7 | 1241.02 | 6517.7 |
| s6a_rem_ha_to_sllc_ns | 207546 | 5.0 | 39.47 | 213.447 | 966.88 | 2391.91 | 5166.91 |
| s6a_rem_sllc_to_3dio_ns | 207546 | 5.66 | 41.32 | 104.811 | 458.95 | 1305.26 | 4787.16 |
| s6a_rem_sllc_transit_ns | 207546 | 10.56 | 10.57 | 15.978 | 17.79 | 104.53 | 1532.34 |
| s6a_remote_ns | 207546 | 26.15 | 103.43 | 334.236 | 1379.07 | 2928.51 | 6390.11 |
| s6b_3dio_ret_ns | 817888 | 4.0 | 4.0 | 4.095 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 419152 | 0.8 | 2.4 | 2.717 | 3.6 | 4.0 | 7.2 |
| s7_top_ret_ns | 843232 | 2.0 | 7.6 | 7.675 | 12.8 | 16.0 | 50.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 318.68 | 245.05 | 29.35 | 53.08 |
| 2000 | 2280 | 449.79 | 226.53 | 29.17 | 54.64 |
| 4000 | 168860 | 654.58 | 411.7 | 183.35 | 745.21 |
| 6000 | 201990 | 507.12 | 990.01 | 209.13 | 1185.02 |
| 8000 | 150314 | 1167.6 | 2551.02 | 112.54 | 429.95 |
| 10000 | 188352 | 1392.51 | 2784.07 | 103.1 | 417.8 |
| 12000 | 127225 | 472.68 | 5162.6 | 39.4 | 68.55 |
| 14000 | 3611 | 14.1 | 8275.52 | 24.04 | 43.14 |
```

## 5. 待带出文件清单

| 文件名 | 字节数 | `sanitize_check.py` 校验结果 |
| --- | ---: | --- |
| `DIFF_af01.json` | 40,076 | `[SAFE TO EXPORT]` |
| `DIFF_d07.json` | 38,790 | `[SAFE TO EXPORT]` |
| `DIFF_ll17.json` | 39,912 | `[SAFE TO EXPORT]` |
| `REPORT_af01.md` | 16,341 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 15,922 | `[SAFE TO EXPORT]` |
| `REPORT_ll17.md` | 16,172 | `[SAFE TO EXPORT]` |
| `SUMMARY_phase3.md` | 1,242 | `[SAFE TO EXPORT]` |

- 合计：**168,455 bytes < 921,600 bytes（900 KB）**，目录内共 7 个文件。
- `$EXPORT_DIR` 内无任何原始 CSV、`*_meta.txt` 或原始日志（已审计：0 个）。
- 本次未读取或引用内部 ESL 源码，未修改任何内部 ESL 源码或 MoonSim 源码。
