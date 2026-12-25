Round 32 的 Step 1–5 已完成，af01 已回到正轨。现在运行 Step 6 的导出校验。



# Round 32 · Phase 3 Iter 25 执行报告

## 1. 执行状态

| Step | 内容 | 退出码 |
| --- | --- | --- |
| Step 1 | 公共初始化 + 强制重编 `simulator` + 缓存/磁盘检查 | 0（100 条 rc=0，全部为 0） |
| Step 2 | 3 个基线（ll17 / d07 / af01），ESL 复用缓存 | 0 |
| Step 3 | SUMMARY_phase3.md | 0 |
| Step 4 | `af01:hbm_q512` 纯 Moon 变体 | 0 |
| Step 5 | ABLATION_r32.md | 0（全文无分号） |
| Step 6 | 导出目录 + sanitize 门禁 | 0 |

- `SRC_HASH` 前 12 位：`a333f7932428`
- `df` Avail：`687G`（共 1007G，已用 270G，Use 29%）
- 用例缓存检查：`case=ll17 found=yes`、`case=d07 found=yes`、`case=af01 found=yes`
- 本轮使用 R32 新默认：`txPldPackMode=3`（每 lane 独立 769 bit、无残余结转、固定优先级 + 152 bit 分段 DAT 续传，`laneCnt==1` 仍整包）、Coc 下行恢复 `id % subs` 双子通道交替并保留 `ack->addr = d.addr`、TagDir 512 set `mode0`、detour 口径不变、R29 的 proxy 脏回写直达 HBM / 主流水不叠 5+12 / per-pipeline 88-192-88 / datBuf 256 / merge 62 / `dozeDirectBypass=false` 全部保留；共 3 个基线 + 1 个 `af01:hbm_q512` 变体。
- Step 1 编译仅 `-Wunused-*` 警告，不影响退出码；`REPORT_ll17.md` 的 `topItagIssued` 由 4 变为 0，属正常统计波动。

**本轮结果**

| Case | Moon ns | ESL ns | 偏差 | 上一轮（R31） |
| --- | ---: | ---: | ---: | ---: |
| ll17 | 18644.904 | 19488.0 | +4.33% | 18675.2（+4.17%） |
| d07 | 13551.6 | 14224.4 | +4.73% | 13672.8（−3.88%） |
| af01 | 17607.408 | 16800.4 | +4.80% | 27140.8（+61.55%） |
| af01:hbm_q512 | 17204.8 | 16800.4 | +2.41% | 25500.0（+51.78%） |

三个基线都进入 ±5% 以内，R31 的 af01 退化已消除，说明回退 Coc `ioSubChannel` 是有效修复。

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
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 17607.408 (1) | 335.823 / 1319.6 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13551.6 (1) | 16.932 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 18644.904 (1) | 726.779 / 1201.2 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635504/642658/58912/13100 | 846925.2 vs 846926.0 | 13203.8 vs 9336.5 | 423418/13100 vs 423420/9157 | 872825 vs 865574 | 20896/202603 |
| d07 | 388/1117927/22106/22098 | 737451.2 vs 701159.1 | 22205.8 vs 15321.0 | 44/22098 vs 45/15890 | 44375 vs 32836 | 0/0 |
| ll17 | 2581045/1147/59201/109 | 860362.0 vs 860363.0 | 238.0 vs 318.0 | 1720359/109 vs 1720363/98 | 1720528 vs 1720712 | 0/0 |
```

## 4. ABLATION_r32.md 全文

```markdown
# Round 32 Phase 3 HBM Queue Depth Sweep (SLLC mode 3 segmented default + COC subchannel restored)

Variant overrides: hbm_q512 uses hbm.rd_queue_depth=512 hbm.wr_queue_depth=512 hbm.wr_drain_high=384 hbm.wr_drain_low=128

Baseline uses txPldPackMode=3 (per-lane 769b fixed priority with 152b segmented DAT) and Coc id modulo subchannel restored, keeping R29 HA/COC defaults unchanged.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18644.904 | 19488.0 | 702.0/726.779/1201.2/4064.0 | 17.2/1866.4 | 598.81/616.556/1063.63/2607.08 | 47.719/91.58/289.96 | 471.552 | 112.446 | 115.711 | 20.0 | 0.892 | 6882042 | 7715294 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 702 | 5202562 | 1678778 | 1683155 | 11605 | 79205 | 1720359 | 109 | 59201 | 109 | 256 | 16 | 20 | 452 | 35550 | 1483471 | 1108700 | 0 | 0 | 88 | 90 | 5 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 152 | 105 | 0 | 0 | 0.521 | 19.764 | 31 | 0 | 860619 | 708.612 | 318127 | 1165222 | 159654 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13551.6 | 14224.4 | 14.8/16.932/22.8/1226.0 | 2.4/908.0 | 330.27/342.673/627.17/1626.3 | 23.225/42.97/95.2 | 186.115 | 319.135 | 135.933 | 44.563 | 0.1815 | 176882 | 974327 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 164686 | 12196 | 12204 | 13 | 60579 | 44 | 22098 | 22106 | 22098 | 8 | 146 | 0 | 6362 | 504108 | 3779 | 0 | 78801 | 722806 | 58 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 5977 | 62 | 0 | 0 | 0.0575 | 19.039 | 22 | 0 | 380081 | 343.929 | 1124 | 0 | 0 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 17607.408 | 16800.4 | 154.0/335.823/1319.6/6255.6 | 46.4/1085.6 | 230.19/596.055/2624.88/5763.49 | 85.494/330.63/5939.03 | 359.16 | 643.377 | 160.906 | 32.159 | 0.5862 | 3491656 | 5956190 |
| hbm_q512 | 17204.8 | 16800.4 | 154.4/318.471/1291.6/4886.8 | 45.6/1096.4 | 232.41/550.769/2322.97/4417.98 | 88.263/359.18/4369.63 | 332.327 | 611.918 | 161.532 | 32.484 | 0.5923 | 3490886 | 5893539 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2729 | 3070328 | 418599 | 426073 | 11050 | 71094 | 423418 | 13100 | 58912 | 13100 | 256 | 208 | 772684 | 3882 | 312349 | 148746 | 116 | 1190162 | 264640 | 88 | 192 | 62 |
| hbm_q512 | 3057 | 3070948 | 416881 | 425080 | 11940 | 70784 | 423417 | 13004 | 58912 | 13004 | 477 | 272 | 0 | 3943 | 320305 | 143972 | 120 | 1133010 | 274510 | 88 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 340807 | 8648 | 673 | 20896 | 0.2793 | 21.093 | 5377 | 202603 | 430295 | 621.642 | 84443 | 134262 | 32059 |
| hbm_q512 | 1/0/0 | 400993 | 9638 | 844 | 24649 | 0.2858 | 21.42 | 3837 | 221940 | 430236 | 587.025 | 86265 | 135600 | 30186 |
```

## 5. REPORT 关键段

### === REPORT_ll17.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 18644.904 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 4.33%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1720853/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581045/1147/59201/109 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 974/2580791 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720359/109 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 726.779 / 1201.2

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
| simulatedNs | 18644.904 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725639 |
| stimResponses | 1725639 |
| cocReadsIn | 1724919 |
| cocReadsOut | 1720853 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587456 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 708.612 |
| cocAvgWriteResidencyNs | 5.902 |
| cocCoalesceSucc | 4066 |
| cocCoalesceFail | 62678 |
| cocSchdBufFull | 159654 |
| cocLockTableFull | 1165222 |
| cocTxReqBufFull | 24893 |
| cocIoStallCycles | 275031 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 909773 |
| cocBypassSchdFull | 94495 |
| cocReschedules | 318127 |
| haReadsIn | 2581045 |
| haWritesIn | 1147 |
| haTagHit | 974 |
| haTagMiss | 2580791 |
| haEvictions | 59201 |
| haDirtyWritebacks | 109 |
| haL2bRdBytes | 60928 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204352 |
| haDmcWrBytes | 20992 |
| haHbmRdReqs | 1720359 |
| haHbmWrReqs | 109 |
| haHbmRdBytes | 220204352 |
| haHbmWrBytes | 20992 |
| haHbmRowHit | 5202562 |
| haHbmRowMiss | 1678778 |
| haHbmRowConflict | 702 |
| haHbmAct | 1683155 |
| haHbmPre | 11605 |
| haHbmRd | 6881386 |
| haHbmWr | 656 |
| haHbmRef | 79205 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 115.711 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haHbmDataCycles | 6882042 |
| haHbmActiveCycles | 7715294 |
| haHbmEfficiency | 0.892 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 16 |
| haHbmAxiStallCycles | 20 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 452 |
| haHbmTdmWakeStallCycles | 35550 |
| haHbmReadLatencyCount | 1720359 |
| haHbmMaxReadLatencyNs | 538.055 |
| haRxFull | 1483471 |
| haPqFull | 1108700 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 2304 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 471.552 |
| haAvgWriteLatencyNs | 112.446 |
| dio3dTransactions | 4304527 |
| dio3dFlitsIn_REQ | 860638 |
| dio3dFlitsIn_SNP | 860935 |
| dio3dFlitsIn_DAT | 3442037 |
| dio3dCbusyMarks | 2174913 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.752 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581481 |
| sllcFlitsIn_REQ | 430306 |
| sllcFlitsIn_SNP | 430313 |
| sllcFlitsIn_RSP | 860619 |
| sllcFlitsIn_DAT | 1720528 |
| sllcPldUtil | 0.521 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.0 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 19.764 |
| maxSllcTransitCycles_DAT | 31 |
| ringHops | 0 |
| topFlitInjections | 5173758 |
| topFlitEjections | 5173758 |
| topEjectFailures | 2264 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 50 |
| topHighwayValidUtilAvg | 0.0965 |
| die0_EjectFailures | 102 |
| die7_EjectFailures | 50 |
| botEjectFailures | 152 |
| botDetourFlits | 214203 |
| botL1SwapEntries | 105 |
| botL2SwapEntries | 0 |
| botItagIssued | 80 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.156 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 702.0 | 726.779 | 1201.2 | 1686.0 | 4064.0 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 11.125 | 31.6 | 63.6 | 226.8 |
| s2_coc_fwd_ns | 1723594 | 0.0 | 3.6 | 11.438 | 17.2 | 245.6 | 1866.4 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.45 | 21.943 | 40.58 | 47.53 | 56.06 |
| s5_ha_mem_ns | 1725639 | 9.45 | 598.81 | 616.556 | 1063.63 | 1409.46 | 2607.08 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.97 | 51.24 | 53.484 | 97.34 | 109.41 | 296.76 |
| s6a_bot_ret_ns | 1725639 | 6.14 | 45.43 | 47.719 | 91.58 | 103.67 | 289.96 |
| s6a_local_ns | 865160 | 6.14 | 27.86 | 28.004 | 48.94 | 60.07 | 289.96 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 26.13 | 24.361 | 39.48 | 50.04 | 232.97 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.6 | 33.45 | 32.184 | 55.19 | 57.97 | 96.57 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.12 | 10.996 | 12.23 | 13.9 | 17.24 |
| s6a_remote_ns | 860479 | 22.8 | 67.01 | 67.541 | 95.36 | 106.54 | 275.79 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.244 | 5.2 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.51 | 2.0 | 2.0 | 6.4 |
| s7_top_ret_ns | 1725639 | 2.0 | 7.2 | 7.335 | 11.2 | 12.8 | 109.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2298 | 339.61 | 167.99 | 28.41 | 54.25 |
| 4000 | 239447 | 323.76 | 208.42 | 47.55 | 91.86 |
| 6000 | 297078 | 608.27 | 505.57 | 47.97 | 91.97 |
| 8000 | 288439 | 693.75 | 591.33 | 47.73 | 91.54 |
| 10000 | 299719 | 745.83 | 637.5 | 47.68 | 91.52 |
| 12000 | 305187 | 914.87 | 801.06 | 47.74 | 91.43 |
| 14000 | 265855 | 1020.16 | 903.82 | 47.71 | 91.42 |
| 16000 | 27016 | 774.9 | 628.23 | 48.74 | 92.92 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 48 | 9178 | 65.51 | 289.96 |
| 0 | 6 | 9468 | 47.43 | 275.79 |
| 0 | 72 | 9148 | 62.77 | 266.54 |
| 0 | 9 | 9184 | 48.61 | 258.17 |
| 0 | 11 | 9258 | 50.4 | 239.78 |
| 0 | 10 | 9088 | 49.06 | 226.35 |
| 0 | 30 | 9204 | 53.67 | 222.04 |
| 0 | 8 | 9180 | 44.91 | 221.93 |
| 0 | 7 | 9096 | 46.34 | 217.43 |
| 0 | 75 | 9176 | 49.06 | 192.19 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 8 | 50 | 23 | 861 | 184545 |
| 0 | 9 | 42 | 29 | 1090 | 183338 |
| 7 | 9 | 28 | 17 | 684 | 174571 |
| 7 | 8 | 18 | 26 | 743 | 177848 |
| 0 | 19 | 5 | 1 | 16 | 383827 |
| 0 | 17 | 3 | 2 | 23 | 423438 |
| 0 | 21 | 2 | 2 | 13 | 424182 |
| 7 | 19 | 2 | 2 | 16 | 424030 |
| 7 | 23 | 2 | 2 | 15 | 424804 |
```

### === REPORT_d07.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 13551.6 ns vs ESL 14224.4 ns (exit cycle 35561 @ 2.5 GHz, diff 4.73%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=354/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 388/1117927/22106/22098 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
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
| simulatedNs | 13551.6 |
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
| cocAvgReadResidencyNs | 343.929 |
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
| haWritesIn | 1117927 |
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
| haHbmRowHit | 164686 |
| haHbmRowMiss | 12196 |
| haHbmRowConflict | 0 |
| haHbmAct | 12204 |
| haHbmPre | 13 |
| haHbmRd | 116 |
| haHbmWr | 176766 |
| haHbmRef | 60579 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 135.933 |
| haHbmAvgWriteLatencyNs | 44.563 |
| haHbmDataCycles | 176882 |
| haHbmActiveCycles | 974327 |
| haHbmEfficiency | 0.1815 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 146 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 6362 |
| haHbmTdmWakeStallCycles | 504108 |
| haHbmReadLatencyCount | 44 |
| haHbmMaxReadLatencyNs | 260.894 |
| haRxFull | 3779 |
| haPqFull | 0 |
| haLockFull | 78801 |
| haMergeFull | 722806 |
| haLockConflicts | 1331 |
| haPqPeak | 58 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 186.115 |
| haAvgWriteLatencyNs | 319.135 |
| dio3dTransactions | 2214668 |
| dio3dFlitsIn_REQ | 369129 |
| dio3dFlitsIn_SNP | 369105 |
| dio3dFlitsIn_DAT | 2950218 |
| dio3dCbusyMarks | 3310204 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771279 |
| sllcFlitsIn_REQ | 190017 |
| sllcFlitsIn_SNP | 190064 |
| sllcFlitsIn_RSP | 380081 |
| sllcFlitsIn_DAT | 44375 |
| sllcPldUtil | 0.0575 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.0 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 19.039 |
| maxSllcTransitCycles_DAT | 22 |
| ringHops | 0 |
| topFlitInjections | 4433643 |
| topFlitEjections | 4433648 |
| topEjectFailures | 5844 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 10 |
| topHighwayValidUtilAvg | 0.1142 |
| die0_EjectFailures | 3076 |
| die7_EjectFailures | 2901 |
| botEjectFailures | 5977 |
| botDetourFlits | 64144 |
| botL1SwapEntries | 62 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1242 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 16.932 | 22.8 | 46.0 | 1226.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739940 | 0.0 | 2.0 | 2.609 | 2.4 | 5.2 | 908.0 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.809 | 40.48 | 47.4 | 51.63 |
| s5_ha_mem_ns | 741244 | 9.45 | 330.27 | 342.673 | 627.17 | 798.98 | 1626.3 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.97 | 34.46 | 35.901 | 61.34 | 85.21 | 102.0 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.4 | 23.225 | 42.97 | 49.3 | 95.2 |
| s6a_local_ns | 740949 | 6.12 | 23.39 | 23.212 | 42.96 | 49.3 | 54.75 |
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
| 8000 | 180003 | 14.81 | 399.76 | 23.21 | 42.96 |
| 10000 | 180000 | 14.79 | 522.89 | 23.21 | 42.95 |
| 12000 | 18559 | 14.81 | 576.31 | 23.2 | 42.98 |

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
| 7 | 23 | 261 | 0 | 0 | 233734 |
| 7 | 19 | 226 | 0 | 0 | 230311 |
| 0 | 13 | 225 | 0 | 0 | 231465 |
| 7 | 20 | 218 | 1 | 9 | 221593 |
| 0 | 25 | 216 | 0 | 0 | 234143 |
| 0 | 21 | 215 | 0 | 0 | 234276 |
| 0 | 17 | 205 | 0 | 0 | 233427 |
| 0 | 18 | 205 | 0 | 0 | 218732 |
| 7 | 21 | 204 | 2 | 16 | 222458 |
| 0 | 23 | 199 | 0 | 0 | 222689 |
```

### === REPORT_af01.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 17607.408 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 4.8%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423787/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635504/642658/58912/13100 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 849/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/13100 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 335.823 / 1319.6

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
| simulatedNs | 17607.408 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423787 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 621.642 |
| cocAvgWriteResidencyNs | 2.414 |
| cocCoalesceSucc | 3074 |
| cocCoalesceFail | 1036 |
| cocSchdBufFull | 32059 |
| cocLockTableFull | 134262 |
| cocTxReqBufFull | 65476 |
| cocIoStallCycles | 79037 |
| cocRateLimitStallCycles | 153955 |
| cocBypassLockFull | 50855 |
| cocBypassSchdFull | 3762 |
| cocReschedules | 84443 |
| haReadsIn | 635504 |
| haWritesIn | 642658 |
| haTagHit | 849 |
| haTagMiss | 1058735 |
| haEvictions | 58912 |
| haDirtyWritebacks | 13100 |
| haL2bRdBytes | 3380160 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3348224 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 13100 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3348224 |
| haHbmRowHit | 3070328 |
| haHbmRowMiss | 418599 |
| haHbmRowConflict | 2729 |
| haHbmAct | 426073 |
| haHbmPre | 11050 |
| haHbmRd | 3387024 |
| haHbmWr | 104632 |
| haHbmRef | 71094 |
| haHbmWrDrains | 35 |
| haHbmAvgReadLatencyNs | 160.906 |
| haHbmAvgWriteLatencyNs | 32.159 |
| haHbmDataCycles | 3491656 |
| haHbmActiveCycles | 5956190 |
| haHbmEfficiency | 0.5862 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 208 |
| haHbmAxiStallCycles | 772684 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 3882 |
| haHbmTdmWakeStallCycles | 312349 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 608.072 |
| haRxFull | 148746 |
| haPqFull | 116 |
| haLockFull | 1190162 |
| haMergeFull | 264640 |
| haLockConflicts | 1684 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 14 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 359.16 |
| haAvgWriteLatencyNs | 643.377 |
| dio3dTransactions | 2331884 |
| dio3dFlitsIn_REQ | 423960 |
| dio3dFlitsIn_SNP | 423907 |
| dio3dFlitsIn_DAT | 3388171 |
| dio3dCbusyMarks | 2728700 |
| dio3dTxBlockedCycles | 202603 |
| averageDio3dTransitCycles_DAT | 11.441 |
| maxDio3dTransitCycles_DAT | 4105 |
| sllcTransactions | 1078829 |
| sllcFlitsIn_REQ | 215180 |
| sllcFlitsIn_SNP | 215115 |
| sllcFlitsIn_RSP | 430295 |
| sllcFlitsIn_DAT | 872825 |
| sllcPldUtil | 0.2793 |
| sllcTxBlockedCycles | 20896 |
| averageSllcTransitCycles_REQ | 19.0 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 21.093 |
| maxSllcTransitCycles_DAT | 5377 |
| ringHops | 0 |
| topFlitInjections | 4667546 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3232 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 11 |
| topEtagHits | 57 |
| topHighwayValidUtilAvg | 0.0923 |
| die0_EjectFailures | 294814 |
| die7_EjectFailures | 45993 |
| botEjectFailures | 340807 |
| botDetourFlits | 107764 |
| botL1SwapEntries | 8648 |
| botL2SwapEntries | 673 |
| botItagIssued | 2690 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1228 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 154.0 | 335.823 | 1319.6 | 3163.2 | 6255.6 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.705 | 48.4 | 85.2 | 227.2 |
| s2_coc_fwd_ns | 849597 | 0.0 | 3.6 | 9.389 | 46.4 | 162.8 | 1085.6 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.812 | 40.48 | 47.41 | 55.73 |
| s5_ha_mem_ns | 850941 | 9.45 | 230.19 | 596.055 | 2624.88 | 3959.83 | 5763.49 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.97 | 70.48 | 154.444 | 669.48 | 1524.62 | 5947.03 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.45 | 85.494 | 330.63 | 1159.35 | 5939.03 |
| s6a_local_ns | 638943 | 6.12 | 25.26 | 52.539 | 99.72 | 828.27 | 4333.65 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 31.69 | 111.34 | 575.46 | 1412.8 | 4522.5 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.6 | 38.76 | 61.716 | 150.77 | 608.85 | 4151.46 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 11.762 | 12.79 | 15.02 | 2989.61 |
| s6a_remote_ns | 211998 | 26.14 | 84.89 | 184.817 | 759.16 | 1586.96 | 5939.03 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.149 | 5.2 | 6.8 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.786 | 3.6 | 4.0 | 8.4 |
| s7_top_ret_ns | 850941 | 2.0 | 8.0 | 8.077 | 14.0 | 19.2 | 98.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2280 | 349.64 | 164.84 | 28.89 | 54.67 |
| 4000 | 168860 | 481.95 | 307.57 | 97.08 | 270.56 |
| 6000 | 201990 | 251.82 | 449.25 | 126.87 | 665.76 |
| 8000 | 150410 | 404.26 | 901.72 | 78.21 | 271.62 |
| 10000 | 193218 | 422.72 | 739.91 | 76.12 | 280.86 |
| 12000 | 129972 | 77.21 | 652.2 | 31.49 | 62.54 |
| 14000 | 3611 | 14.1 | 189.04 | 23.47 | 43.07 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 150 | 2252 | 113.54 | 5939.03 |
| 7 | 165 | 2252 | 110.85 | 5133.21 |
| 7 | 151 | 2252 | 106.29 | 4825.22 |
| 0 | 48 | 2302 | 1498.79 | 4581.81 |
| 7 | 146 | 2252 | 114.05 | 4539.02 |
| 7 | 158 | 2252 | 102.67 | 4378.34 |
| 7 | 148 | 2252 | 130.64 | 4224.02 |
| 7 | 147 | 2252 | 102.44 | 4201.5 |
| 7 | 162 | 2252 | 95.17 | 4027.42 |
| 7 | 163 | 2252 | 100.34 | 4006.58 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 9 | 36156 | 736 | 100993 | 142341 |
| 0 | 10 | 34631 | 651 | 89938 | 135396 |
| 0 | 20 | 32086 | 210 | 63581 | 224380 |
| 0 | 19 | 27269 | 212 | 61942 | 262705 |
| 0 | 5 | 22610 | 569 | 69185 | 128273 |
| 0 | 6 | 22189 | 661 | 77586 | 127381 |
| 0 | 24 | 18858 | 153 | 42220 | 223983 |
| 0 | 15 | 16416 | 140 | 41584 | 263869 |
| 0 | 22 | 15959 | 211 | 52552 | 267643 |
| 0 | 13 | 15250 | 318 | 45755 | 283606 |
```

### === REPORT_af01_hbm_q512.md (key sections) ===

```markdown
## Cross-Simulator Counters

- Total simulated ns: Moon 17204.8 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 2.41%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423794/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635511/642599/58912/13004 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 857/1058734 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423417/13004 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 318.471 / 1291.6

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
| simulatedNs | 17204.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423794 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 587.025 |
| cocAvgWriteResidencyNs | 2.399 |
| cocCoalesceSucc | 3067 |
| cocCoalesceFail | 1035 |
| cocSchdBufFull | 30186 |
| cocLockTableFull | 135600 |
| cocTxReqBufFull | 65210 |
| cocIoStallCycles | 78763 |
| cocRateLimitStallCycles | 153515 |
| cocBypassLockFull | 50370 |
| cocBypassSchdFull | 3499 |
| cocReschedules | 86265 |
| haReadsIn | 635511 |
| haWritesIn | 642599 |
| haTagHit | 857 |
| haTagMiss | 1058734 |
| haEvictions | 58912 |
| haDirtyWritebacks | 13004 |
| haL2bRdBytes | 3356096 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384704 |
| haDmcWrBytes | 3323648 |
| haHbmRdReqs | 423417 |
| haHbmWrReqs | 13004 |
| haHbmRdBytes | 108384704 |
| haHbmWrBytes | 3323648 |
| haHbmRowHit | 3070948 |
| haHbmRowMiss | 416881 |
| haHbmRowConflict | 3057 |
| haHbmAct | 425080 |
| haHbmPre | 11940 |
| haHbmRd | 3387022 |
| haHbmWr | 103864 |
| haHbmRef | 70784 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 161.532 |
| haHbmAvgWriteLatencyNs | 32.484 |
| haHbmDataCycles | 3490886 |
| haHbmActiveCycles | 5893539 |
| haHbmEfficiency | 0.5923 |
| haHbmRdQueuePeak | 477 |
| haHbmWrQueuePeak | 272 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 3943 |
| haHbmTdmWakeStallCycles | 320305 |
| haHbmReadLatencyCount | 423417 |
| haHbmMaxReadLatencyNs | 619.915 |
| haRxFull | 143972 |
| haPqFull | 120 |
| haLockFull | 1133010 |
| haMergeFull | 274510 |
| haLockConflicts | 1804 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 35 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 332.327 |
| haAvgWriteLatencyNs | 611.918 |
| dio3dTransactions | 2331905 |
| dio3dFlitsIn_REQ | 423963 |
| dio3dFlitsIn_SNP | 423911 |
| dio3dFlitsIn_DAT | 3388178 |
| dio3dCbusyMarks | 2726412 |
| dio3dTxBlockedCycles | 221940 |
| averageDio3dTransitCycles_DAT | 11.541 |
| maxDio3dTransitCycles_DAT | 4611 |
| sllcTransactions | 1078652 |
| sllcFlitsIn_REQ | 215162 |
| sllcFlitsIn_SNP | 215074 |
| sllcFlitsIn_RSP | 430236 |
| sllcFlitsIn_DAT | 872589 |
| sllcPldUtil | 0.2858 |
| sllcTxBlockedCycles | 24649 |
| averageSllcTransitCycles_REQ | 19.0 |
| averageSllcTransitCycles_RSP | 19.0 |
| averageSllcTransitCycles_DAT | 21.42 |
| maxSllcTransitCycles_DAT | 3837 |
| ringHops | 0 |
| topFlitInjections | 4667548 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3295 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 10 |
| topEtagHits | 41 |
| topHighwayValidUtilAvg | 0.0945 |
| die0_EjectFailures | 328996 |
| die7_EjectFailures | 71997 |
| botEjectFailures | 400993 |
| botDetourFlits | 107546 |
| botL1SwapEntries | 9638 |
| botL2SwapEntries | 844 |
| botItagIssued | 2885 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.127 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 154.4 | 318.471 | 1291.6 | 2332.4 | 4886.8 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.705 | 48.4 | 85.2 | 274.0 |
| s2_coc_fwd_ns | 849599 | 0.0 | 3.6 | 9.376 | 45.6 | 163.2 | 1096.4 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.814 | 40.48 | 47.41 | 54.57 |
| s5_ha_mem_ns | 850941 | 9.45 | 232.41 | 550.769 | 2322.97 | 3189.21 | 4417.98 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.97 | 71.34 | 159.969 | 738.94 | 1579.14 | 4376.43 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.48 | 88.263 | 359.18 | 1208.22 | 4369.63 |
| s6a_local_ns | 638943 | 6.12 | 25.27 | 53.545 | 103.06 | 899.72 | 4369.63 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 31.69 | 115.916 | 636.07 | 1475.63 | 4205.58 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.6 | 39.18 | 65.076 | 169.62 | 689.2 | 3685.0 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 11.907 | 13.34 | 15.02 | 2133.37 |
| s6a_remote_ns | 211998 | 26.14 | 85.87 | 192.899 | 834.21 | 1664.14 | 4261.84 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.151 | 5.2 | 6.8 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.789 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 8.0 | 8.099 | 14.0 | 19.2 | 42.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2280 | 349.65 | 164.85 | 28.88 | 54.67 |
| 4000 | 168860 | 485.56 | 307.53 | 100.69 | 273.65 |
| 6000 | 201990 | 266.71 | 474.14 | 137.41 | 777.95 |
| 8000 | 150410 | 378.59 | 833.8 | 71.53 | 220.78 |
| 10000 | 193218 | 346.81 | 590.72 | 75.78 | 253.15 |
| 12000 | 129972 | 78.34 | 617.65 | 36.77 | 66.54 |
| 14000 | 3611 | 14.1 | 184.29 | 23.46 | 43.04 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 48 | 2302 | 1263.78 | 4369.63 |
| 7 | 148 | 2252 | 146.09 | 4104.22 |
| 7 | 146 | 2252 | 131.57 | 4033.47 |
| 0 | 72 | 2251 | 942.3 | 3689.27 |
| 7 | 143 | 2252 | 150.24 | 3655.27 |
| 7 | 162 | 2252 | 100.36 | 3524.61 |
| 7 | 159 | 2252 | 94.62 | 3347.16 |
| 7 | 142 | 2252 | 155.64 | 3280.12 |
| 7 | 160 | 2252 | 122.04 | 3219.92 |
| 7 | 161 | 2252 | 105.97 | 3208.88 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 9 | 41204 | 749 | 102165 | 142326 |
| 0 | 10 | 40303 | 606 | 102112 | 135094 |
| 0 | 20 | 29241 | 248 | 68897 | 224260 |
| 0 | 5 | 25129 | 567 | 71399 | 128383 |
| 0 | 6 | 24732 | 680 | 77678 | 126266 |
| 0 | 19 | 23759 | 265 | 68545 | 262453 |
| 0 | 24 | 19142 | 141 | 41394 | 223869 |
| 0 | 13 | 18530 | 284 | 49993 | 282059 |
| 0 | 15 | 17856 | 183 | 48167 | 263768 |
| 0 | 26 | 16857 | 174 | 46784 | 233836 |
```

## 6. 待带出文件清单

| 文件 | 字节数 |
| --- | ---: |
| SUMMARY_phase3.md | 1239 |
| ABLATION_r32.md | 5935 |
| REPORT_ll17.md | 17004 |
| DIFF_ll17.json | 41249 |
| REPORT_d07.md | 16851 |
| DIFF_d07.json | 40540 |
| REPORT_af01.md | 17164 |
| DIFF_af01.json | 41500 |
| REPORT_af01_hbm_q512.md | 17158 |
| DIFF_af01_hbm_q512.json | 41486 |
| **合计** | **240126** |

`sanitize_check.py` 校验结果：`[SAFE TO EXPORT] 10 file(s), total=240126 bytes (< 921600)`，无 `REMOVED_UNSAFE`。

## 观察（不改变本轮结论）

1. **af01 退化已消除。** 回退 Coc 下行 subChannel 后，af01 由 27140.8 降到 17607.408 ns（+4.80%），`haHbmEfficiency` 0.40→0.59，`haAvgReadLatencyNs` 2628→359，`haLockFull` 3.99M→1.19M。模式 3 的 SLLC 分段打包同时把 `sllcTxBlocked` 从 158811 压到 20896，`maxSllcTransitCycles_DAT` 由 27940 降到 5377。
2. **`af01:hbm_q512` 是纯 Moon 变体，现在是全轮最优。** 17204.8 ns（+2.41%），`haHbmAxiStallCycles` 772684→0。若下一轮需要 af01 收敛，可把 HBM 队列深度的这组覆盖值纳入默认值候选。
3. **两处仍偏高的计数，建议外部确认口径：** af01 的 `cocRateLimitStallCycles` 仍有 153955（R29/R30 均为 0），`haLockFull` 1.19M；ll17 的 `cocLockTableFull` 1.17M、`haPqFull` 1.11M，但 ll17 的 HBM 效率已达 0.892，属饱和型场面，不是异常。
4. **d07 只写、L2 写行比对差 5.0%（737451 vs 701159），`haHbmTdmWakeStallCycles` 504108**，是三个用例中唯一的写通道长尾点；不过总时长偏差只有 −4.73%，可以下一轮再看。
5. `CASE_STATUS` 显示三个基线均为 `moon_reuse=0`，即都按新 `SRC_HASH` 重跑了 Moon 侧；ESL 全部复用缓存，无重新出图。
6. 本轮按模板只跑 1 个变体，因此 `ABLATION_r32.md` 的 ll17 / d07 只有 baseline 行，af01 有 baseline + `hbm_q512` 两行，属预期。
