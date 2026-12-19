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

- Total simulated ns: Moon 60000.0 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 257.14%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423904/424076
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 423904/424076/3462/371 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 846/491494 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 286317/371 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1745.201 / 9917.6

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
| simulatedNs | 60000.0 |
| drained | 0 |
| inFlightAtEnd | 12029 |
| leakedFlits | 12949 |
| stimInjected | 850941 |
| stimResponses | 703804 |
| cocReadsIn | 426861 |
| cocReadsOut | 423904 |
| cocWritesIn | 424080 |
| cocWritesOut | 424076 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 4331.233 |
| cocAvgWriteResidencyNs | 2.554 |
| cocCoalesceSucc | 2955 |
| cocCoalesceFail | 1107 |
| cocSchdBufFull | 66398 |
| cocLockTableFull | 456413 |
| cocTxReqBufFull | 48156 |
| cocIoStallCycles | 73790 |
| cocRateLimitStallCycles | 147355 |
| cocBypassLockFull | 289386 |
| cocBypassSchdFull | 13058 |
| cocReschedules | 168128 |
| haReadsIn | 423904 |
| haWritesIn | 424076 |
| haTagHit | 846 |
| haTagMiss | 491494 |
| haEvictions | 3462 |
| haDirtyWritebacks | 371 |
| haL2bRdBytes | 139584 |
| haL2bWrBytes | 125797568 |
| haDmcRdBytes | 73288320 |
| haDmcWrBytes | 94976 |
| haHbmRdReqs | 286317 |
| haHbmWrReqs | 371 |
| haHbmRdBytes | 73288320 |
| haHbmWrBytes | 94976 |
| haHbmRowHit | 2016200 |
| haHbmRowMiss | 276300 |
| haHbmRowConflict | 728 |
| haHbmAct | 278871 |
| haHbmPre | 5567 |
| haHbmRd | 2290260 |
| haHbmWr | 2968 |
| haHbmRef | 121322 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 161.662 |
| haHbmAvgWriteLatencyNs | 21.891 |
| haHbmDataCycles | 2293228 |
| haHbmActiveCycles | 6403420 |
| haHbmEfficiency | 0.3581 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 90 |
| haHbmAxiStallCycles | 404910 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 10724 |
| haHbmTdmWakeStallCycles | 895257 |
| haHbmReadLatencyCount | 286317 |
| haHbmMaxReadLatencyNs | 670.753 |
| haRxFull | 635326 |
| haPqFull | 1631703 |
| haLockFull | 2617291 |
| haMergeFull | 213373 |
| haLockConflicts | 3996 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 1 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 3463.268 |
| haAvgWriteLatencyNs | 5746.549 |
| dio3dTransactions | 1666061 |
| dio3dFlitsIn_REQ | 424004 |
| dio3dFlitsIn_SNP | 423976 |
| dio3dFlitsIn_DAT | 2016041 |
| dio3dCbusyMarks | 1290429 |
| dio3dTxBlockedCycles | 4689415 |
| averageDio3dTransitCycles_DAT | 31.771 |
| maxDio3dTransitCycles_DAT | 70818 |
| sllcTransactions | 1219365 |
| sllcFlitsIn_REQ | 211944 |
| sllcFlitsIn_SNP | 212061 |
| sllcFlitsIn_RSP | 392471 |
| sllcFlitsIn_DAT | 1609746 |
| sllcPldUtil | 0.1418 |
| sllcTxBlockedCycles | 1117101 |
| averageSllcTransitCycles_REQ | 19.209 |
| averageSllcTransitCycles_RSP | 19.089 |
| averageSllcTransitCycles_DAT | 38.079 |
| maxSllcTransitCycles_DAT | 12753 |
| ringHops | 0 |
| topFlitInjections | 4079064 |
| topFlitEjections | 4079103 |
| topEjectFailures | 3847 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 20 |
| topEtagHits | 115 |
| topHighwayValidUtilAvg | 0.0237 |
| die0_EjectFailures | 8187481 |
| die7_EjectFailures | 6191117 |
| botEjectFailures | 14378598 |
| botDetourFlits | 110401 |
| botL1SwapEntries | 46757 |
| botL2SwapEntries | 337632 |
| botItagIssued | 18008 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1062 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 703804 | 6.0 | 28.0 | 1745.201 | 9917.6 | 15361.6 | 52382.0 |
| s1_top_fwd_ns | 703804 | 2.0 | 8.8 | 15.016 | 50.4 | 95.2 | 279.2 |
| s2_coc_fwd_ns | 702564 | 0.0 | 2.0 | 10.566 | 57.2 | 177.2 | 4466.8 |
| s3_3dio_fwd_ns | 703804 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 703804 | 4.45 | 58.15 | 52.046 | 91.74 | 103.95 | 140.77 |
| s5_ha_mem_ns | 304948 | 17.79 | 1133.13 | 4038.557 | 14926.93 | 17868.73 | 53504.43 |
| s6_bot_3dio_coc_ret_ns | 279728 | 10.99 | 166.15 | 973.087 | 5282.59 | 10757.34 | 36213.82 |
| s6a_bot_ret_ns | 304947 | 6.12 | 128.02 | 888.337 | 4946.74 | 10426.13 | 36207.42 |
| s6a_local_ns | 102729 | 6.12 | 30.6 | 373.443 | 1917.99 | 8338.03 | 36207.42 |
| s6a_rem_ha_to_sllc_ns | 202218 | 5.0 | 144.56 | 965.059 | 5498.28 | 10900.38 | 21317.04 |
| s6a_rem_sllc_to_3dio_ns | 202218 | 5.57 | 50.42 | 165.097 | 587.29 | 1815.6 | 13003.49 |
| s6a_rem_sllc_transit_ns | 202218 | 10.56 | 13.9 | 19.753 | 38.37 | 105.64 | 7090.67 |
| s6a_remote_ns | 202218 | 23.94 | 260.38 | 1149.909 | 6045.72 | 11228.05 | 24249.77 |
| s6b_3dio_ret_ns | 517003 | 4.0 | 4.0 | 4.052 | 4.4 | 5.2 | 7.2 |
| s6c_coc_ret_ns | 279728 | 0.8 | 2.4 | 2.628 | 3.2 | 4.0 | 7.6 |
| s7_top_ret_ns | 703804 | 2.0 | 7.2 | 7.19 | 11.6 | 14.0 | 50.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 332.43 | 214.31 | 48.73 | 90.12 |
| 2000 | 2280 | 1174.3 | 812.14 | 57.54 | 87.51 |
| 4000 | 157160 | 1946.66 | 1816.87 | 681.78 | 3729.47 |
| 6000 | 169630 | 1761.82 | 6033.22 | 1348.77 | 8289.2 |
| 8000 | 114620 | 2175.62 | 5888.63 | 1118.04 | 5896.66 |
| 10000 | 136180 | 2360.77 | 5922.21 | 778.57 | 3801.54 |
| 12000 | 119723 | 415.11 | 5938.71 | 394.8 | 1873.0 |
| 14000 | 3611 | 14.1 | 0.0 | 0.0 | 0.0 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 78 | 1747 | 1397.41 | 36207.42 |
| 7 | 138 | 1251 | 5507.52 | 24249.77 |
| 7 | 131 | 945 | 6238.41 | 23691.51 |
| 7 | 137 | 812 | 7146.06 | 23028.8 |
| 7 | 136 | 1104 | 4828.08 | 21967.92 |
| 7 | 130 | 453 | 3932.47 | 21103.36 |
| 7 | 132 | 1605 | 4517.3 | 20813.34 |
| 7 | 140 | 1643 | 1447.01 | 15843.03 |
| 7 | 139 | 1520 | 1922.17 | 15401.77 |
| 7 | 108 | 2132 | 876.79 | 15320.21 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 12 | 956889 | 5359 | 1182789 | 409042 |
| 0 | 11 | 926237 | 1761 | 1119318 | 164515 |
| 7 | 12 | 909513 | 4565 | 918452 | 390878 |
| 7 | 11 | 747469 | 1174 | 1077654 | 156230 |
| 7 | 18 | 732468 | 1407 | 570053 | 155774 |
| 0 | 18 | 715683 | 551 | 456713 | 195960 |
| 0 | 8 | 707651 | 913 | 1121863 | 148218 |
| 7 | 21 | 702087 | 753 | 537401 | 194856 |
| 7 | 8 | 589292 | 1024 | 815221 | 130761 |
| 0 | 23 | 588877 | 860 | 566342 | 228389 |

