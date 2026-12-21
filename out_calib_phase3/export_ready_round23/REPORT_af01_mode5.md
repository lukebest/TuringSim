# SoC Paired Calibration Report: af01

## ESL Log Coverage

| Log Kind | Files |
| --- | ---: |
| coc | 96 |
| dio3d | 96 |
| hbmc | 376 |
| l2 | 190 |
| sllc | 56 |

## Cross-Simulator Counters

- Total simulated ns: Moon 17625.6 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 4.91%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423817/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635534/642961/59715/13498 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 879/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/13498 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 488.517 / 1978.8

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

## ESL Log Schemas (Sanitized)

### coc
- text: `================================================================================`
- text: `current time: <N>,`
- text: `==== PORT[<N>] ====`

### coc_tail
- text: `current time: <N>, ALL TASK`
- text: `==== PORT[<N>] ====`
- text: `tx req subchl_0 : <N>( <N>)|tx rsp subchl_0 : <N>( <N>)|tx rsp subchl_1 : <N>( <N>)|tx snp subchl_0 : <N>( <N>)|tx dat subchl_0 : <N>( <N>)|`
- text: `rx req subchl_0 : <N>( <N>)|rx rsp subchl_0 : <N>( <N>)|rx rsp subchl_1 : <N>( <N>)|rx snp subchl_0 : <N>( <N>)|rx dat subchl_0 : <N>( <N>)|`
- text: `rx 64B Rd req : <N>( <N>)|rx 128B Rd req : <N>( <N>)|rx 256B Rd req : <N>( <N>)|rx 512B Rd req : <N>( <N>)|`
- text: `rx 64B Wr req : <N>( <N>)|rx 128B Wr req : <N>( <N>)|rx 256B Wr req : <N>( <N>)|rx 512B Wr req : <N>( <N>)|`
- text: `port[<N>] interval rx Rd bw = <N> GB/s`
- text: `port[<N>] interval rx Wr bw = <N> GB/s`
- text: `port[<N>] interval bypass bw = <N> GB/s`
- text: `port[<N>] interval coalesce bw = <N> GB/s`
- text: `READ_SHARE : <N>( <N>)|READ_ONCE : <N>( <N>)|READ_NO_SNP : <N>( <N>)|READ_UNIQUE : <N>( <N>)|`
- text: `WRITE_UNIQUE_FULL : <N>( <N>)|WRITE_UNIQUE_PTL : <N>( <N>)|WRITE_NO_SNP_FULL : <N>( <N>)|WRITE_NO_SNP_PTL : <N>( <N>)|`
- text: `EVICT : <N>( <N>)|WRITE_BACK_FULL : <N>( <N>)|WRITE_BACK_PTL : <N>( <N>)|CLEAN_INVALID : <N>( <N>)|MAKE_INVALID : <N>( <N>)|`
- text: `RX RETRY_MANY : <N>( <N>)|RX RETRY_ACK : <N>( <N>)|RX PCRD_GRNT : <N>( <N>)|`
- text: `send req no credit: <N>( <N>)|send rsp no credit: <N>( <N>)|send snp no credit: <N>( <N>)|send dat no credit: <N>( <N>)|`

### dio3d
- text: `================================================================================`
- text: `current time: <N>`
- text: `port Id : <N> <N> <N>`

### dio3d_tail
- text: `================================================================================`
- text: `port Id : <N> <N> <N>`
- text: `[PORT[ <N>] REQ channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <N>( <`
- text: `[PORT[ <N>] RSP channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <N>( <`
- text: `rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <N>( <N>)|txBufTxFlitCnt: <N>(`
- text: `[PORT[ <N>] SNP channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <N>( <`
- text: `[PORT[ <N>] DAT channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <N>( <`

### hbmc
- text: `[<N> ns] [INFO ] ======================================== START ========================================`
- text: `-------------------- Base Message -----------------------------------------------------`
- text: `hbm3 12800Mbps, x32, DMC Data Width: <N>, CKR: <N>`

### hbmc_tail
- text: `Ptc_schedule period_bgbal : <N>`
- text: `-------------------- Row Conflict Precharge Count (Counter) ---------------------------`
- text: `Bank0 RowConfPre : <N> | Bank1 RowConfPre : <N> | Bank2 RowConfPre : <N> | Bank3 RowConfPre : <N> |`
- text: `Bank4 RowConfPre : <N> | Bank5 RowConfPre : <N> | Bank6 RowConfPre : <N> | Bank7 RowConfPre : <N> |`
- text: `Bank8 RowConfPre : <N> | Bank9 RowConfPre : <N> | Bank10 RowConfPre : <N> | Bank11 RowConfPre : <N> |`
- text: `Bank12 RowConfPre : <N> | Bank13 RowConfPre : <N> | Bank14 RowConfPre : <N> | Bank15 RowConfPre : <N> |`
- text: `Bank16 RowConfPre : <N> | Bank17 RowConfPre : <N> | Bank18 RowConfPre : <N> | Bank19 RowConfPre : <N> |`
- text: `Bank20 RowConfPre : <N> | Bank21 RowConfPre : <N> | Bank22 RowConfPre : <N> | Bank23 RowConfPre : <N> |`
- text: `Bank24 RowConfPre : <N> | Bank25 RowConfPre : <N> | Bank26 RowConfPre : <N> | Bank27 RowConfPre : <N> |`
- text: `Bank28 RowConfPre : <N> | Bank29 RowConfPre : <N> | Bank30 RowConfPre : <N> | Bank31 RowConfPre : <N> |`
- text: `Bank32 RowConfPre : <N> | Bank33 RowConfPre : <N> | Bank34 RowConfPre : <N> | Bank35 RowConfPre : <N> |`
- text: `Bank36 RowConfPre : <N> | Bank37 RowConfPre : <N> | Bank38 RowConfPre : <N> | Bank39 RowConfPre : <N> |`
- text: `Bank40 RowConfPre : <N> | Bank41 RowConfPre : <N> | Bank42 RowConfPre : <N> | Bank43 RowConfPre : <N> |`
- text: `Bank44 RowConfPre : <N> | Bank45 RowConfPre : <N> | Bank46 RowConfPre : <N> | Bank47 RowConfPre : <N> |`
- text: `-------------------- Page Timeout Count (Counter) -------------------------------------`

### l2
- text: `[<N> ns] [INFO ]`
- text: `Current Time:<N>`
- text: `Total Rx ha snp cnt: <N>`

### l2_tail
- text: `Current Time:<N>`
- text: `Total Rx ha snp cnt: <N>`
- text: `Total Rx ha dat cnt: <N>`
- text: `Total Rx noc dat cnt: <N>`
- text: `Total Tx ha dat cnt: <N>`
- text: `Total Tx ha dat nocredit cnt: <N>`
- text: `Total Tx ha dat buf full cnt: <N>`
- text: `Total Tx ha dat(bypass) cnt: <N>`
- text: `Total Tx ha dat(bypass) nocredit cnt: <N>`
- text: `Total Tx ha dat(bypass) buf full cnt: <N>`
- text: `Total Tx noc dat cnt: <N>`
- text: `Total Tx noc dat nocredit cnt: <N>`
- text: `Total Tx noc dat buf full cnt: <N>`
- text: `Total Tx ha rdrsp cnt: <N>`
- text: `Total Tx ha rdrsp nocredit cnt: <N>`

### sllc
- text: `[<N> ns] [INFO ] [LP FSM init] core=<N> is_d2d=<N> lpModeEn=<N>`
- text: `[<N> ns] [INFO ] [LP FSM init] state_num=<N> util_method=<N> stat_window=<N>`
- text: `[<N> ns] [INFO ] [LP FSM init] laneNum=<N> (per-port FSM)`
- text: `[<N> ns] [INFO ] ------------------------------OutputPMU---------------------------`
- text: `[<N> ns] [INFO ] ---- Bandwidth & Cycle Rate & Buffer Rate---- Port <N>---- Port <N>----`
- text: `[<N> ns] [INFO ] [Port:<N>] Period IN REQ BW: <N> GBps REQ Flit: <N>`

### sllc_tail
- text: `[<N> ns] [INFO ] [LP FSM init] core=<N> is_d2d=<N> lpModeEn=<N>`
- text: `[<N> ns] [INFO ] [LP FSM init] state_num=<N> util_method=<N> stat_window=<N>`
- text: `[<N> ns] [INFO ] [LP FSM init] laneNum=<N> (per-port FSM)`
- text: `[<N> ns] [INFO ] [LP FSM init] port=<N> currState=S0 nextState=S0 inTransition=false`
- text: `[<N> ns] [INFO ] [LP FSM init] thres_up=[] thres_dn=[]`
- text: `[<N> ns] [INFO ] [LP FSM init] cycle_up=[] cycle_dn=[]`
- text: `[<N> ns] [INFO ] [LP FSM init] trans_time=[]`
- text: `[<N> ns] [INFO ] [LP FSM init] lane[<N>] enabled[port0]=<N> enabled[port1]=<N>`

# MoonSim Calibration Baseline: af01

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 17625.6 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423817 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 925.83 |
| cocAvgWriteResidencyNs | 2.53 |
| cocCoalesceSucc | 3044 |
| cocCoalesceFail | 1149 |
| cocSchdBufFull | 50616 |
| cocLockTableFull | 233229 |
| cocTxReqBufFull | 54713 |
| cocIoStallCycles | 77604 |
| cocRateLimitStallCycles | 150272 |
| cocBypassLockFull | 101565 |
| cocBypassSchdFull | 7489 |
| cocReschedules | 132813 |
| haReadsIn | 635534 |
| haWritesIn | 642961 |
| haTagHit | 879 |
| haTagMiss | 1058735 |
| haEvictions | 59715 |
| haDirtyWritebacks | 13498 |
| haL2bRdBytes | 3486208 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3452288 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 13498 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3452288 |
| haHbmRowHit | 3071846 |
| haHbmRowMiss | 421013 |
| haHbmRowConflict | 2049 |
| haHbmAct | 426834 |
| haHbmPre | 9938 |
| haHbmRd | 3387024 |
| haHbmWr | 107884 |
| haHbmRef | 72560 |
| haHbmWrDrains | 2 |
| haHbmAvgReadLatencyNs | 147.313 |
| haHbmAvgWriteLatencyNs | 32.726 |
| haHbmDataCycles | 3494908 |
| haHbmActiveCycles | 6130174 |
| haHbmEfficiency | 0.5701 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 197 |
| haHbmAxiStallCycles | 374872 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 4189 |
| haHbmTdmWakeStallCycles | 334578 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 649.004 |
| haRxFull | 461130 |
| haPqFull | 615181 |
| haLockFull | 1949190 |
| haMergeFull | 363250 |
| haLockConflicts | 2352 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 22 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 543.971 |
| haAvgWriteLatencyNs | 833.505 |
| dio3dTransactions | 2331974 |
| dio3dFlitsIn_REQ | 423969 |
| dio3dFlitsIn_SNP | 423928 |
| dio3dFlitsIn_DAT | 3388202 |
| dio3dCbusyMarks | 2684523 |
| dio3dTxBlockedCycles | 309509 |
| averageDio3dTransitCycles_DAT | 11.899 |
| maxDio3dTransitCycles_DAT | 3592 |
| sllcTransactions | 1079738 |
| sllcFlitsIn_REQ | 215306 |
| sllcFlitsIn_SNP | 215292 |
| sllcFlitsIn_RSP | 430598 |
| sllcFlitsIn_DAT | 874049 |
| sllcPldUtil | 0.2794 |
| sllcTxBlockedCycles | 32971 |
| averageSllcTransitCycles_REQ | 19.122 |
| averageSllcTransitCycles_RSP | 19.085 |
| averageSllcTransitCycles_DAT | 24.52 |
| maxSllcTransitCycles_DAT | 3374 |
| ringHops | 0 |
| topFlitInjections | 4667534 |
| topFlitEjections | 4667562 |
| topEjectFailures | 2931 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 16 |
| topEtagHits | 52 |
| topHighwayValidUtilAvg | 0.0922 |
| die0_EjectFailures | 228176 |
| die7_EjectFailures | 323963 |
| botEjectFailures | 552139 |
| botDetourFlits | 107452 |
| botL1SwapEntries | 12150 |
| botL2SwapEntries | 944 |
| botItagIssued | 3564 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1276 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 172.8 | 488.517 | 1978.8 | 3175.6 | 6641.2 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.948 | 48.8 | 90.0 | 257.6 |
| s2_coc_fwd_ns | 849670 | 0.0 | 3.6 | 9.418 | 44.4 | 164.8 | 1600.4 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.808 | 40.48 | 47.41 | 55.76 |
| s5_ha_mem_ns | 850941 | 9.45 | 563.79 | 853.743 | 2547.04 | 3552.29 | 5300.35 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 76.29 | 182.994 | 820.06 | 1617.85 | 6398.04 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.83 | 99.908 | 445.5 | 1251.32 | 6391.24 |
| s6a_local_ns | 638943 | 6.12 | 25.41 | 53.461 | 132.44 | 869.04 | 3510.14 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 38.36 | 150.964 | 731.7 | 1474.51 | 3652.92 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 40.24 | 75.317 | 258.58 | 825.91 | 4156.12 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 13.615 | 16.68 | 33.36 | 1875.94 |
| s6a_remote_ns | 211998 | 26.14 | 99.76 | 239.897 | 966.41 | 1816.73 | 6391.24 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.133 | 4.8 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.772 | 3.6 | 4.0 | 6.8 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.88 | 13.6 | 17.2 | 64.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.54 | 238.56 | 28.99 | 54.74 |
| 4000 | 168860 | 598.64 | 401.97 | 136.85 | 499.04 |
| 6000 | 201990 | 390.55 | 719.16 | 142.5 | 824.1 |
| 8000 | 150410 | 656.32 | 1336.5 | 68.39 | 201.4 |
| 10000 | 193218 | 583.83 | 898.12 | 91.95 | 337.08 |
| 12000 | 129972 | 176.15 | 1036.7 | 37.73 | 71.18 |
| 14000 | 3611 | 14.1 | 928.34 | 23.55 | 43.1 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 50 | 2252 | 295.66 | 6391.24 |
| 0 | 49 | 2252 | 530.41 | 5830.4 |
| 0 | 48 | 2302 | 409.42 | 5425.52 |
| 0 | 51 | 2252 | 296.21 | 5130.4 |
| 0 | 55 | 2302 | 310.62 | 5006.94 |
| 0 | 52 | 2252 | 283.24 | 5006.84 |
| 0 | 54 | 2252 | 432.98 | 4946.38 |
| 0 | 42 | 2252 | 234.46 | 4876.16 |
| 0 | 57 | 2252 | 306.26 | 4799.1 |
| 0 | 56 | 2252 | 234.52 | 4120.74 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 10 | 40114 | 689 | 102556 | 149586 |
| 7 | 9 | 35399 | 965 | 108605 | 138737 |
| 0 | 10 | 30234 | 466 | 67915 | 134293 |
| 7 | 5 | 26970 | 616 | 68347 | 125366 |
| 7 | 20 | 26765 | 277 | 61064 | 266263 |
| 7 | 13 | 25956 | 300 | 62636 | 265956 |
| 7 | 19 | 24750 | 406 | 61993 | 280812 |
| 7 | 26 | 24000 | 168 | 59676 | 193985 |
| 0 | 9 | 23660 | 703 | 74156 | 142905 |
| 7 | 6 | 22742 | 732 | 77038 | 128084 |

