Step 2 已结束：d07 完成 full-run + MoonSim + diff；ll17 ESL 成功但 MoonSim 超时；e06/g01/af01 在 ESL 阶段返回 rc=1。先核对各用例元信息再执行 Step 3。



## 1. 执行状态

- **Step 1：退出码 0**。脚本可执行、差分工具参数、config 键、CMake 配置、Release 编译、MoonSim simulator、ESL sim 可执行检查均 rc=0。
  - 用例发现：`ll17 found=yes`、`d07 found=yes`、`e06 found=yes`、`g01 found=yes`、`af01 found=yes`
  - `df` Avail：ESL 侧 **901G**，OUT_DIR 侧 **901G**
- **Step 2：循环脚本退出码 0**（单用例故障隔离生效，未使用 `set -e`）。逐用例结果：
  - `ll17`：ESL 全量成功（exit_cycle=49000，激励 1,725,641 行）；MoonSim 首次重放失败后按流程回退 `stimIncludeSys=off`，最终 `moon_rc=124`（1800s 超时），diff 跳过。
  - `d07`：ESL 全量成功（exit_cycle=35560）；MoonSim 重放成功；配对差分成功。
  - `e06`：ESL 未正常结束（模拟器 rc=139、okmsg=0），仅产出部分 CSV，`esl_rc=1`；moon/diff 跳过。
  - `g01`：ESL 未正常结束（模拟器 rc=134、okmsg=0），仅产出部分 CSV，`esl_rc=1`；moon/diff 跳过。
  - `af01`：ESL 未正常结束（模拟器 rc=134、okmsg=0），仅产出部分 CSV，`esl_rc=1`；moon/diff 跳过。
- **Step 3：退出码 0**。生成 `SUMMARY_phase3.md`（`Cases summarized: 1`）。
- **Step 4：退出码 0**。`sanitize_check.py` 全部通过，待带出文件共 3 个、总计 **55,269 bytes**（严格小于 900 KB）。

## 2. 逐用例 `CASE_STATUS` 清单

```text
CASE_STATUS case=ll17 reuse=0 stim_sys=off esl_rc=0 moon_rc=124 diff_rc=SKIP
CASE_STATUS case=d07 reuse=0 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=e06 reuse=0 esl_rc=1 moon_rc=SKIP diff_rc=SKIP
CASE_STATUS case=g01 reuse=0 esl_rc=1 moon_rc=SKIP diff_rc=SKIP
CASE_STATUS case=af01 reuse=0 esl_rc=1 moon_rc=SKIP diff_rc=SKIP
```

## 3. `SUMMARY_phase3.md` 完整内容

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 1

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 21857.2 (1) | 2048.726 / 7170.8 | 3364 / 737880 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| d07 | 581/1106844/0/0 | 737451.2 vs 700904.0 | 179.8 vs 162.2 | 41/0 vs 45/111230 | 1474930 vs 32820 | 45566/862806 |
```

## 4. 各用例关键摘要正文

```text
=== REPORT_d07.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 21857.2 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 53.66%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=547/737880
- Moon ring hops: 162797562 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 581/1106844/0/0 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 746/737715 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 41/0 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/737916 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2048.726 / 7170.8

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
| simulatedNs | 21857.2 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 741244 |
| stimResponses | 741244 |
| cocReadsIn | 3364 |
| cocReadsOut | 547 |
| cocWritesIn | 737880 |
| cocWritesOut | 737880 |
| cocReadBytesIn | 307456 |
| cocWriteBytesIn | 188782080 |
| cocAvgReadResidencyNs | 511.562 |
| cocAvgWriteResidencyNs | 10.902 |
| cocCoalesceSucc | 2817 |
| cocCoalesceFail | 1224 |
| cocSchdBufFull | 713019 |
| cocLockTableFull | 659337 |
| cocTxReqBufFull | 25076 |
| cocIoStallCycles | 509800 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 210012 |
| cocBypassSchdFull | 46527 |
| cocReschedules | 450549 |
| haReadsIn | 581 |
| haWritesIn | 1106844 |
| haTagHit | 746 |
| haTagMiss | 737715 |
| haEvictions | 0 |
| haDirtyWritebacks | 0 |
| haL2bRdBytes | 46016 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3392 |
| haDmcWrBytes | 0 |
| haHbmRdReqs | 41 |
| haHbmWrReqs | 0 |
| haHbmRdBytes | 3392 |
| haHbmWrBytes | 0 |
| haHbmRowHit | 91 |
| haHbmRowMiss | 15 |
| haHbmRowConflict | 0 |
| haHbmAct | 15 |
| haHbmPre | 0 |
| haHbmRd | 106 |
| haHbmWr | 0 |
| haHbmRef | 609 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 129.042 |
| haHbmAvgWriteLatencyNs | 0.0 |
| haRxFull | 4426205 |
| haPqFull | 52146 |
| haLockFull | 1263135 |
| haMergeFull | 675969 |
| haLockConflicts | 3045 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 309.896 |
| haAvgWriteLatencyNs | 735.218 |
| dio3dTransactions | 2215247 |
| dio3dFlitsIn_REQ | 369218 |
| dio3dFlitsIn_SNP | 369209 |
| dio3dFlitsIn_DAT | 2950492 |
| dio3dCbusyMarks | 2945112 |
| dio3dTxBlockedCycles | 862806 |
| averageDio3dTransitCycles_DAT | 11.44 |
| maxDio3dTransitCycles_DAT | 1365 |
| sllcTransactions | 1107028 |
| sllcFlitsIn_REQ | 184495 |
| sllcFlitsIn_SNP | 184503 |
| sllcFlitsIn_RSP | 369032 |
| sllcFlitsIn_DAT | 1474930 |
| sllcPldUtil | 0.356 |
| sllcTxBlockedCycles | 45566 |
| averageSllcTransitCycles_REQ | 19.272 |
| averageSllcTransitCycles_RSP | 19.066 |
| averageSllcTransitCycles_DAT | 21.555 |
| maxSllcTransitCycles_DAT | 197 |
| ringHops | 162797562 |
| topFlitInjections | 4429224 |
| topFlitEjections | 4433648 |
| topEjectFailures | 750566 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 2419 |
| topEtagHits | 2787 |
| topHighwayValidUtilAvg | 0.1181 |
| die0_EjectFailures | 880022 |
| die7_EjectFailures | 1184258 |
| botEjectFailures | 2064280 |
| botDetourFlits | 73902 |
| botL1SwapEntries | 25075 |
| botL2SwapEntries | 14031 |
| botItagIssued | 6320 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1508 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 1026.8 | 2048.726 | 7170.8 | 8482.0 | 10225.2 |
| s1_top_fwd_ns | 741244 | 2.0 | 993.6 | 2022.115 | 7133.2 | 8453.2 | 9930.4 |
| s2_coc_fwd_ns | 740032 | 0.0 | 3.6 | 22.771 | 13.2 | 650.0 | 6436.8 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 8.513 | 7.6 | 118.0 | 4195.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 113.71 | 388.507 | 1680.78 | 2671.3 | 11018.38 |
| s5_ha_mem_ns | 741244 | 9.45 | 101.19 | 240.091 | 792.86 | 1372.76 | 2952.91 |
| s6_bot_3dio_coc_ret_ns | 3364 | 11.02 | 34.14 | 36.299 | 62.43 | 89.27 | 217.77 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.56 | 23.56 | 43.07 | 50.06 | 212.57 |
| s6a_local_ns | 740983 | 6.12 | 23.56 | 23.548 | 43.06 | 49.88 | 179.39 |
| s6a_rem_ha_to_sllc_ns | 261 | 5.0 | 15.56 | 18.796 | 37.25 | 37.81 | 37.81 |
| s6a_rem_sllc_to_3dio_ns | 261 | 5.66 | 32.53 | 29.556 | 56.25 | 59.83 | 168.65 |
| s6a_rem_sllc_transit_ns | 261 | 10.56 | 10.57 | 10.818 | 11.68 | 15.57 | 15.57 |
| s6a_remote_ns | 261 | 31.78 | 51.4 | 59.17 | 98.01 | 112.1 | 212.57 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.024 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.4 | 2.654 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 8.4 | 13.436 | 45.2 | 95.6 | 164.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 318.68 | 245.05 | 29.35 | 53.08 |
| 2000 | 2401 | 515.26 | 274.2 | 30.17 | 55.86 |
| 4000 | 178865 | 18.69 | 195.38 | 23.54 | 43.06 |
| 6000 | 180817 | 1331.62 | 170.75 | 23.57 | 43.06 |
| 8000 | 180002 | 3556.95 | 249.33 | 23.53 | 43.06 |
| 10000 | 180000 | 3244.0 | 331.23 | 23.51 | 43.05 |
| 12000 | 18559 | 2633.59 | 368.58 | 23.5 | 43.06 |
```

## 5. 待带出文件清单

| 文件名 | 字节数 | `sanitize_check.py` 校验结果 |
| --- | ---: | --- |
| `DIFF_d07.json` | 37,425 | `[SAFE TO EXPORT]` |
| `REPORT_d07.md` | 17,095 | `[SAFE TO EXPORT]` |
| `SUMMARY_phase3.md` | 749 | `[SAFE TO EXPORT]` |

- 合计：**55,269 bytes < 921,600 bytes（900 KB）**，目录内共 3 个文件。
- `$EXPORT_DIR` 内无任何原始 CSV、`*_meta.txt` 或原始日志（已审计：0 个）。
- 本次未读取或引用内部 ESL 源码，未修改任何内部 ESL 源码或 MoonSim 源码。

