Step 1 已通过：17 项标记全部 rc=0，simulator 强制重编完成（HomeAgent/DieEngine 重编并重新链接），ESL/MoonSim 可执行文件均在，三个用例 found=yes，Avail=732G/732G。

缓存激励复核也通过（均为全量产物 meta rc=0/okmsg=1）：ll17 1,725,641 行、d07 741,245 行、af01 850,942 行。旧轮次的 REPORT/DIFF/SUMMARY 已删除，避免本轮失败时误用上轮结果。

现在启动 Step 2。



ll17 的 MoonSim 重放仍在进行（约 90 万+ 激励行），继续等待。





ll17 进度到 t=15000ns（stimInj 1,576,358 / 1,725,640），接近注入完成，继续等待。







ll17 完成：`reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0`。d07 已开始重放。





d07 完成：`reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0`。af01 已开始。



三个用例全部通过（esl_rc=0 / moon_rc=0 / diff_rc=0）。执行 Step 3。





Step 3 完成（rc=0，`Cases summarized: 3`）。执行 Step 4 打包与脱敏门禁。





# Round 13 · Phase 3 Iter 6 校准执行报告

## 1. 执行状态

| 步骤 | 结果 | 退出码 / 关键信息 |
| --- | --- | --- |
| Step 1 代码标记与环境检查 | 通过 | 全部检查 rc=0（17 项 grep + `test -x` 均 0） |
| Step 1 CMake 配置（Release） | 通过 | rc=0 |
| Step 1 强制重编 `simulator` | 通过 | rc=0，重编 `HomeAgent.cpp` → `libmemsim.a` → `DieEngine.cpp` → 重新链接 `simulator` |
| Step 1 MoonSim 可执行文件 | 通过 | `test -x` rc=0 |
| Step 1 ESL 可执行文件 | 通过 | `test -x` rc=0 |
| Step 1 用例发现 | 通过 | `case=ll17 found=yes`；`case=d07 found=yes`；`case=af01 found=yes` |
| Step 1 磁盘 | 通过 | ESL Avail=732G；OUT_DIR Avail=732G |
| Step 2 逐用例双跑+差分 | 通过 | 脚本正常跑完并打印 `STEP2_DONE`；三例 esl/moon/diff 均 rc=0 |
| Step 3 跨用例总览 | 通过 | rc=0，`Cases summarized: 3`，生成 `SUMMARY_phase3.md`（1250 字节） |
| Step 4 打包+脱敏门禁 | 通过 | 聚合 rc=0，`[SAFE TO EXPORT] 7 file(s), total=174265 bytes (< 921600)`，无 `REMOVED_UNSAFE` |

补充说明（合规披露）：Step 2 前已删除上轮遗留的 `REPORT_*.md`、`DIFF_*.json`、`SUMMARY_phase3.md`，避免本轮失败时误用旧差分结果；复用前复核了三份缓存 ESL 全量产物（ll17 1,725,641 行、d07 741,245 行、af01 850,942 行，meta 均为 rc=0 / okmsg=1 / exit_cycle 49000/35560/42000），确认不是部分产物后才启用 `reuse=1`。全过程未读取或修改任何内部 ESL 源码，未修改 MoonSim 源码。

## 2. 逐用例 `CASE_STATUS` 清单

```
CASE_STATUS case=ll17 reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 reuse=1 stim_sys=on exit_cycle=42000 esl_rc=0 moon_rc=0 diff_rc=0
```

## 3. `SUMMARY_phase3.md` 完整内容

# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 19214.4 (1) | 575.923 / 2696.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13388.8 (1) | 17.426 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 25405.6 (1) | 2954.678 / 9813.2 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635537/641787/56316/11436 | 846925.2 vs 846926.0 | 11557.2 vs 9336.5 | 423418/11436 vs 423420/9157 | 869349 vs 865630 | 132301/1090828 |
| d07 | 469/1117937/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44412 vs 32820 | 0/18794 |
| ll17 | 2581050/1146/59461/93 | 860362.0 vs 860362.2 | 226.0 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 275832/244010 |

## 4. 各用例关键摘要正文

=== REPORT_ll17.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 25405.6 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 29.62%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720858/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581050/1146/59461/93 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 978/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/93 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2954.678 / 9813.2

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
| simulatedNs | 25405.6 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720858 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 2937.782 |
| cocAvgWriteResidencyNs | 4.384 |
| cocCoalesceSucc | 4062 |
| cocCoalesceFail | 12571 |
| cocSchdBufFull | 1284064 |
| cocLockTableFull | 556282 |
| cocTxReqBufFull | 17655 |
| cocIoStallCycles | 280840 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 344681 |
| cocBypassSchdFull | 1011700 |
| cocReschedules | 224172 |
| haReadsIn | 2581050 |
| haWritesIn | 1146 |
| haTagHit | 978 |
| haTagMiss | 2580792 |
| haEvictions | 59461 |
| haDirtyWritebacks | 93 |
| haL2bRdBytes | 57856 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17664 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 93 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17664 |
| haHbmRowHit | 5226721 |
| haHbmRowMiss | 1649886 |
| haHbmRowConflict | 5333 |
| haHbmAct | 1666899 |
| haHbmPre | 23598 |
| haHbmRd | 6881388 |
| haHbmWr | 552 |
| haHbmRef | 87738 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 157.866 |
| haHbmAvgWriteLatencyNs | 27.421 |
| haRxFull | 702103 |
| haPqFull | 484717 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 7981 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 470.822 |
| haAvgWriteLatencyNs | 260.139 |
| dio3dTransactions | 4304542 |
| dio3dFlitsIn_REQ | 860641 |
| dio3dFlitsIn_SNP | 860937 |
| dio3dFlitsIn_DAT | 3442042 |
| dio3dCbusyMarks | 1659131 |
| dio3dTxBlockedCycles | 244010 |
| averageDio3dTransitCycles_DAT | 10.434 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 3441670 |
| sllcFlitsIn_REQ | 430308 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 1720810 |
| sllcFlitsIn_DAT | 1720524 |
| sllcPldUtil | 0.3976 |
| sllcTxBlockedCycles | 275832 |
| averageSllcTransitCycles_REQ | 19.242 |
| averageSllcTransitCycles_RSP | 23.316 |
| averageSllcTransitCycles_DAT | 31.214 |
| maxSllcTransitCycles_DAT | 19396 |
| ringHops | 0 |
| topFlitInjections | 5173760 |
| topFlitEjections | 5173760 |
| topEjectFailures | 1350 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 44 |
| topHighwayValidUtilAvg | 0.0708 |
| die0_EjectFailures | 1328787 |
| die7_EjectFailures | 1386097 |
| botEjectFailures | 2714884 |
| botDetourFlits | 283398 |
| botL1SwapEntries | 46451 |
| botL2SwapEntries | 7417 |
| botItagIssued | 11815 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1721 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1011.6 | 2954.678 | 9813.2 | 12009.2 | 18120.0 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.088 | 31.2 | 61.2 | 238.8 |
| s2_coc_fwd_ns | 1723676 | 0.0 | 2.4 | 23.616 | 7.2 | 42.0 | 13588.4 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.46 | 21.96 | 40.59 | 47.53 | 60.87 |
| s5_ha_mem_ns | 1725640 | 18.9 | 318.58 | 555.374 | 1959.35 | 5616.71 | 11137.8 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 345.64 | 2331.675 | 9195.16 | 11405.91 | 13927.94 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 339.34 | 2325.113 | 9188.76 | 11400.32 | 13922.34 |
| s6a_local_ns | 865161 | 6.13 | 138.16 | 2276.542 | 9147.52 | 11353.91 | 13872.51 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 318.03 | 2272.856 | 9141.19 | 11343.51 | 13857.74 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 38.17 | 83.772 | 268.86 | 843.66 | 11366.43 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.12 | 17.322 | 17.8 | 75.62 | 10784.17 |
| s6a_remote_ns | 860479 | 22.8 | 447.86 | 2373.949 | 9224.78 | 11444.88 | 13922.34 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.135 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.466 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 6.8 | 7.031 | 10.8 | 12.0 | 19.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 463.86 | 212.77 | 183.09 | 300.99 |
| 6000 | 299505 | 2341.57 | 445.33 | 1785.67 | 10565.95 |
| 8000 | 290348 | 3789.31 | 544.55 | 3169.53 | 10596.45 |
| 10000 | 296178 | 3945.54 | 648.11 | 3227.71 | 9613.04 |
| 12000 | 302268 | 3699.75 | 748.31 | 2891.58 | 8431.52 |
| 14000 | 268862 | 3101.36 | 693.68 | 2349.31 | 7414.84 |
| 16000 | 25833 | 2480.57 | 409.45 | 1997.4 | 6827.89 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 43 | 9192 | 9360.97 | 13922.34 |
| 7 | 160 | 9092 | 9668.46 | 13905.8 |
| 0 | 36 | 9204 | 8507.06 | 13762.2 |
| 7 | 155 | 9148 | 8629.52 | 13329.76 |
| 0 | 7 | 9096 | 7742.89 | 13073.25 |
| 0 | 42 | 9072 | 8103.13 | 12989.48 |
| 7 | 148 | 9168 | 8206.7 | 12787.14 |
| 7 | 143 | 9072 | 7998.2 | 12651.39 |
| 0 | 31 | 9112 | 7419.8 | 12543.08 |
| 7 | 137 | 9204 | 6424.44 | 12472.84 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 18 | 179007 | 2062 | 155485 | 341822 |
| 7 | 14 | 169004 | 4176 | 187080 | 343965 |
| 0 | 24 | 139480 | 3953 | 145271 | 344392 |
| 0 | 18 | 138150 | 834 | 99226 | 446212 |
| 0 | 22 | 122265 | 2040 | 81897 | 448242 |
| 7 | 21 | 115247 | 413 | 101010 | 454731 |
| 0 | 14 | 112866 | 799 | 73704 | 446660 |
| 0 | 9 | 105083 | 2081 | 231369 | 193004 |
| 7 | 10 | 104037 | 1181 | 109101 | 207259 |
| 0 | 17 | 98423 | 2325 | 74134 | 495567 |

=== REPORT_d07.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 13388.8 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 5.87%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=435/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 469/1117937/22075/22070 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 631/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/22070 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.426 / 22.8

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
| simulatedNs | 13388.8 |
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
| cocAvgReadResidencyNs | 452.354 |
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
| haHbmRowHit | 163972 |
| haHbmRowMiss | 12676 |
| haHbmRowConflict | 0 |
| haHbmAct | 12681 |
| haHbmPre | 12 |
| haHbmRd | 112 |
| haHbmWr | 176536 |
| haHbmRef | 60619 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 139.569 |
| haHbmAvgWriteLatencyNs | 44.254 |
| haRxFull | 4404 |
| haPqFull | 555 |
| haLockFull | 0 |
| haMergeFull | 604523 |
| haLockConflicts | 2970 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 388.635 |
| haAvgWriteLatencyNs | 314.525 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3348596 |
| dio3dTxBlockedCycles | 18794 |
| averageDio3dTransitCycles_DAT | 10.11 |
| maxDio3dTransitCycles_DAT | 70 |
| sllcTransactions | 771343 |
| sllcFlitsIn_REQ | 190012 |
| sllcFlitsIn_SNP | 190079 |
| sllcFlitsIn_RSP | 380125 |
| sllcFlitsIn_DAT | 44412 |
| sllcPldUtil | 0.0582 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.068 |
| maxSllcTransitCycles_DAT | 24 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6097 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 11 |
| topHighwayValidUtilAvg | 0.1156 |
| die0_EjectFailures | 3639 |
| die7_EjectFailures | 3718 |
| botEjectFailures | 7357 |
| botDetourFlits | 64150 |
| botL1SwapEntries | 90 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1258 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.426 | 22.8 | 46.0 | 1854.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739967 | 0.0 | 2.0 | 2.708 | 2.4 | 5.2 | 1381.6 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.814 | 40.48 | 47.4 | 54.4 |
| s5_ha_mem_ns | 741244 | 9.45 | 198.49 | 210.538 | 469.82 | 527.64 | 1604.06 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.25 | 35.553 | 61.27 | 85.84 | 102.17 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.6 | 23.585 | 43.1 | 50.05 | 95.37 |
| s6a_local_ns | 740974 | 6.12 | 23.6 | 23.573 | 43.1 | 49.87 | 59.21 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.58 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.527 | 52.0 | 54.65 | 54.65 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.52 | 51.4 | 56.673 | 81.9 | 95.37 | 95.37 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.032 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.734 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.58 | 287.11 | 29.0 | 54.54 |
| 4000 | 178865 | 17.13 | 43.35 | 23.53 | 43.08 |
| 6000 | 180817 | 15.4 | 141.95 | 23.55 | 43.09 |
| 8000 | 180002 | 14.8 | 257.7 | 23.57 | 43.1 |
| 10000 | 180000 | 14.79 | 374.79 | 23.6 | 43.1 |
| 12000 | 18559 | 14.81 | 428.47 | 23.54 | 43.11 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 84.82 | 95.37 |
| 7 | 94 | 63 | 41.73 | 81.9 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 0 | 47 | 70 | 32.62 | 78.41 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 0 | 6 | 280 | 33.72 | 54.87 |
| 7 | 187 | 200 | 35.1 | 54.24 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 19 | 333 | 1 | 10 | 217824 |
| 0 | 18 | 324 | 1 | 9 | 218740 |
| 7 | 19 | 313 | 0 | 0 | 230376 |
| 7 | 27 | 278 | 0 | 0 | 202314 |
| 7 | 15 | 252 | 0 | 0 | 234170 |
| 0 | 13 | 244 | 0 | 0 | 231501 |
| 7 | 18 | 242 | 0 | 0 | 199222 |
| 7 | 17 | 236 | 2 | 25 | 223336 |
| 0 | 27 | 234 | 0 | 0 | 191931 |
| 7 | 12 | 230 | 0 | 0 | 219363 |

=== REPORT_af01.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 19214.4 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 14.37%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423820/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635537/641787/56316/11436 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 882/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/11436 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 575.923 / 2696.8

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
| simulatedNs | 19214.4 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423820 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1100.244 |
| cocAvgWriteResidencyNs | 2.527 |
| cocCoalesceSucc | 3041 |
| cocCoalesceFail | 1144 |
| cocSchdBufFull | 49879 |
| cocLockTableFull | 229124 |
| cocTxReqBufFull | 55046 |
| cocIoStallCycles | 76207 |
| cocRateLimitStallCycles | 151962 |
| cocBypassLockFull | 105886 |
| cocBypassSchdFull | 7301 |
| cocReschedules | 124382 |
| haReadsIn | 635537 |
| haWritesIn | 641787 |
| haTagHit | 882 |
| haTagMiss | 1058735 |
| haEvictions | 56316 |
| haDirtyWritebacks | 11436 |
| haL2bRdBytes | 2958656 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 2924544 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 11436 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 2924544 |
| haHbmRowHit | 3058988 |
| haHbmRowMiss | 417482 |
| haHbmRowConflict | 1946 |
| haHbmAct | 423450 |
| haHbmPre | 10090 |
| haHbmRd | 3387024 |
| haHbmWr | 91392 |
| haHbmRef | 81101 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 186.213 |
| haHbmAvgWriteLatencyNs | 39.343 |
| haRxFull | 265562 |
| haPqFull | 0 |
| haLockFull | 0 |
| haMergeFull | 371271 |
| haLockConflicts | 2448 |
| haTxDatLimitStallCycles | 50 |
| haAvgReadLatencyNs | 459.578 |
| haAvgWriteLatencyNs | 1505.917 |
| dio3dTransactions | 2331983 |
| dio3dFlitsIn_REQ | 423971 |
| dio3dFlitsIn_SNP | 423929 |
| dio3dFlitsIn_DAT | 3388205 |
| dio3dCbusyMarks | 2734888 |
| dio3dTxBlockedCycles | 1090828 |
| averageDio3dTransitCycles_DAT | 15.443 |
| maxDio3dTransitCycles_DAT | 4248 |
| sllcTransactions | 1287933 |
| sllcFlitsIn_REQ | 214724 |
| sllcFlitsIn_SNP | 214700 |
| sllcFlitsIn_RSP | 641141 |
| sllcFlitsIn_DAT | 869349 |
| sllcPldUtil | 0.26 |
| sllcTxBlockedCycles | 132301 |
| averageSllcTransitCycles_REQ | 19.127 |
| averageSllcTransitCycles_RSP | 19.177 |
| averageSllcTransitCycles_DAT | 32.52 |
| maxSllcTransitCycles_DAT | 15019 |
| ringHops | 0 |
| topFlitInjections | 4667523 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3168 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 21 |
| topEtagHits | 61 |
| topHighwayValidUtilAvg | 0.0846 |
| die0_EjectFailures | 563029 |
| die7_EjectFailures | 720874 |
| botEjectFailures | 1283903 |
| botDetourFlits | 124294 |
| botL1SwapEntries | 20383 |
| botL2SwapEntries | 2692 |
| botItagIssued | 7195 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.136 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 169.2 | 575.923 | 2696.8 | 4416.0 | 10841.6 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.968 | 49.2 | 90.0 | 273.2 |
| s2_coc_fwd_ns | 849670 | 0.0 | 3.6 | 9.407 | 44.4 | 164.4 | 1371.2 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.36 | 21.801 | 40.47 | 47.4 | 52.27 |
| s5_ha_mem_ns | 850941 | 9.45 | 465.37 | 1116.964 | 3855.31 | 4543.07 | 5561.66 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 118.39 | 500.589 | 2236.83 | 4108.98 | 10335.46 |
| s6a_bot_ret_ns | 850941 | 6.12 | 34.23 | 259.288 | 1488.56 | 3355.09 | 10329.06 |
| s6a_local_ns | 638943 | 6.12 | 26.84 | 144.882 | 882.07 | 2485.1 | 7025.43 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 111.76 | 456.977 | 2136.71 | 4042.12 | 9339.68 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 42.65 | 128.905 | 542.9 | 1430.88 | 9059.73 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 11.12 | 18.214 | 18.35 | 102.86 | 8350.57 |
| s6a_remote_ns | 211998 | 26.15 | 209.97 | 604.096 | 2480.11 | 4533.68 | 10329.06 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.107 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.737 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.777 | 13.2 | 16.4 | 70.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 467.05 | 238.13 | 29.89 | 54.74 |
| 4000 | 168860 | 600.17 | 311.68 | 203.4 | 788.76 |
| 6000 | 201990 | 455.79 | 429.29 | 334.11 | 1851.67 |
| 8000 | 150410 | 654.78 | 1383.99 | 395.5 | 2341.62 |
| 10000 | 193218 | 860.77 | 1588.35 | 267.48 | 1651.44 |
| 12000 | 129972 | 235.09 | 2217.87 | 57.44 | 86.77 |
| 14000 | 3611 | 14.1 | 1969.15 | 23.61 | 43.13 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 158 | 2252 | 301.87 | 10329.06 |
| 7 | 154 | 2252 | 360.71 | 10242.16 |
| 7 | 160 | 2252 | 913.53 | 10057.16 |
| 7 | 143 | 2252 | 2219.7 | 10054.86 |
| 7 | 159 | 2252 | 267.1 | 10004.99 |
| 7 | 164 | 2252 | 304.21 | 9943.9 |
| 7 | 145 | 2252 | 1598.13 | 9934.93 |
| 7 | 146 | 2252 | 898.87 | 9893.25 |
| 7 | 152 | 2252 | 370.69 | 9885.84 |
| 7 | 144 | 2252 | 1624.69 | 9885.17 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 20 | 93382 | 1010 | 138354 | 279518 |
| 7 | 9 | 72270 | 900 | 183764 | 140125 |
| 7 | 10 | 63960 | 853 | 144117 | 157333 |
| 7 | 24 | 55791 | 914 | 95964 | 278468 |
| 0 | 9 | 52772 | 984 | 145467 | 145769 |
| 0 | 10 | 52022 | 934 | 131622 | 140022 |
| 0 | 20 | 51918 | 318 | 128461 | 234059 |
| 7 | 19 | 50696 | 541 | 108088 | 297057 |
| 7 | 6 | 48008 | 886 | 142174 | 128971 |
| 0 | 19 | 44513 | 328 | 125635 | 277157 |

## 5. 待带出文件清单

| 文件名 | 字节数 | `sanitize_check.py` 结果 |
| --- | ---: | --- |
| `SUMMARY_phase3.md` | 1,250 | `[SAFE TO EXPORT]`（rc=0） |
| `REPORT_ll17.md` | 16,839 | `[SAFE TO EXPORT]`（rc=0） |
| `REPORT_d07.md` | 16,413 | `[SAFE TO EXPORT]`（rc=0） |
| `REPORT_af01.md` | 16,933 | `[SAFE TO EXPORT]`（rc=0） |
| `DIFF_ll17.json` | 41,260 | `[SAFE TO EXPORT]`（rc=0） |
| `DIFF_d07.json` | 39,984 | `[SAFE TO EXPORT]`（rc=0） |
| `DIFF_af01.json` | 41,586 | `[SAFE TO EXPORT]`（rc=0） |
| **合计** | **174,265** | **`[SAFE TO EXPORT] 7 file(s), total=174265 bytes (< 921600)`** |

合规自检：出口目录仅含上述 SUMMARY/REPORT/DIFF 共 7 个文件，无 CSV 原始文件、无 `esl_*_meta.txt`、无原始日志；单文件与聚合门禁均返回 `[SAFE TO EXPORT]`；总大小 174,265 字节，严格小于 921,600 字节（900 KB）。全过程未读取/引用/修改任何内部 ESL 源码，未修改 MoonSim 源码。

本轮观察（供下一轮定位参考，均来自已脱敏指标）：在 HHA 五类流水线资源池按 `p_pipelineCnt` 独立配置后，三例仍全部排空（drained=1、leaked=0）。时序偏差 d07 为 5.87%（最优），af01 14.37%，ll17 29.62%；ll17 的 s6a 远端回程均值 2373.9 ns（P95 9224.8 ns）与 s5 的 555.4 ns 仍是主要贡献，且时间桶显示 6000~14000 ns 区间 E2E 均值抬升至 3.1~3.9 μs。新增的 Bottom Die 环级热点显示 ll17 的 eject 失败集中在 die7 ring18/14 与 die0 ring24/18/22，af01 集中在 die7 ring20/9/10 与 die0 ring9/10，d07 的绝对量级小两个数量级。
