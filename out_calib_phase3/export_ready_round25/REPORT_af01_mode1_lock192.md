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

- Total simulated ns: Moon 18272.4 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 8.76%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423803/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635520/641160/50598/10025 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 865/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/10025 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 527.12 / 2517.6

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
- text: `RANK0 bg11 read : <N> | write : <N> |`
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
| simulatedNs | 18272.4 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423803 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1002.313 |
| cocAvgWriteResidencyNs | 2.772 |
| cocCoalesceSucc | 3058 |
| cocCoalesceFail | 1154 |
| cocSchdBufFull | 50920 |
| cocLockTableFull | 160706 |
| cocTxReqBufFull | 55246 |
| cocIoStallCycles | 79093 |
| cocRateLimitStallCycles | 152033 |
| cocBypassLockFull | 124225 |
| cocBypassSchdFull | 2 |
| cocReschedules | 37635 |
| haReadsIn | 635520 |
| haWritesIn | 641160 |
| haTagHit | 865 |
| haTagMiss | 1058735 |
| haEvictions | 50598 |
| haDirtyWritebacks | 10025 |
| haL2bRdBytes | 2595840 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 2562816 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 10025 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 2562816 |
| haHbmRowHit | 3047818 |
| haHbmRowMiss | 417461 |
| haHbmRowConflict | 1833 |
| haHbmAct | 422830 |
| haHbmPre | 9618 |
| haHbmRd | 3387024 |
| haHbmWr | 80088 |
| haHbmRef | 75918 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 150.099 |
| haHbmAvgWriteLatencyNs | 35.653 |
| haHbmDataCycles | 3467112 |
| haHbmActiveCycles | 6276623 |
| haHbmEfficiency | 0.5524 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 181 |
| haHbmAxiStallCycles | 451396 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 4465 |
| haHbmTdmWakeStallCycles | 360461 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 600.497 |
| haRxFull | 426783 |
| haPqFull | 357616 |
| haLockFull | 1783252 |
| haMergeFull | 399538 |
| haLockConflicts | 2188 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 15 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 547.518 |
| haAvgWriteLatencyNs | 1235.355 |
| dio3dTransactions | 2331932 |
| dio3dFlitsIn_REQ | 423958 |
| dio3dFlitsIn_SNP | 423925 |
| dio3dFlitsIn_DAT | 3388188 |
| dio3dCbusyMarks | 2626876 |
| dio3dTxBlockedCycles | 410637 |
| averageDio3dTransitCycles_DAT | 12.318 |
| maxDio3dTransitCycles_DAT | 2404 |
| sllcTransactions | 1074335 |
| sllcFlitsIn_REQ | 214582 |
| sllcFlitsIn_SNP | 214215 |
| sllcFlitsIn_RSP | 428797 |
| sllcFlitsIn_DAT | 866847 |
| sllcPldUtil | 0.2674 |
| sllcTxBlockedCycles | 58730 |
| averageSllcTransitCycles_REQ | 19.103 |
| averageSllcTransitCycles_RSP | 19.067 |
| averageSllcTransitCycles_DAT | 26.2 |
| maxSllcTransitCycles_DAT | 7481 |
| ringHops | 0 |
| topFlitInjections | 4667519 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3386 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 23 |
| topEtagHits | 59 |
| topHighwayValidUtilAvg | 0.0889 |
| die0_EjectFailures | 332094 |
| die7_EjectFailures | 457820 |
| botEjectFailures | 789914 |
| botDetourFlits | 106687 |
| botL1SwapEntries | 15193 |
| botL2SwapEntries | 1341 |
| botItagIssued | 4909 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1281 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 171.6 | 527.12 | 2517.6 | 3810.0 | 8146.0 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 15.121 | 49.6 | 92.8 | 290.4 |
| s2_coc_fwd_ns | 849673 | 0.0 | 3.6 | 9.505 | 38.4 | 163.6 | 944.8 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.36 | 21.802 | 40.47 | 47.39 | 64.96 |
| s5_ha_mem_ns | 850941 | 9.45 | 714.46 | 1142.913 | 3662.93 | 4645.93 | 5860.24 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 81.08 | 255.692 | 1220.88 | 2371.6 | 7850.35 |
| s6a_bot_ret_ns | 850941 | 6.12 | 32.3 | 136.396 | 683.71 | 1893.39 | 7843.55 |
| s6a_local_ns | 638941 | 6.12 | 25.78 | 73.608 | 269.96 | 1335.02 | 5026.89 |
| s6a_rem_ha_to_sllc_ns | 212000 | 5.0 | 40.03 | 223.083 | 1148.7 | 2289.61 | 6454.04 |
| s6a_rem_sllc_to_3dio_ns | 212000 | 5.72 | 40.75 | 87.974 | 347.66 | 1002.56 | 5714.75 |
| s6a_rem_sllc_transit_ns | 212000 | 10.56 | 10.57 | 14.575 | 16.68 | 57.83 | 4159.44 |
| s6a_remote_ns | 212000 | 26.14 | 105.38 | 325.632 | 1435.83 | 2724.16 | 7843.55 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.12 | 4.8 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.757 | 3.6 | 4.0 | 7.2 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.823 | 13.2 | 16.8 | 57.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 467.08 | 238.67 | 29.39 | 54.74 |
| 4000 | 168860 | 598.97 | 400.53 | 137.02 | 496.7 |
| 6000 | 201990 | 384.79 | 740.14 | 220.59 | 1288.88 |
| 8000 | 150410 | 667.81 | 1653.91 | 141.22 | 775.82 |
| 10000 | 193218 | 722.99 | 1396.94 | 113.11 | 521.65 |
| 12000 | 129972 | 217.22 | 1772.29 | 39.26 | 71.4 |
| 14000 | 3611 | 14.1 | 1577.19 | 23.58 | 43.06 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 42 | 2252 | 446.51 | 7843.55 |
| 0 | 43 | 2252 | 439.0 | 7523.48 |
| 7 | 137 | 2252 | 1748.93 | 7197.49 |
| 0 | 45 | 2252 | 416.72 | 7163.03 |
| 0 | 24 | 2252 | 243.48 | 6628.08 |
| 0 | 25 | 2252 | 249.23 | 6327.61 |
| 0 | 31 | 2252 | 292.81 | 6227.98 |
| 0 | 33 | 2252 | 370.0 | 6122.5 |
| 0 | 32 | 2252 | 263.51 | 6061.88 |
| 0 | 26 | 2252 | 176.58 | 5924.79 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 18 | 76959 | 1007 | 89244 | 220472 |
| 7 | 14 | 49257 | 735 | 58172 | 222621 |
| 7 | 11 | 37621 | 643 | 86190 | 150521 |
| 0 | 11 | 36481 | 722 | 100601 | 137017 |
| 0 | 8 | 35113 | 755 | 98467 | 142757 |
| 0 | 21 | 32771 | 304 | 81652 | 285184 |
| 0 | 7 | 31514 | 848 | 94468 | 127520 |
| 7 | 8 | 29988 | 731 | 89118 | 141148 |
| 0 | 18 | 27299 | 420 | 62712 | 262663 |
| 7 | 7 | 24860 | 525 | 72622 | 127668 |

