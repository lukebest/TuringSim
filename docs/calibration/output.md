收到。先查看 Step 4 已完成到哪个变体，据此标注未完成的项。



Step 4 的 5 个变体已产出报告；`tx8` 未完成（其后台任务仍在运行或已中断）。我来确认后台任务状态，避免它与 Step 5/6 争用同一目录。





Step 4 的现状是：`miss66/miss88/miss132/pq88/miss88_pq88` 五个变体已有完整报告；`tx8` 只写出统计文件，却没有生成统计文件和 `REPORT_ll17.md`，对应的后台任务已不存在，因此视为未完成。现在执行 Step 5；脚本会让 `tx8` 行显示 `n/a`。





Step 5 完成，`tx8` 按未完成标注为 `n/a`。现在执行 Step 6：打包并运行脱敏门禁。





脱敏门禁通过：13 个文件、261,165 字节 < 900 KB，无文件被移除（`tx8` 因无报告未拷入）。现在打印汇总、消融表和三个用例的关键段落。







Round 19 执行完毕，脱敏门禁通过。Step 4 的 `tx8` 按你的要求没有重跑，表中已标为 `n/a`。

---

## 1. 执行状态

| Step | 内容 | 退出码 / 结果 |
|---|---|---|
| 1a | 源码检查（34 项，逐条直接执行） | **全部 rc=0** |
| 1b | `cmake` 配置 / 强制重编 `simulator` | 0 / 0（实际重建了 `HomeAgent.cpp` 与 `memsim`，20:59 链接） |
| 1c | `simulator` / `$ESL_DIR/sim` 可执行 | 0 / 0 |
| 1d | 用例发现 | ll17 `found=yes`、d07 `found=yes`、af01 `found=yes` |
| 1e | `df` Avail | **721G** |
| 2 | ll17 / d07 / af01 新默认全量 | 全部 0（`reuse=1`，`stim_sys=on`） |
| 3 | `SUMMARY_phase3.md` | 0 |
| 4 | ll17 扫描 6 变体 | 5 个完成（rc=0）；**`tx8` 未完成**（见下） |
| 5 | `ABLATION_ll17_r19.md` | 0，`tx8` 显示 `n/a`，无报错中断 |
| 6 | 打包 + `sanitize_check.py` | 0，`[SAFE TO EXPORT] 13 file(s), total=261165 bytes (< 921600)` |

**关于 `tx8`（未完成，已标注）**：后台任务在写统计文件时中断，任务 ID 已不存在。目录下只有 `moon/config.txt`、`trace/calib_events.csv`，**没有统计文件，也没有 `REPORT_ll17.md`**，`diff.log` 为 0 字节。`moon.log` 末行显示它是 `stimInj=1725640 stimPend=0 inFlight=950` 后开始写文件时中断的。按你的指示未重跑，Step 5 表中该行全部为 `n/a`，Step 6 也未拷入任何 `tx8` 报告。

## 2. CASE_STATUS / ABL_STATUS

```
CASE_STATUS case=ll17 reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 reuse=1 stim_sys=on exit_cycle=42000 esl_rc=0 moon_rc=0 diff_rc=0
```

```
ABL_STATUS variant=miss66 moon_rc=0 diff_rc=0
ABL_STATUS variant=miss88 moon_rc=0 diff_rc=0
ABL_STATUS variant=miss132 moon_rc=0 diff_rc=0
ABL_STATUS variant=pq88 moon_rc=0 diff_rc=0
ABL_STATUS variant=miss88_pq88 moon_rc=0 diff_rc=0
ABL_STATUS variant=tx8 moon_rc=INCOMPLETE diff_rc=SKIP   ← 未由脚本打印；按实际状态补记
```

`tx8` 这一行不是 Step 4 打印的：该后台任务的 stdout 未落盘（日志文件不存在），脚本本身没有打印任何 `tx8` 行。这里是为了如实反映状态而补记的，`INCOMPLETE` 是我的判定，依据是目录内没有统计文件和报告。

## 3. SUMMARY_phase3.md（原样）

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 18806.8 (1) | 638.6 / 3000.4 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13386.4 (1) | 17.426 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 21607.272 (1) | 1476.532 / 2552.4 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635529/641802/56316/11444 | 846925.2 vs 846926.0 | 11564.0 vs 9336.5 | 423419/11444 vs 423420/9157 | 869411 vs 865630 | 133813/1027469 |
| d07 | 469/1117938/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44416 vs 32820 | 0/19512 |
| ll17 | 2581057/1145/59201/92 | 860362.0 vs 860362.2 | 226.8 vs 316.2 | 1720360/92 vs 1720363/98 | 1720520 vs 1720552 | 0/0 |
```

## 4. ABLATION_ll17_r19.md（原样）

```markdown
# Round 19 ll17 Config Sweep (baseline = new Round 19 defaults)

Variants: `miss66`=ha.p_miss_buf_capacity=132, `miss88`=ha.p_miss_buf_capacity=176, `miss132`=ha.p_miss_buf_capacity=264, `pq88`=ha.p_protocol_que_depth=176, `miss88_pq88`=both, `tx8`=ha.p_tx_dat_buffer_depth=8

## Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haHbmAvgReadLat | RowConflict | Pre |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: |
| baseline | 21607.272 | 19600.0 | 1353.6/1476.532/2552.4/13240.8 | 1193.73/1231.489/2222.89/4876.68 | 174.69/297.1 | 882.679 | 106.515 | 282 | 8333 |
| miss66 | 23266.4 | 19600.0 | 795.2/2068.121/8064.8/16180.0 | 370.29/418.426/844.57/1660.22 | 1576.409/7503.8 | 349.15 | 136.36 | 2205 | 17631 |
| miss88 | 22299.2 | 19600.0 | 756.0/1996.902/7698.8/15415.6 | 304.68/363.445/751.16/1484.52 | 1560.461/7209.79 | 322.455 | 166.859 | 6175 | 26151 |
| miss132 | 24957.6 | 19600.0 | 797.6/2367.04/8809.6/17321.6 | 303.57/350.424/715.02/1363.31 | 1942.899/8336.91 | 317.304 | 177.771 | 7022 | 27838 |
| pq88 | 21756.4 | 19600.0 | 1334.8/1467.534/2520.4/14000.8 | 1162.6/1201.514/2161.17/4690.97 | 195.663/371.14 | 862.721 | 106.699 | 306 | 8454 |
| miss88_pq88 | 23640.8 | 19600.0 | 763.2/2153.994/8258.4/16769.6 | 301.35/354.217/732.81/1437.26 | 1726.645/7788.1 | 317.298 | 169.806 | 6473 | 26917 |
| tx8 | n/a | n/a | n/a/n/a/n/a/n/a | n/a/n/a/n/a/n/a | n/a/n/a | n/a | n/a | n/a | n/a |

## Queue / Bottleneck Counters

| Variant | Drained/InFlight/Leaked | haRxFull | haPqFull | haLockFull | haLockConflicts | haTxDatFull | haDatBufFull | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcRSP | cocReadResidNs |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 1568659 | 1488442 | 0 | 2886 | 0 | 0 | 572737 | 18858 | 9 | 0 | 860617 | 1458.847 |
| miss66 | 1/0/0 | 1132033 | 768397 | 0 | 2264 | 0 | 0 | 1552966 | 26073 | 2888 | 108914 | 860617 | 2050.794 |
| miss88 | 1/0/0 | 828756 | 522378 | 0 | 2139 | 0 | 0 | 1459965 | 26442 | 2398 | 91645 | 860617 | 1979.533 |
| miss132 | 1/0/0 | 754782 | 466377 | 2538977 | 2108 | 0 | 0 | 1567071 | 24192 | 3655 | 181698 | 860618 | 2349.849 |
| pq88 | 1/0/0 | 1534123 | 1452525 | 0 | 2895 | 0 | 0 | 688043 | 21349 | 70 | 0 | 860617 | 1449.857 |
| miss88_pq88 | 1/0/0 | 646081 | 399059 | 0 | 2132 | 0 | 0 | 1471798 | 23444 | 3299 | 117919 | 860617 | 2136.704 |
| tx8 | n/a/n/a/n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a |
```

## 5. 各用例关键摘要（原样）

### === REPORT_ll17.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 21607.272 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 10.24%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720865/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581057/1145/59201/92 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 985/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/92 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1476.532 / 2552.4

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
| simulatedNs | 21607.272 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720865 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 1458.847 |
| cocAvgWriteResidencyNs | 7.666 |
| cocCoalesceSucc | 4055 |
| cocCoalesceFail | 50899 |
| cocSchdBufFull | 818063 |
| cocLockTableFull | 893453 |
| cocTxReqBufFull | 15028 |
| cocIoStallCycles | 276006 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 630749 |
| cocBypassSchdFull | 612038 |
| cocReschedules | 313603 |
| haReadsIn | 2581057 |
| haWritesIn | 1145 |
| haTagHit | 985 |
| haTagMiss | 2580792 |
| haEvictions | 59201 |
| haDirtyWritebacks | 92 |
| haL2bRdBytes | 58048 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17408 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 92 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17408 |
| haHbmRowHit | 5193481 |
| haHbmRowMiss | 1688169 |
| haHbmRowConflict | 282 |
| haHbmAct | 1689960 |
| haHbmPre | 8333 |
| haHbmRd | 6881388 |
| haHbmWr | 544 |
| haHbmRef | 86243 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 106.515 |
| haHbmAvgWriteLatencyNs | 21.262 |
| haRxFull | 1568659 |
| haPqFull | 1488442 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 2886 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 882.679 |
| haAvgWriteLatencyNs | 144.863 |
| dio3dTransactions | 4304563 |
| dio3dFlitsIn_REQ | 860642 |
| dio3dFlitsIn_SNP | 860943 |
| dio3dFlitsIn_DAT | 3442049 |
| dio3dCbusyMarks | 1841518 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.565 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581475 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 860617 |
| sllcFlitsIn_DAT | 1720520 |
| sllcPldUtil | 0.4495 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.263 |
| averageSllcTransitCycles_RSP | 19.176 |
| averageSllcTransitCycles_DAT | 23.342 |
| maxSllcTransitCycles_DAT | 46 |
| ringHops | 0 |
| topFlitInjections | 5173754 |
| topFlitEjections | 5173760 |
| topEjectFailures | 2075 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 74 |
| topHighwayValidUtilAvg | 0.0833 |
| die0_EjectFailures | 218954 |
| die7_EjectFailures | 353783 |
| botEjectFailures | 572737 |
| botDetourFlits | 214224 |
| botL1SwapEntries | 18858 |
| botL2SwapEntries | 9 |
| botItagIssued | 783 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1436 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1353.6 | 1476.532 | 2552.4 | 6572.0 | 13240.8 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.117 | 31.2 | 63.6 | 323.6 |
| s2_coc_fwd_ns | 1723692 | 0.0 | 3.6 | 19.587 | 13.6 | 502.8 | 12627.6 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.44 | 21.92 | 40.56 | 47.5 | 56.49 |
| s5_ha_mem_ns | 1725640 | 18.9 | 1193.73 | 1231.489 | 2222.89 | 2703.82 | 4876.68 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 54.33 | 180.422 | 302.88 | 4892.04 | 12730.27 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 48.58 | 174.69 | 297.1 | 4885.7 | 12724.64 |
| s6a_local_ns | 865161 | 6.13 | 28.46 | 132.777 | 58.94 | 4783.6 | 9138.16 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 29.47 | 171.671 | 327.48 | 4948.4 | 12678.46 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 33.58 | 32.249 | 55.12 | 57.94 | 600.54 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.68 | 12.91 | 17.23 | 18.34 | 25.57 |
| s6a_remote_ns | 860479 | 22.8 | 78.06 | 216.83 | 376.2 | 4991.58 | 12724.64 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.175 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.494 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.174 | 11.2 | 12.4 | 45.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 386.47 | 254.32 | 64.42 | 129.77 |
| 6000 | 299505 | 897.07 | 734.71 | 100.65 | 267.04 |
| 8000 | 290348 | 1339.23 | 1050.13 | 220.02 | 359.76 |
| 10000 | 296178 | 1669.94 | 1349.96 | 245.03 | 387.3 |
| 12000 | 302268 | 2052.62 | 1757.17 | 224.39 | 388.8 |
| 14000 | 268862 | 2324.59 | 2073.93 | 178.18 | 367.66 |
| 16000 | 25833 | 2190.92 | 1934.03 | 138.98 | 263.64 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 163 | 9192 | 99.45 | 12724.64 |
| 7 | 162 | 9124 | 103.38 | 12724.35 |
| 7 | 161 | 9148 | 94.23 | 12714.91 |
| 7 | 160 | 9092 | 126.61 | 12713.81 |
| 7 | 164 | 9168 | 100.0 | 12690.3 |
| 7 | 165 | 9092 | 103.53 | 12660.45 |
| 7 | 111 | 9088 | 112.13 | 12575.63 |
| 7 | 117 | 9132 | 101.0 | 12570.99 |
| 7 | 115 | 9358 | 91.23 | 12550.94 |
| 7 | 116 | 9346 | 91.16 | 12550.07 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 18 | 83662 | 2484 | 70769 | 301734 |
| 7 | 14 | 82335 | 2457 | 70802 | 302892 |
| 7 | 22 | 73878 | 2706 | 70718 | 301139 |
| 0 | 24 | 66239 | 2420 | 64910 | 303578 |
| 0 | 20 | 65898 | 2422 | 64382 | 301695 |
| 0 | 16 | 61849 | 1914 | 57449 | 301670 |
| 7 | 20 | 35838 | 962 | 24794 | 386265 |
| 7 | 16 | 28941 | 1142 | 20152 | 386739 |
| 7 | 15 | 17087 | 591 | 11698 | 426189 |
| 0 | 25 | 15877 | 422 | 11060 | 427004 |
```

### === REPORT_d07.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 13386.4 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 5.89%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=435/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 469/1117938/22075/22070 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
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
| simulatedNs | 13386.4 |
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
| cocAvgReadResidencyNs | 452.323 |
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
| haHbmRowHit | 163917 |
| haHbmRowMiss | 12730 |
| haHbmRowConflict | 1 |
| haHbmAct | 12737 |
| haHbmPre | 14 |
| haHbmRd | 112 |
| haHbmWr | 176536 |
| haHbmRef | 60627 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 139.544 |
| haHbmAvgWriteLatencyNs | 44.132 |
| haRxFull | 4498 |
| haPqFull | 1188 |
| haLockFull | 21719 |
| haMergeFull | 604474 |
| haLockConflicts | 2866 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 388.275 |
| haAvgWriteLatencyNs | 314.654 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3348333 |
| dio3dTxBlockedCycles | 19512 |
| averageDio3dTransitCycles_DAT | 10.115 |
| maxDio3dTransitCycles_DAT | 73 |
| sllcTransactions | 771312 |
| sllcFlitsIn_REQ | 190014 |
| sllcFlitsIn_SNP | 190078 |
| sllcFlitsIn_RSP | 380092 |
| sllcFlitsIn_DAT | 44416 |
| sllcPldUtil | 0.0583 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 19.064 |
| maxSllcTransitCycles_DAT | 23 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6093 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 12 |
| topHighwayValidUtilAvg | 0.1156 |
| die0_EjectFailures | 3770 |
| die7_EjectFailures | 3572 |
| botEjectFailures | 7342 |
| botDetourFlits | 64164 |
| botL1SwapEntries | 94 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1258 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.426 | 22.8 | 46.0 | 1852.8 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739967 | 0.0 | 2.0 | 2.708 | 2.4 | 5.2 | 1378.4 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.814 | 40.48 | 47.42 | 54.4 |
| s5_ha_mem_ns | 741244 | 9.45 | 198.49 | 210.72 | 470.38 | 528.2 | 1601.28 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.26 | 35.545 | 61.27 | 85.44 | 100.97 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.6 | 23.584 | 43.1 | 50.06 | 94.17 |
| s6a_local_ns | 740974 | 6.12 | 23.6 | 23.572 | 43.09 | 49.88 | 59.21 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.526 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.503 | 51.91 | 55.05 | 55.05 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.567 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.92 | 51.4 | 56.596 | 82.3 | 94.17 | 94.17 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.032 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.734 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.41 | 286.97 | 28.99 | 54.54 |
| 4000 | 178865 | 17.13 | 43.56 | 23.53 | 43.07 |
| 6000 | 180817 | 15.4 | 142.03 | 23.55 | 43.09 |
| 8000 | 180002 | 14.8 | 257.82 | 23.57 | 43.08 |
| 10000 | 180000 | 14.79 | 375.08 | 23.61 | 43.1 |
| 12000 | 18559 | 14.81 | 429.0 | 23.54 | 43.09 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 84.42 | 94.17 |
| 7 | 94 | 63 | 41.83 | 82.3 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 0 | 47 | 70 | 32.72 | 76.01 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 0 | 6 | 280 | 33.72 | 54.87 |
| 7 | 187 | 200 | 35.1 | 54.24 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 18 | 350 | 2 | 21 | 218737 |
| 0 | 19 | 335 | 2 | 22 | 217817 |
| 0 | 25 | 308 | 0 | 0 | 234369 |
| 7 | 19 | 280 | 1 | 10 | 230372 |
| 7 | 18 | 254 | 0 | 0 | 199230 |
| 0 | 13 | 251 | 0 | 0 | 231500 |
| 0 | 24 | 251 | 0 | 0 | 203486 |
| 0 | 17 | 249 | 2 | 18 | 233273 |
| 7 | 12 | 245 | 0 | 0 | 219348 |
| 7 | 13 | 235 | 0 | 0 | 220227 |
```

### === REPORT_af01.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 18806.8 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 11.95%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423812/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635529/641802/56316/11444 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 873/1058736 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423419/11444 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 638.6 / 3000.4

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
| simulatedNs | 18806.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423812 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1225.249 |
| cocAvgWriteResidencyNs | 2.514 |
| cocCoalesceSucc | 3049 |
| cocCoalesceFail | 1151 |
| cocSchdBufFull | 49425 |
| cocLockTableFull | 241320 |
| cocTxReqBufFull | 57035 |
| cocIoStallCycles | 77312 |
| cocRateLimitStallCycles | 151690 |
| cocBypassLockFull | 119474 |
| cocBypassSchdFull | 6933 |
| cocReschedules | 122997 |
| haReadsIn | 635529 |
| haWritesIn | 641802 |
| haTagHit | 873 |
| haTagMiss | 1058736 |
| haEvictions | 56316 |
| haDirtyWritebacks | 11444 |
| haL2bRdBytes | 2960384 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384832 |
| haDmcWrBytes | 2926848 |
| haHbmRdReqs | 423419 |
| haHbmWrReqs | 11444 |
| haHbmRdBytes | 108384832 |
| haHbmWrBytes | 2926848 |
| haHbmRowHit | 3057358 |
| haHbmRowMiss | 419249 |
| haHbmRowConflict | 1883 |
| haHbmAct | 424742 |
| haHbmPre | 9465 |
| haHbmRd | 3387026 |
| haHbmWr | 91464 |
| haHbmRef | 79499 |
| haHbmWrDrains | 10 |
| haHbmAvgReadLatencyNs | 141.729 |
| haHbmAvgWriteLatencyNs | 35.383 |
| haRxFull | 446857 |
| haPqFull | 717209 |
| haLockFull | 2056224 |
| haMergeFull | 374940 |
| haLockConflicts | 2238 |
| haTxDatLimitStallCycles | 33 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 614.216 |
| haAvgWriteLatencyNs | 1410.658 |
| dio3dTransactions | 2331959 |
| dio3dFlitsIn_REQ | 423968 |
| dio3dFlitsIn_SNP | 423924 |
| dio3dFlitsIn_DAT | 3388197 |
| dio3dCbusyMarks | 2775293 |
| dio3dTxBlockedCycles | 1027469 |
| averageDio3dTransitCycles_DAT | 15.195 |
| maxDio3dTransitCycles_DAT | 4843 |
| sllcTransactions | 1076261 |
| sllcFlitsIn_REQ | 214749 |
| sllcFlitsIn_SNP | 214690 |
| sllcFlitsIn_RSP | 429439 |
| sllcFlitsIn_DAT | 869411 |
| sllcPldUtil | 0.2606 |
| sllcTxBlockedCycles | 133813 |
| averageSllcTransitCycles_REQ | 19.123 |
| averageSllcTransitCycles_RSP | 19.073 |
| averageSllcTransitCycles_DAT | 31.71 |
| maxSllcTransitCycles_DAT | 15606 |
| ringHops | 0 |
| topFlitInjections | 4667534 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3025 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 16 |
| topEtagHits | 55 |
| topHighwayValidUtilAvg | 0.0864 |
| die0_EjectFailures | 490956 |
| die7_EjectFailures | 705288 |
| botEjectFailures | 1196244 |
| botDetourFlits | 106996 |
| botL1SwapEntries | 19456 |
| botL2SwapEntries | 2935 |
| botItagIssued | 6611 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1314 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 172.8 | 638.6 | 3000.4 | 4111.6 | 10048.0 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.94 | 48.8 | 89.6 | 250.8 |
| s2_coc_fwd_ns | 849665 | 0.0 | 3.6 | 9.418 | 44.4 | 164.0 | 953.2 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.36 | 21.809 | 40.48 | 47.41 | 75.99 |
| s5_ha_mem_ns | 850941 | 9.45 | 587.69 | 1182.581 | 3580.64 | 4256.18 | 6241.65 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 94.7 | 374.755 | 1696.4 | 3286.67 | 9641.08 |
| s6a_bot_ret_ns | 850941 | 6.12 | 33.95 | 196.135 | 1076.42 | 2586.34 | 9634.68 |
| s6a_local_ns | 638943 | 6.12 | 26.41 | 105.902 | 553.84 | 1853.48 | 5489.75 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 57.27 | 325.907 | 1555.13 | 3144.18 | 9439.21 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 41.84 | 124.448 | 533.56 | 1425.22 | 9078.02 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 17.734 | 17.79 | 102.86 | 8676.94 |
| s6a_remote_ns | 211998 | 26.18 | 146.57 | 468.089 | 1964.63 | 3715.48 | 9634.68 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.118 | 4.8 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.747 | 3.6 | 4.0 | 7.2 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.78 | 13.2 | 16.8 | 57.2 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.18 | 237.93 | 29.24 | 54.74 |
| 4000 | 168860 | 584.15 | 337.55 | 174.88 | 647.4 |
| 6000 | 201990 | 453.88 | 519.75 | 306.46 | 1715.06 |
| 8000 | 150410 | 833.21 | 1681.92 | 238.51 | 1387.78 |
| 10000 | 193218 | 997.33 | 1684.68 | 172.09 | 961.38 |
| 12000 | 129972 | 259.74 | 1986.25 | 47.5 | 76.42 |
| 14000 | 3611 | 14.1 | 1934.98 | 23.57 | 43.12 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 159 | 2252 | 237.09 | 9634.68 |
| 7 | 161 | 2252 | 353.29 | 9617.9 |
| 7 | 154 | 2252 | 419.28 | 9557.25 |
| 7 | 151 | 2252 | 393.78 | 9529.4 |
| 7 | 153 | 2252 | 294.05 | 9515.37 |
| 7 | 152 | 2252 | 346.33 | 9510.22 |
| 7 | 148 | 2252 | 1031.63 | 9507.29 |
| 7 | 143 | 2252 | 1478.81 | 9489.94 |
| 7 | 142 | 2252 | 2053.75 | 9475.64 |
| 7 | 144 | 2252 | 913.41 | 9466.06 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 20 | 89521 | 1435 | 138663 | 264750 |
| 7 | 9 | 75521 | 1154 | 202100 | 137685 |
| 7 | 10 | 66209 | 985 | 170844 | 151157 |
| 7 | 19 | 57357 | 541 | 121038 | 278445 |
| 0 | 10 | 53107 | 722 | 117127 | 136643 |
| 7 | 6 | 52315 | 1007 | 152300 | 128995 |
| 7 | 13 | 46964 | 722 | 108378 | 274344 |
| 0 | 20 | 46588 | 202 | 92146 | 223719 |
| 0 | 9 | 45935 | 926 | 128240 | 142965 |
| 7 | 22 | 43957 | 692 | 120710 | 224872 |
```
```

## 6. 待带出文件清单

| 文件 | 字节数 | sanitize_check.py |
|---|---:|---|
| `SUMMARY_phase3.md` | 1,240 | `[SAFE TO EXPORT]` |
| `REPORT_ll17.md` | 16,794 | `[SAFE TO EXPORT]` |
| `DIFF_ll17.json` | 41,330 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 16,465 | `[SAFE TO EXPORT]` |
| `DIFF_d07.json` | 40,050 | `[SAFE TO EXPORT]` |
| `REPORT_af01.md` | 16,974 | `[SAFE TO EXPORT]` |
| `DIFF_af01.json` | 41,596 | `[SAFE TO EXPORT]` |
| `ABLATION_ll17_r19.md` | 2,592 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_miss66.md` | 16,830 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_miss88.md` | 16,829 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_miss132.md` | 16,847 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_pq88.md` | 16,794 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_miss88_pq88.md` | 16,824 | `[SAFE TO EXPORT]` |
| **合计** | **261,165** | 门禁：`[SAFE TO EXPORT] 13 file(s), total=261165 bytes (< 921600)` |

文件位于 `~/TuringSim/out_calib_phase3/export_ready_round19/`，共 13 个；无 `REMOVED_UNSAFE`，不含 CSV、`*_meta.txt` 或原始日志，总大小 261,165 字节，严格小于 900 KB。`tx8` 没有报告，因此不在清单中。

## 数据侧要点（供你判断，非执行结论）

- **新默认的效果在三个用例上方向一致，且 ll17 幅度最大**：ll17 从 Round 17 的 26,279.6 ns 降到 **21,607.272 ns**，与 ESL 的偏差从 34.08% 收窄到 **10.24%**；E2E P95 8,536.8 → 2,552.4 ns；`haLockFull`/`haTxDatFull`/`haDatBufFull`/`haHbmRowConflict` 分别为 0/0/0/282（Round 17 为 1.84M/3.19M/219,900/7,735）。
- af01 18,806.8 ns、偏差 11.95%（Round 17 为 19,057.6 ns / 13.44%）；d07 13,386.4 ns、偏差 5.89%，基本持平（d07 几乎无远端流量，`haLockFull` 21,719 是 Round 19 新出现的唯一非零锁表压力）。
- **扫描中没有变体优于新默认**：`miss66` 23,266.4、`miss88` 22,299.2、`miss132` 24,957.6、`pq88` 21,756.4、`miss88_pq88` 23,640.8，均高于基线 21,607.272。`pq88` 最接近（+149 ns）。
- **放大 miss-buffer 反而变差的原因很清楚**：`miss66/88/132` 的 `s6a_bot_ret` 均值从 174.69 跳到 1,560–1,943 ns，`botEjectFailures` 从 572,737 升到 1.46M–1.57M，`sllcTxBlockedCycles` 从 0 升到 91k–182k。这看起来是 HA 侧限制放松后，压力转移成了 SLLC/bot 返回路径的瓶颈；不过这只是我从计数器做的推断，需要你确认。
- `miss132` 额外触发 `haLockFull` 2.54M，是唯一锁表再次饱和的扫描项。
- `export_ready`（Round 19 之前的目录）与 `export_ready_ablation`（Round 18）都保持原样，没有改动。
- 粘贴以打印输出为准，个别行的空白字符可能被规范化为单空格，数值与结构未改动；如需逐字节一致，直接取 `export_ready_round19/` 下的原文件。
