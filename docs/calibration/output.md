# Round 30 · Phase 3 Iter 23 执行汇报

## 1. 执行状态

| 步骤 | 内容 | 退出码 |
| --- | --- | --- |
| Step 1 | 代码检查、强制重编和 ESL 缓存检查 | 0（105 项检查全部 rc=0） |
| Step 2 | 三个用例的基线（ll17、d07、af01） | 0 |
| Step 3 | 生成 SUMMARY_phase3.md | 0（`[OK] summary written`） |
| Step 4 | `sllc_stream` 变体（两个，串行执行） | 0（2 条 ABL_STATUS 全部 moon_rc=0、diff_rc=0） |
| Step 5 | 生成 ABLATION_r30.md | 0（分号数 0，`n/a` 数 0） |
| Step 6 | 导出与 sanitize 门禁 | 0（`[SAFE TO EXPORT]`） |

- `SRC_HASH` 前 12 位：`1e22b996e2d4`（R29 为 `08184c75ddf4`，三个基线因哈希变化全部重跑，`moon_reuse=0`）。
- `df` Avail：691G。
- `CASES` 的 found：ll17=yes，d07=yes，af01=yes（ESL 缓存全部命中）。
- 本轮使用 R30 新默认（`txPldPackMode=1`，单 PHY 周期整包、DAT 成对优先 + 1 周期控制防饿死，不超过 1538 bit/cycle），保留 R29 的 512 set 目录、每 pipeline 独立池、proxy 脏回写直达 HBM、主流水不计 5+12、`dozeDirectBypass=false`；跑 3 个基线 + 2 个 `sllc_stream` 变体（`sllcPackMode=2`）。

## 2. CASE_STATUS / ABL_STATUS

```
CASE_STATUS case=ll17 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=48720 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=35561 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=42001 esl_rc=0 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=sllc_stream moon_rc=0 diff_rc=0 reused=0
ABL_STATUS case=af01 variant=sllc_stream moon_rc=0 diff_rc=0 reused=0
```

## 3. SUMMARY_phase3.md（Step 6 打印原文）

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 18050.0 (1) | 369.553 / 1550.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13554.4 (1) | 16.932 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 20993.2 (1) | 948.843 / 2005.2 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635510/642556/58912/12853 | 846925.2 vs 846926.0 | 12958.2 vs 9336.5 | 423418/12853 vs 423420/9157 | 872417 vs 865574 | 64969/284326 |
| d07 | 388/1117926/22106/22098 | 737451.2 vs 701159.1 | 22205.8 vs 15321.0 | 44/22098 vs 45/15890 | 44371 vs 32836 | 0/0 |
| ll17 | 2581044/1148/59264/108 | 860362.0 vs 860363.0 | 236.8 vs 318.0 | 1720359/108 vs 1720363/98 | 1720532 vs 1720712 | 0/0 |
```

## 4. ABLATION_r30.md（Step 6 打印原文）

```markdown
# Round 30 Phase 3 SLLC txPLD Packing Sweep (mode 1 default vs mode 2 stream)

Variant overrides: sllc_stream uses sllcPackMode=2 (continuous payload-unit stream across PHY cycles)

Baseline uses txPldPackMode=1 (whole-flit DAT-pair coalescing + 1-cycle control aging), keeping R29 HA/COC defaults unchanged.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 20993.2 | 19488.0 | 740.4/948.843/2005.2/12489.2 | 12.4/8938.8 | 596.04/618.709/1080.31/2646.01 | 262.87/709.14/9422.33 | 473.057 | 138.356 | 115.653 | 20.827 | 0.8871 | 6882034 | 7758243 |
| sllc_stream | 18680.0 | 19488.0 | 701.2/727.039/1200.0/4152.0 | 17.2/1874.0 | 597.7/616.848/1062.51/2560.93 | 47.629/91.47/309.71 | 471.745 | 112.452 | 115.714 | 20.0 | 0.8917 | 6882034 | 7718082 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 695 | 5202331 | 1679008 | 1683345 | 11585 | 80083 | 1720359 | 108 | 59264 | 108 | 256 | 16 | 20 | 614 | 48039 | 1479345 | 1107152 | 0 | 0 | 88 | 90 | 5 |
| sllc_stream | 704 | 5202086 | 1679244 | 1683571 | 11637 | 79218 | 1720359 | 108 | 59201 | 108 | 256 | 16 | 20 | 444 | 34645 | 1484191 | 1109086 | 0 | 0 | 88 | 90 | 5 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 536773 | 15808 | 0 | 0 | 0.4627 | 22.78 | 33 | 0 | 860620 | 930.753 | 284931 | 935849 | 545810 |
| sllc_stream | 1/0/0 | 107 | 80 | 0 | 0 | 0.52 | 19.43 | 28 | 0 | 860619 | 708.874 | 315276 | 1161083 | 162178 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18050.0 | 16800.4 | 154.8/369.553/1550.8/9854.8 | 46.4/1044.0 | 275.22/703.28/3178.09/5707.34 | 105.209/485.44/9389.76 | 377.966 | 784.15 | 160.649 | 32.643 | 0.5706 | 3489680 | 6116109 |
| sllc_stream | 17802.4 | 16800.4 | 154.0/379.299/1771.6/8586.0 | 46.0/1126.0 | 231.85/689.335/3098.03/5580.02 | 100.639/438.76/8172.41 | 397.094 | 734.179 | 160.657 | 31.512 | 0.5725 | 3491110 | 6098340 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2743 | 3068295 | 418642 | 426075 | 11080 | 73707 | 423418 | 12853 | 58912 | 12853 | 256 | 198 | 769902 | 4261 | 341929 | 151658 | 136 | 1335240 | 297942 | 88 | 192 | 62 |
| sllc_stream | 3187 | 3069397 | 418526 | 426805 | 11652 | 72789 | 423417 | 13032 | 58912 | 13032 | 256 | 209 | 772687 | 3919 | 313491 | 164967 | 127 | 1313353 | 263034 | 88 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 501662 | 10207 | 952 | 64969 | 0.2724 | 25.776 | 14182 | 284326 | 430193 | 688.947 | 91078 | 145610 | 34972 |
| sllc_stream | 1/0/0 | 446870 | 10255 | 976 | 40714 | 0.2762 | 22.446 | 13459 | 222710 | 430253 | 708.432 | 86596 | 145168 | 31756 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13554.4 | 14224.4 | 14.8/16.932/22.8/1226.0 | 2.4/908.0 | 330.27/342.71/628.28/1626.3 | 23.225/42.97/95.2 | 186.115 | 319.161 | 135.933 | 44.734 | 0.1821 | 176882 | 971501 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 164668 | 12214 | 12221 | 13 | 60583 | 44 | 22098 | 22106 | 22098 | 8 | 126 | 0 | 6347 | 502210 | 3760 | 0 | 79093 | 722806 | 58 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6002 | 66 | 0 | 0 | 0.0575 | 19.025 | 21 | 0 | 380080 | 343.929 | 1124 | 0 | 0 |
```

## 5. 各用例关键摘要（Step 6 打印原文）

### REPORT_ll17.md

```
## Cross-Simulator Counters

- Total simulated ns: Moon 20993.2 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 7.72%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1720852/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581044/1148/59264/108 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 973/2580791 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720359/108 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 948.843 / 2005.2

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
| simulatedNs | 20993.2 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725639 |
| stimResponses | 1725639 |
| cocReadsIn | 1724919 |
| cocReadsOut | 1720852 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587456 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 930.753 |
| cocAvgWriteResidencyNs | 5.267 |
| cocCoalesceSucc | 4067 |
| cocCoalesceFail | 43133 |
| cocSchdBufFull | 545810 |
| cocLockTableFull | 935849 |
| cocTxReqBufFull | 22936 |
| cocIoStallCycles | 279051 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 694051 |
| cocBypassSchdFull | 405130 |
| cocReschedules | 284931 |
| haReadsIn | 2581044 |
| haWritesIn | 1148 |
| haTagHit | 973 |
| haTagMiss | 2580791 |
| haEvictions | 59264 |
| haDirtyWritebacks | 108 |
| haL2bRdBytes | 60608 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204352 |
| haDmcWrBytes | 20736 |
| haHbmRdReqs | 1720359 |
| haHbmWrReqs | 108 |
| haHbmRdBytes | 220204352 |
| haHbmWrBytes | 20736 |
| haHbmRowHit | 5202331 |
| haHbmRowMiss | 1679008 |
| haHbmRowConflict | 695 |
| haHbmAct | 1683345 |
| haHbmPre | 11585 |
| haHbmRd | 6881386 |
| haHbmWr | 648 |
| haHbmRef | 80083 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 115.653 |
| haHbmAvgWriteLatencyNs | 20.827 |
| haHbmDataCycles | 6882034 |
| haHbmActiveCycles | 7758243 |
| haHbmEfficiency | 0.8871 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 16 |
| haHbmAxiStallCycles | 20 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 614 |
| haHbmTdmWakeStallCycles | 48039 |
| haHbmReadLatencyCount | 1720359 |
| haHbmMaxReadLatencyNs | 515.322 |
| haRxFull | 1479345 |
| haPqFull | 1107152 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 2497 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 473.057 |
| haAvgWriteLatencyNs | 138.356 |
| dio3dTransactions | 4304524 |
| dio3dFlitsIn_REQ | 860636 |
| dio3dFlitsIn_SNP | 860936 |
| dio3dFlitsIn_DAT | 3442036 |
| dio3dCbusyMarks | 2027661 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.675 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581484 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430313 |
| sllcFlitsIn_RSP | 860620 |
| sllcFlitsIn_DAT | 1720532 |
| sllcPldUtil | 0.4627 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.516 |
| averageSllcTransitCycles_RSP | 19.466 |
| averageSllcTransitCycles_DAT | 22.78 |
| maxSllcTransitCycles_DAT | 33 |
| ringHops | 0 |
| topFlitInjections | 5173756 |
| topFlitEjections | 5173758 |
| topEjectFailures | 2061 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 1 |
| topEtagHits | 69 |
| topHighwayValidUtilAvg | 0.0857 |
| die0_EjectFailures | 282397 |
| die7_EjectFailures | 254376 |
| botEjectFailures | 536773 |
| botDetourFlits | 213991 |
| botL1SwapEntries | 15808 |
| botL2SwapEntries | 0 |
| botItagIssued | 994 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1476 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 740.4 | 948.843 | 2005.2 | 6746.4 | 12489.2 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 11.218 | 32.0 | 64.4 | 276.4 |
| s2_coc_fwd_ns | 1723595 | 0.0 | 3.6 | 16.22 | 12.4 | 220.4 | 8938.8 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.45 | 21.943 | 40.57 | 47.53 | 57.18 |
| s5_ha_mem_ns | 1725639 | 9.45 | 596.04 | 618.709 | 1080.31 | 1423.92 | 2646.01 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.97 | 56.21 | 268.689 | 715.75 | 5931.31 | 9427.53 |
| s6a_bot_ret_ns | 1725639 | 6.14 | 50.37 | 262.87 | 709.14 | 5925.44 | 9422.33 |
| s6a_local_ns | 865160 | 6.14 | 29.19 | 222.902 | 494.09 | 5943.09 | 9081.95 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 30.58 | 258.356 | 756.72 | 5863.58 | 9369.15 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.6 | 33.48 | 32.068 | 55.05 | 57.38 | 106.58 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.12 | 12.632 | 16.12 | 16.68 | 17.8 |
| s6a_remote_ns | 860479 | 22.8 | 78.69 | 303.056 | 805.18 | 5906.14 | 9422.33 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.216 | 5.2 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.503 | 2.0 | 2.0 | 6.4 |
| s7_top_ret_ns | 1725639 | 2.0 | 7.2 | 7.259 | 11.2 | 12.4 | 87.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2298 | 339.61 | 167.99 | 28.41 | 54.25 |
| 4000 | 239447 | 330.88 | 208.52 | 54.5 | 121.84 |
| 6000 | 297078 | 704.38 | 505.7 | 142.22 | 306.66 |
| 8000 | 288439 | 1013.23 | 589.49 | 348.15 | 1237.8 |
| 10000 | 299719 | 1077.84 | 637.82 | 369.76 | 2077.37 |
| 12000 | 305187 | 1215.84 | 805.29 | 343.98 | 2855.06 |
| 14000 | 265855 | 1261.49 | 912.16 | 284.39 | 2191.35 |
| 16000 | 27016 | 970.31 | 649.49 | 237.14 | 1518.7 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 113 | 9218 | 4718.19 | 9422.33 |
| 7 | 137 | 9204 | 4389.85 | 9298.69 |
| 0 | 73 | 9168 | 4606.92 | 9259.08 |
| 0 | 49 | 9164 | 4254.51 | 9239.3 |
| 7 | 160 | 9092 | 3180.26 | 7443.79 |
| 7 | 155 | 9148 | 3621.24 | 7295.63 |
| 0 | 31 | 9112 | 3095.5 | 7147.06 |
| 7 | 106 | 9088 | 2361.91 | 6080.22 |
| 7 | 130 | 9068 | 2653.09 | 6053.32 |
| 0 | 24 | 9168 | 1406.67 | 4350.98 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 22 | 85234 | 2226 | 69776 | 301074 |
| 7 | 14 | 84843 | 2157 | 68483 | 302853 |
| 7 | 18 | 83893 | 2128 | 67861 | 301633 |
| 0 | 20 | 80310 | 2324 | 64527 | 301594 |
| 0 | 24 | 78821 | 2340 | 64812 | 303242 |
| 0 | 16 | 75117 | 2254 | 62166 | 301501 |
| 0 | 12 | 47886 | 2209 | 43257 | 293699 |
| 7 | 15 | 384 | 70 | 421 | 426126 |
| 0 | 25 | 232 | 50 | 291 | 427034 |
| 0 | 9 | 22 | 15 | 643 | 183406 |
```

### REPORT_d07.md

```
## Cross-Simulator Counters

- Total simulated ns: Moon 13554.4 ns vs ESL 14224.4 ns (exit cycle 35561 @ 2.5 GHz, diff 4.71%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=354/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 388/1117926/22106/22098 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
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
| simulatedNs | 13554.4 |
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
| haWritesIn | 1117926 |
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
| haHbmRowHit | 164668 |
| haHbmRowMiss | 12214 |
| haHbmRowConflict | 0 |
| haHbmAct | 12221 |
| haHbmPre | 13 |
| haHbmRd | 116 |
| haHbmWr | 176766 |
| haHbmRef | 60583 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 135.933 |
| haHbmAvgWriteLatencyNs | 44.734 |
| haHbmDataCycles | 176882 |
| haHbmActiveCycles | 971501 |
| haHbmEfficiency | 0.1821 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 126 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 6347 |
| haHbmTdmWakeStallCycles | 502210 |
| haHbmReadLatencyCount | 44 |
| haHbmMaxReadLatencyNs | 260.894 |
| haRxFull | 3760 |
| haPqFull | 0 |
| haLockFull | 79093 |
| haMergeFull | 722806 |
| haLockConflicts | 1331 |
| haPqPeak | 58 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 186.115 |
| haAvgWriteLatencyNs | 319.161 |
| dio3dTransactions | 2214668 |
| dio3dFlitsIn_REQ | 369129 |
| dio3dFlitsIn_SNP | 369105 |
| dio3dFlitsIn_DAT | 2950218 |
| dio3dCbusyMarks | 3309896 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771276 |
| sllcFlitsIn_REQ | 190016 |
| sllcFlitsIn_SNP | 190064 |
| sllcFlitsIn_RSP | 380080 |
| sllcFlitsIn_DAT | 44371 |
| sllcPldUtil | 0.0575 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.002 |
| averageSllcTransitCycles_RSP | 19.002 |
| averageSllcTransitCycles_DAT | 19.025 |
| maxSllcTransitCycles_DAT | 21 |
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
| die0_EjectFailures | 3061 |
| die7_EjectFailures | 2941 |
| botEjectFailures | 6002 |
| botDetourFlits | 64068 |
| botL1SwapEntries | 66 |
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
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.809 | 40.48 | 47.4 | 52.5 |
| s5_ha_mem_ns | 741244 | 9.45 | 330.27 | 342.71 | 628.28 | 800.64 | 1626.3 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.97 | 34.46 | 35.901 | 61.34 | 85.21 | 102.0 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.39 | 23.225 | 42.97 | 49.31 | 95.2 |
| s6a_local_ns | 740949 | 6.12 | 23.39 | 23.212 | 42.96 | 49.3 | 54.75 |
| s6a_rem_ha_to_sllc_ns | 295 | 5.0 | 15.57 | 18.233 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 295 | 5.6 | 21.5 | 26.965 | 52.39 | 55.06 | 55.06 |
| s6a_rem_sllc_transit_ns | 295 | 10.56 | 10.56 | 10.564 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 295 | 31.26 | 51.34 | 55.761 | 80.64 | 95.2 | 95.2 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.029 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.8 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2401 | 399.92 | 187.03 | 29.35 | 54.54 |
| 4000 | 178865 | 17.13 | 147.93 | 23.18 | 42.95 |
| 6000 | 180816 | 15.33 | 277.72 | 23.2 | 42.96 |
| 8000 | 180003 | 14.81 | 399.78 | 23.21 | 42.96 |
| 10000 | 180000 | 14.79 | 523.01 | 23.21 | 42.96 |
| 12000 | 18559 | 14.81 | 576.4 | 23.2 | 42.98 |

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
| 7 | 19 | 246 | 1 | 8 | 230316 |
| 7 | 23 | 242 | 0 | 0 | 233729 |
| 0 | 18 | 227 | 0 | 0 | 218733 |
| 0 | 17 | 224 | 0 | 0 | 233418 |
| 0 | 19 | 217 | 1 | 4 | 217794 |
| 7 | 20 | 213 | 3 | 42 | 221583 |
| 0 | 21 | 213 | 1 | 5 | 234270 |
| 0 | 27 | 212 | 0 | 0 | 191955 |
| 7 | 21 | 206 | 3 | 40 | 222462 |
| 0 | 23 | 200 | 0 | 0 | 222701 |
```

### REPORT_af01.md

```
## Cross-Simulator Counters

- Total simulated ns: Moon 18050.0 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 7.44%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423793/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635510/642556/58912/12853 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 855/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/12853 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 369.553 / 1550.8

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
| simulatedNs | 18050.0 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423793 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 688.947 |
| cocAvgWriteResidencyNs | 2.445 |
| cocCoalesceSucc | 3068 |
| cocCoalesceFail | 1035 |
| cocSchdBufFull | 34972 |
| cocLockTableFull | 145610 |
| cocTxReqBufFull | 63994 |
| cocIoStallCycles | 78685 |
| cocRateLimitStallCycles | 153946 |
| cocBypassLockFull | 55567 |
| cocBypassSchdFull | 4219 |
| cocReschedules | 91078 |
| haReadsIn | 635510 |
| haWritesIn | 642556 |
| haTagHit | 855 |
| haTagMiss | 1058735 |
| haEvictions | 58912 |
| haDirtyWritebacks | 12853 |
| haL2bRdBytes | 3317312 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3284992 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 12853 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3284992 |
| haHbmRowHit | 3068295 |
| haHbmRowMiss | 418642 |
| haHbmRowConflict | 2743 |
| haHbmAct | 426075 |
| haHbmPre | 11080 |
| haHbmRd | 3387024 |
| haHbmWr | 102656 |
| haHbmRef | 73707 |
| haHbmWrDrains | 12 |
| haHbmAvgReadLatencyNs | 160.649 |
| haHbmAvgWriteLatencyNs | 32.643 |
| haHbmDataCycles | 3489680 |
| haHbmActiveCycles | 6116109 |
| haHbmEfficiency | 0.5706 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 198 |
| haHbmAxiStallCycles | 769902 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 4261 |
| haHbmTdmWakeStallCycles | 341929 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 586.12 |
| haRxFull | 151658 |
| haPqFull | 136 |
| haLockFull | 1335240 |
| haMergeFull | 297942 |
| haLockConflicts | 1731 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 6 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 377.966 |
| haAvgWriteLatencyNs | 784.15 |
| dio3dTransactions | 2331902 |
| dio3dFlitsIn_REQ | 423966 |
| dio3dFlitsIn_SNP | 423907 |
| dio3dFlitsIn_DAT | 3388177 |
| dio3dCbusyMarks | 2693905 |
| dio3dTxBlockedCycles | 284326 |
| averageDio3dTransitCycles_DAT | 11.791 |
| maxDio3dTransitCycles_DAT | 4134 |
| sllcTransactions | 1078523 |
| sllcFlitsIn_REQ | 215139 |
| sllcFlitsIn_SNP | 215054 |
| sllcFlitsIn_RSP | 430193 |
| sllcFlitsIn_DAT | 872417 |
| sllcPldUtil | 0.2724 |
| sllcTxBlockedCycles | 64969 |
| averageSllcTransitCycles_REQ | 19.251 |
| averageSllcTransitCycles_RSP | 19.251 |
| averageSllcTransitCycles_DAT | 25.776 |
| maxSllcTransitCycles_DAT | 14182 |
| ringHops | 0 |
| topFlitInjections | 4667550 |
| topFlitEjections | 4667562 |
| topEjectFailures | 2935 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 9 |
| topEtagHits | 46 |
| topHighwayValidUtilAvg | 0.09 |
| die0_EjectFailures | 390895 |
| die7_EjectFailures | 110767 |
| botEjectFailures | 501662 |
| botDetourFlits | 107338 |
| botL1SwapEntries | 10207 |
| botL2SwapEntries | 952 |
| botItagIssued | 3362 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1231 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 154.8 | 369.553 | 1550.8 | 3322.8 | 9854.8 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.723 | 48.4 | 85.6 | 246.4 |
| s2_coc_fwd_ns | 849601 | 0.0 | 3.6 | 9.397 | 46.4 | 163.2 | 1044.0 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.809 | 40.47 | 47.4 | 54.08 |
| s5_ha_mem_ns | 850941 | 9.45 | 275.22 | 703.28 | 3178.09 | 4236.72 | 5707.34 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.97 | 74.85 | 193.727 | 918.55 | 1728.72 | 9396.56 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.53 | 105.209 | 485.44 | 1409.57 | 9389.76 |
| s6a_local_ns | 638943 | 6.12 | 25.31 | 57.723 | 141.52 | 996.18 | 5707.5 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 33.92 | 154.984 | 805.09 | 1604.06 | 8630.79 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.6 | 39.17 | 79.007 | 271.62 | 908.71 | 9280.22 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 14.335 | 15.57 | 70.05 | 7885.19 |
| s6a_remote_ns | 211998 | 26.14 | 95.2 | 248.327 | 1054.32 | 1880.07 | 9389.76 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.141 | 5.2 | 6.8 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.777 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 8.0 | 8.011 | 14.0 | 18.4 | 84.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2280 | 349.69 | 164.84 | 28.94 | 54.67 |
| 4000 | 168860 | 488.98 | 307.49 | 104.03 | 299.36 |
| 6000 | 201990 | 282.21 | 495.75 | 154.24 | 890.27 |
| 8000 | 150410 | 446.41 | 1068.06 | 103.99 | 523.26 |
| 10000 | 193218 | 488.81 | 871.16 | 101.45 | 481.3 |
| 12000 | 129972 | 94.68 | 891.07 | 41.51 | 67.33 |
| 14000 | 3611 | 14.1 | 311.48 | 23.47 | 43.07 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 153 | 2252 | 171.72 | 9389.76 |
| 7 | 145 | 2252 | 195.32 | 9368.2 |
| 7 | 144 | 2252 | 178.77 | 9364.39 |
| 7 | 142 | 2252 | 473.79 | 9352.8 |
| 7 | 149 | 2311 | 299.88 | 9324.21 |
| 7 | 146 | 2252 | 224.67 | 9293.8 |
| 7 | 151 | 2252 | 203.71 | 9281.33 |
| 7 | 150 | 2252 | 193.09 | 9263.88 |
| 7 | 152 | 2252 | 168.57 | 9174.81 |
| 7 | 159 | 2252 | 166.11 | 9097.99 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 10 | 52023 | 712 | 120131 | 135433 |
| 0 | 9 | 43054 | 876 | 112839 | 142419 |
| 0 | 20 | 36899 | 244 | 92702 | 224287 |
| 0 | 19 | 32541 | 252 | 91808 | 262383 |
| 0 | 6 | 30343 | 900 | 98331 | 127633 |
| 0 | 5 | 27987 | 687 | 83662 | 128989 |
| 0 | 24 | 24227 | 182 | 56971 | 222886 |
| 7 | 20 | 24115 | 409 | 31358 | 265054 |
| 0 | 15 | 20988 | 210 | 57082 | 263722 |
| 0 | 13 | 24268 | 380 | 59315 | 285846 |
```

## 6. 待带出文件清单与 sanitize 结果

| 文件 | 字节数 |
| --- | ---: |
| SUMMARY_phase3.md | 1235 |
| ABLATION_r30.md | 6367 |
| REPORT_ll17.md | 17205 |
| DIFF_ll17.json | 41677 |
| REPORT_d07.md | 16856 |
| DIFF_d07.json | 40545 |
| REPORT_af01.md | 17169 |
| DIFF_af01.json | 41612 |
| **合计** | **182666** |

```
[SAFE TO EXPORT] 8 file(s), total=182666 bytes (< 921600)
```

没有被 `REMOVED_UNSAFE` 剔除，总大小 182666 字节 < 900 KB。

注意：按本轮模板，导出目录只收了三个基线的 `REPORT_`/`DIFF_`，两个 `sllc_stream` 变体的报告（`ablate_ll17_sllc_stream/`、`ablate_af01_sllc_stream/`）没有进导出目录。变体数据只出现在第 4 节的 `ABLATION_r30.md` 表里。如果外部需要变体完整报告，需要在下轮指令里把变体报告加进 6-1 步的复制列表。

---

**本轮结论（对比 R29 基线）**

| 用例 | R29 | R30 基线（mode 1） | R30 `sllc_stream`（mode 2） |
| --- | --- | --- | --- |
| ll17 | 24170.4（+24.03%） | 20993.2（+7.72%） | **18680.0（+4.15%）** |
| d07 | 13525.2（−4.92%） | 13554.4（−4.71%） | 未跑 |
| af01 | 18300.7（+8.93%） | 18050.0（+7.44%） | 17802.4（+5.96%） |

- **mode 1 默认是净收益**：ll17 从 +24% 降到 +7.7%，sllcPldUtil 0.46、DAT 传输均值 22.8 周期、最大 33 周期，说明整包打包确实消除了碎片。af01 小幅改善 1.5 个百分点。
- **mode 2 流式在两个用例上都更好**：ll17 再降 2313 ns（+4.15%），af01 降 248 ns（+5.96%）。ll17 的 s6a Bot Mean 从 262.9 降到 47.6、底部环逐出失败从 536773 降到 107、sllcMaxDatCyc 从 33 降到 28，收益全部来自回程链路。af01 的 dio3dTxBlocked 从 284326 降到 222710。
- **代价**：mode 2 下 ll17 的 `cocLockTableFull` 从 935849 升到 1161083，COC 锁表压力上升；af01 的 HBM AxiStall 基本不变（769902 → 772687），说明 af01 的余量仍在 HBM/3DIO 侧而非 SLLC。
- **剩余瓶颈**：ll17 的 haPqFull 仍有 1.1M、s5 HA Mean ~600 ns；af01 的 haLockFull 1.3M、haMergeFull 0.3M、HBM AxiStall 770k 仍在。d07 几乎没有变化（合并缓冲满 722806 仍是主因），SLLC 打包对它不是瓶颈（sllcPldUtil 仅 0.0575）。
