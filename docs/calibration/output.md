三个用例全部返回 0。Step 3：生成汇总表。



Step 4：打包带出目录并通过脱敏门禁。



Sanitize 门禁通过（174,002 字节 < 900 KB，未移除任何文件）。现在打印汇总与关键章节。





Step 1 至 Step 4 已执行完毕，脱敏检查已通过。但有一项同步检查未能通过，需要你确认，因此正文按第 3、4 节原样贴出，并附上该项说明。

---

## 1. 执行状态

| Step | 内容 | 退出码 / 结果 |
|---|---|---|
| 1a | 工具与源码同步检查（25 项） | **24 项通过，1 项未通过** |
| 1b | `cmake` 配置 | 0 |
| 1c | `cmake --build --target simulator`（强制重编，16:00 链接出全新二进制） | 0 |
| 1d | `simulator` / `$ESL_DIR/sim` 可执行 | 0 / 0 |
| 1e | 用例发现 | ll17 `found=yes`、d07 `found=yes`、af01 `found=yes` |
| 1f | `df -h` Avail | 733G（ESL_DIR 与 OUT_DIR 为同一卷，均 733G） |
| 2 | 三个用例 双侧运行 + 配对差分 | 全部 0（见第 2 节） |
| 3 | `--summarize-dir` 生成 `SUMMARY_phase3.md` | 0 |
| 4 | 打包 `export_ready` + `sanitize_check.py` | 0，`[SAFE TO EXPORT] 7 file(s), total=174002 bytes (< 921600)` |

**未通过的同步检查项**：`grep -q 'setOnSend' noc-simulator/src/fabric/Endpoint.cpp` 未匹配。`setOnSend` 确实存在于代码中：它作为内联方法定义在 `noc-simulator/include/fabric/Endpoint.h:75`，调用点在 `memory-simulator/src/homeagent/HomeAgent.cpp:73`；`src/fabric/Endpoint.cpp` 本身存在（1828 字节），只是其中没有该符号。按红线“禁止改写工具逻辑”，我没有改动或替换这个检查项，也没有把它当作已通过。其余 24 项全部通过，`b.weight++` 已确认不存在（PG V-ring 权重无膨胀逻辑）。

> 建议由操作者确认这项检查的目标文件是否应改为 `include/fabric/Endpoint.h`。本次编译成功且功能相关的检查项均已通过，因此我继续执行了 Step 2–4。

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
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 18666.8 (1) | 527.084 / 2614.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13382.4 (1) | 17.427 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 27826.688 (1) | 2501.157 / 10401.6 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635527/642870/56317/13656 | 846925.5 vs 846926.0 | 13775.0 vs 9336.5 | 423419/13656 vs 423420/9157 | 873681 vs 865630 | 92885/693662 |
| d07 | 469/1117937/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44412 vs 32820 | 0/17513 |
| ll17 | 2581060/1146/59363/93 | 860362.0 vs 860362.2 | 228.5 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 7492/0 |
```

## 4. 各用例关键摘要（原样）

### === REPORT_ll17.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 27826.688 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 41.97%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720868/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581060/1146/59363/93 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 988/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/93 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2501.157 / 10401.6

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
| simulatedNs | 27826.688 |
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
| cocAvgReadResidencyNs | 2484.018 |
| cocAvgWriteResidencyNs | 5.049 |
| cocCoalesceSucc | 4052 |
| cocCoalesceFail | 16102 |
| cocSchdBufFull | 1169669 |
| cocLockTableFull | 607192 |
| cocTxReqBufFull | 17663 |
| cocIoStallCycles | 279521 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 392110 |
| cocBypassSchdFull | 914092 |
| cocReschedules | 231184 |
| haReadsIn | 2581060 |
| haWritesIn | 1146 |
| haTagHit | 988 |
| haTagMiss | 2580792 |
| haEvictions | 59363 |
| haDirtyWritebacks | 93 |
| haL2bRdBytes | 58496 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17664 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 93 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17664 |
| haHbmRowHit | 5227769 |
| haHbmRowMiss | 1648224 |
| haHbmRowConflict | 5947 |
| haHbmAct | 1666626 |
| haHbmPre | 24980 |
| haHbmRd | 6881388 |
| haHbmWr | 552 |
| haHbmRef | 90046 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 163.511 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haRxFull | 1127329 |
| haPqFull | 1298681 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 5096 |
| haTxDatLimitStallCycles | 15006 |
| haTxDatFull | 107837 |
| haAvgReadLatencyNs | 1670.405 |
| haAvgWriteLatencyNs | 155.954 |
| dio3dTransactions | 4304572 |
| dio3dFlitsIn_REQ | 860638 |
| dio3dFlitsIn_SNP | 860950 |
| dio3dFlitsIn_DAT | 3442052 |
| dio3dCbusyMarks | 1585464 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.471 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581478 |
| sllcFlitsIn_REQ | 430308 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 860618 |
| sllcFlitsIn_DAT | 1720524 |
| sllcPldUtil | 0.3491 |
| sllcTxBlockedCycles | 7492 |
| averageSllcTransitCycles_REQ | 19.187 |
| averageSllcTransitCycles_RSP | 19.131 |
| averageSllcTransitCycles_DAT | 22.726 |
| maxSllcTransitCycles_DAT | 1662 |
| ringHops | 0 |
| topFlitInjections | 5173760 |
| topFlitEjections | 5173760 |
| topEjectFailures | 2023 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 66 |
| topHighwayValidUtilAvg | 0.0647 |
| die0_EjectFailures | 31945 |
| die7_EjectFailures | 487782 |
| botEjectFailures | 519727 |
| botDetourFlits | 178364 |
| botL1SwapEntries | 9364 |
| botL2SwapEntries | 622 |
| botItagIssued | 1925 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1107 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 815.6 | 2501.157 | 10401.6 | 11793.6 | 21368.4 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.122 | 31.2 | 62.4 | 302.0 |
| s2_coc_fwd_ns | 1723686 | 0.0 | 3.2 | 23.441 | 7.6 | 57.6 | 12078.0 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.42 | 21.906 | 40.53 | 47.49 | 63.25 |
| s5_ha_mem_ns | 1725640 | 18.9 | 673.87 | 2351.317 | 10262.09 | 11613.72 | 13296.18 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 53.42 | 81.469 | 249.14 | 445.55 | 7593.8 |
| s6a_bot_ret_ns | 1725640 | 6.12 | 47.85 | 75.826 | 243.35 | 439.84 | 7588.6 |
| s6a_local_ns | 865161 | 6.12 | 27.93 | 34.707 | 55.96 | 162.16 | 6271.89 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 29.47 | 67.326 | 237.41 | 440.9 | 7554.92 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 34.07 | 37.26 | 56.45 | 127.56 | 4662.89 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.12 | 12.584 | 16.68 | 17.8 | 924.07 |
| s6a_remote_ns | 860479 | 22.8 | 78.62 | 117.17 | 298.26 | 552.96 | 7588.6 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.144 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.477 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.05 | 10.8 | 12.0 | 20.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 551.83 | 404.41 | 79.91 | 214.64 |
| 6000 | 299505 | 1993.92 | 1812.69 | 88.67 | 276.72 |
| 8000 | 290348 | 2720.6 | 2558.37 | 85.32 | 267.83 |
| 10000 | 296178 | 3149.79 | 3008.65 | 72.54 | 234.17 |
| 12000 | 302268 | 3207.83 | 3071.4 | 69.24 | 236.96 |
| 14000 | 268862 | 3055.65 | 2927.57 | 61.24 | 186.91 |
| 16000 | 25833 | 2766.33 | 2616.61 | 54.19 | 118.08 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 160 | 9092 | 89.21 | 7588.6 |
| 7 | 113 | 9218 | 81.19 | 5549.58 |
| 7 | 155 | 9148 | 88.14 | 5006.02 |
| 7 | 182 | 9242 | 83.35 | 4896.75 |
| 7 | 125 | 9168 | 79.96 | 4811.46 |
| 7 | 117 | 9132 | 109.66 | 4785.52 |
| 0 | 55 | 9154 | 56.06 | 4692.36 |
| 7 | 141 | 9116 | 115.15 | 4612.2 |
| 0 | 58 | 9092 | 53.84 | 4446.72 |
| 0 | 53 | 9128 | 53.43 | 4374.2 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 23 | 60025 | 699 | 42609 | 434863 |
| 7 | 15 | 57387 | 1440 | 31318 | 434961 |
| 7 | 12 | 54235 | 1536 | 33114 | 369760 |
| 7 | 19 | 47029 | 1046 | 28648 | 432471 |
| 7 | 24 | 42507 | 658 | 23736 | 378764 |
| 7 | 16 | 41801 | 689 | 37223 | 382642 |
| 7 | 20 | 40794 | 645 | 23546 | 382367 |
| 7 | 27 | 35903 | 646 | 31862 | 380334 |
| 7 | 8 | 34584 | 145 | 67903 | 168916 |
| 7 | 18 | 19506 | 46 | 24745 | 294819 |
```

### === REPORT_d07.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 13382.4 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 5.92%)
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
| simulatedNs | 13382.4 |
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
| cocAvgReadResidencyNs | 452.441 |
| cocAvgWriteResidencyNs | 2.044 |
| cocCoalesceSucc | 2929 |
| cocCoalesceFail | 1086 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38672 |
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
| haHbmRowHit | 163999 |
| haHbmRowMiss | 12648 |
| haHbmRowConflict | 1 |
| haHbmAct | 12653 |
| haHbmPre | 11 |
| haHbmRd | 112 |
| haHbmWr | 176536 |
| haHbmRef | 60609 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 139.607 |
| haHbmAvgWriteLatencyNs | 43.697 |
| haRxFull | 4383 |
| haPqFull | 550 |
| haLockFull | 0 |
| haMergeFull | 604539 |
| haLockConflicts | 2965 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haAvgReadLatencyNs | 388.496 |
| haAvgWriteLatencyNs | 314.498 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3348127 |
| dio3dTxBlockedCycles | 17513 |
| averageDio3dTransitCycles_DAT | 10.103 |
| maxDio3dTransitCycles_DAT | 53 |
| sllcTransactions | 771309 |
| sllcFlitsIn_REQ | 190011 |
| sllcFlitsIn_SNP | 190080 |
| sllcFlitsIn_RSP | 380091 |
| sllcFlitsIn_DAT | 44412 |
| sllcPldUtil | 0.0583 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.06 |
| maxSllcTransitCycles_DAT | 23 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6094 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 11 |
| topHighwayValidUtilAvg | 0.1157 |
| die0_EjectFailures | 3808 |
| die7_EjectFailures | 3769 |
| botEjectFailures | 7577 |
| botDetourFlits | 53264 |
| botL1SwapEntries | 98 |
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
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.813 | 40.48 | 47.42 | 55.57 |
| s5_ha_mem_ns | 741244 | 9.45 | 197.94 | 210.522 | 469.82 | 527.09 | 1606.84 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.24 | 35.605 | 61.44 | 85.77 | 102.17 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.6 | 23.585 | 43.1 | 50.07 | 95.37 |
| s6a_local_ns | 740974 | 6.12 | 23.6 | 23.573 | 43.1 | 50.04 | 56.86 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.654 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.527 | 52.0 | 55.94 | 55.94 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.52 | 51.4 | 56.747 | 84.3 | 95.37 | 95.37 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.032 | 4.4 | 4.4 | 6.0 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.734 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.57 | 287.08 | 29.01 | 54.54 |
| 4000 | 178865 | 17.13 | 43.36 | 23.53 | 43.08 |
| 6000 | 180817 | 15.4 | 141.99 | 23.55 | 43.08 |
| 8000 | 180002 | 14.8 | 257.69 | 23.57 | 43.09 |
| 10000 | 180000 | 14.79 | 374.72 | 23.6 | 43.12 |
| 12000 | 18559 | 14.81 | 428.11 | 23.54 | 43.11 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 84.82 | 95.37 |
| 7 | 94 | 63 | 42.11 | 84.3 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 0 | 47 | 70 | 32.51 | 78.01 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 0 | 6 | 280 | 33.72 | 54.87 |
| 7 | 119 | 110 | 26.05 | 54.64 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 19 | 351 | 3 | 44 | 216834 |
| 0 | 18 | 346 | 4 | 51 | 218326 |
| 7 | 19 | 284 | 1 | 6 | 232053 |
| 7 | 15 | 279 | 0 | 0 | 235880 |
| 0 | 25 | 270 | 0 | 0 | 236137 |
| 7 | 27 | 248 | 0 | 0 | 204297 |
| 7 | 18 | 246 | 1 | 5 | 197555 |
| 7 | 24 | 239 | 0 | 0 | 220212 |
| 0 | 22 | 237 | 0 | 0 | 222042 |
| 0 | 23 | 236 | 0 | 0 | 221970 |
```

### === REPORT_af01.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 18666.8 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 11.11%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423810/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635527/642870/56317/13656 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 871/1058736 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423419/13656 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 527.084 / 2614.8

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
| simulatedNs | 18666.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423810 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1002.858 |
| cocAvgWriteResidencyNs | 2.485 |
| cocCoalesceSucc | 3051 |
| cocCoalesceFail | 1146 |
| cocSchdBufFull | 46894 |
| cocLockTableFull | 210625 |
| cocTxReqBufFull | 56234 |
| cocIoStallCycles | 76675 |
| cocRateLimitStallCycles | 151892 |
| cocBypassLockFull | 96510 |
| cocBypassSchdFull | 6776 |
| cocReschedules | 115261 |
| haReadsIn | 635527 |
| haWritesIn | 642870 |
| haTagHit | 871 |
| haTagMiss | 1058736 |
| haEvictions | 56317 |
| haDirtyWritebacks | 13656 |
| haL2bRdBytes | 3526400 |
| haL2bWrBytes | 216812928 |
| haDmcRdBytes | 108384832 |
| haDmcWrBytes | 3492992 |
| haHbmRdReqs | 423419 |
| haHbmWrReqs | 13656 |
| haHbmRdBytes | 108384832 |
| haHbmWrBytes | 3492992 |
| haHbmRowHit | 3077749 |
| haHbmRowMiss | 416164 |
| haHbmRowConflict | 2269 |
| haHbmAct | 423076 |
| haHbmPre | 11000 |
| haHbmRd | 3387026 |
| haHbmWr | 109156 |
| haHbmRef | 77099 |
| haHbmWrDrains | 9 |
| haHbmAvgReadLatencyNs | 196.918 |
| haHbmAvgWriteLatencyNs | 35.681 |
| haRxFull | 222593 |
| haPqFull | 310167 |
| haLockFull | 13710 |
| haMergeFull | 244109 |
| haLockConflicts | 2296 |
| haTxDatLimitStallCycles | 43651 |
| haTxDatFull | 105956 |
| haAvgReadLatencyNs | 680.629 |
| haAvgWriteLatencyNs | 940.301 |
| dio3dTransactions | 2331953 |
| dio3dFlitsIn_REQ | 423968 |
| dio3dFlitsIn_SNP | 423922 |
| dio3dFlitsIn_DAT | 3388195 |
| dio3dCbusyMarks | 2699818 |
| dio3dTxBlockedCycles | 693662 |
| averageDio3dTransitCycles_DAT | 13.628 |
| maxDio3dTransitCycles_DAT | 4191 |
| sllcTransactions | 1079465 |
| sllcFlitsIn_REQ | 215303 |
| sllcFlitsIn_SNP | 215204 |
| sllcFlitsIn_RSP | 430507 |
| sllcFlitsIn_DAT | 873681 |
| sllcPldUtil | 0.2637 |
| sllcTxBlockedCycles | 92885 |
| averageSllcTransitCycles_REQ | 19.122 |
| averageSllcTransitCycles_RSP | 19.079 |
| averageSllcTransitCycles_DAT | 29.21 |
| maxSllcTransitCycles_DAT | 12689 |
| ringHops | 0 |
| topFlitInjections | 4667517 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3371 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 24 |
| topEtagHits | 70 |
| topHighwayValidUtilAvg | 0.0871 |
| die0_EjectFailures | 465203 |
| die7_EjectFailures | 406947 |
| botEjectFailures | 872150 |
| botDetourFlits | 89492 |
| botL1SwapEntries | 16462 |
| botL2SwapEntries | 1914 |
| botItagIssued | 5211 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1264 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 166.8 | 527.084 | 2614.8 | 5001.2 | 9894.0 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.947 | 48.8 | 89.2 | 280.0 |
| s2_coc_fwd_ns | 849670 | 0.0 | 3.6 | 9.381 | 44.0 | 164.0 | 1273.6 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.809 | 40.47 | 47.4 | 56.07 |
| s5_ha_mem_ns | 850941 | 9.45 | 343.05 | 875.364 | 3582.86 | 5626.16 | 7981.93 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 80.24 | 172.229 | 593.62 | 1566.91 | 9207.8 |
| s6a_bot_ret_ns | 850941 | 6.12 | 32.48 | 94.616 | 364.77 | 1053.64 | 9201.4 |
| s6a_local_ns | 638943 | 6.12 | 25.91 | 48.541 | 151.86 | 578.63 | 4154.02 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 41.14 | 120.337 | 407.0 | 993.01 | 8790.92 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 39.52 | 96.854 | 387.8 | 1251.13 | 7974.24 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 16.292 | 16.68 | 82.84 | 7055.09 |
| s6a_remote_ns | 211998 | 26.15 | 104.14 | 233.483 | 754.73 | 1993.48 | 9201.4 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.113 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.74 | 3.6 | 4.0 | 8.0 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.831 | 13.2 | 16.8 | 86.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.17 | 238.04 | 29.11 | 54.74 |
| 4000 | 168860 | 582.3 | 400.52 | 114.78 | 372.01 |
| 6000 | 201990 | 431.68 | 551.18 | 104.52 | 391.26 |
| 8000 | 150410 | 650.68 | 1148.03 | 98.35 | 420.72 |
| 10000 | 193218 | 734.22 | 1145.97 | 103.1 | 442.81 |
| 12000 | 129972 | 168.92 | 1287.32 | 39.52 | 79.77 |
| 14000 | 3611 | 14.1 | 1056.04 | 23.65 | 43.16 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 160 | 2252 | 297.68 | 9201.4 |
| 7 | 159 | 2252 | 221.73 | 8340.27 |
| 7 | 154 | 2252 | 281.26 | 8321.43 |
| 7 | 156 | 2322 | 239.69 | 8278.92 |
| 7 | 165 | 2252 | 207.85 | 8271.96 |
| 7 | 164 | 2252 | 234.78 | 8254.21 |
| 7 | 162 | 2252 | 268.06 | 8199.89 |
| 7 | 144 | 2252 | 219.2 | 8177.16 |
| 7 | 143 | 2252 | 300.89 | 8174.12 |
| 7 | 150 | 2252 | 292.93 | 8158.37 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 10 | 51172 | 808 | 128335 | 134862 |
| 0 | 20 | 47024 | 251 | 104858 | 219912 |
| 7 | 10 | 46475 | 688 | 106644 | 148946 |
| 7 | 20 | 46229 | 696 | 87854 | 263782 |
| 0 | 9 | 45403 | 1001 | 125222 | 139539 |
| 7 | 9 | 41355 | 793 | 112655 | 136345 |
| 0 | 19 | 40482 | 326 | 105113 | 260744 |
| 0 | 5 | 38629 | 836 | 107461 | 128478 |
| 0 | 6 | 37464 | 1103 | 118899 | 127215 |
| 7 | 6 | 32009 | 682 | 84425 | 127384 |
```

## 5. 待带出文件清单

| 文件 | 字节数 | sanitize_check.py |
|---|---:|---|
| `SUMMARY_phase3.md` | 1,244 | `[SAFE TO EXPORT]` |
| `REPORT_ll17.md` | 16,757 | `[SAFE TO EXPORT]` |
| `DIFF_ll17.json` | 41,039 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 16,441 | `[SAFE TO EXPORT]` |
| `DIFF_d07.json` | 40,018 | `[SAFE TO EXPORT]` |
| `REPORT_af01.md` | 16,934 | `[SAFE TO EXPORT]` |
| `DIFF_af01.json` | 41,569 | `[SAFE TO EXPORT]` |
| **合计** | **174,002** | 门禁输出：`[SAFE TO EXPORT] 7 file(s), total=174002 bytes (< 921600)` |

`export_ready` 内为 7 个文件，无 `REMOVED_UNSAFE`；不含任何 CSV、`*_meta.txt` 或原始日志，总大小 174 KB，严格小于 900 KB。
