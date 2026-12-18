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

- Total simulated ns: Moon 17637.6 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 4.99%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423818/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635535/639356/12006/6437 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 880/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/6437 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 428.081 / 1730.4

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
| simulatedNs | 17637.6 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423818 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 805.303 |
| cocAvgWriteResidencyNs | 2.532 |
| cocCoalesceSucc | 3043 |
| cocCoalesceFail | 1149 |
| cocSchdBufFull | 51389 |
| cocLockTableFull | 205360 |
| cocTxReqBufFull | 54742 |
| cocIoStallCycles | 78282 |
| cocRateLimitStallCycles | 150150 |
| cocBypassLockFull | 79602 |
| cocBypassSchdFull | 7751 |
| cocReschedules | 126907 |
| haReadsIn | 635535 |
| haWritesIn | 639356 |
| haTagHit | 880 |
| haTagMiss | 1058735 |
| haEvictions | 12006 |
| haDirtyWritebacks | 6437 |
| haL2bRdBytes | 1680832 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 1646848 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 6437 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 1646848 |
| haHbmRowHit | 3021904 |
| haHbmRowMiss | 412457 |
| haHbmRowConflict | 4127 |
| haHbmAct | 421967 |
| haHbmPre | 12337 |
| haHbmRd | 3387024 |
| haHbmWr | 51464 |
| haHbmRef | 70792 |
| haHbmWrDrains | 58 |
| haHbmAvgReadLatencyNs | 150.94 |
| haHbmAvgWriteLatencyNs | 24.427 |
| haHbmDataCycles | 3438488 |
| haHbmActiveCycles | 5797836 |
| haHbmEfficiency | 0.5931 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 204 |
| haHbmAxiStallCycles | 450933 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 1783 |
| haHbmTdmWakeStallCycles | 142167 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 649.004 |
| haRxFull | 337057 |
| haPqFull | 295493 |
| haLockFull | 1332086 |
| haMergeFull | 368954 |
| haLockConflicts | 2350 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 28 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 424.504 |
| haAvgWriteLatencyNs | 961.787 |
| dio3dTransactions | 2331977 |
| dio3dFlitsIn_REQ | 423969 |
| dio3dFlitsIn_SNP | 423929 |
| dio3dFlitsIn_DAT | 3388203 |
| dio3dCbusyMarks | 2634287 |
| dio3dTxBlockedCycles | 318449 |
| averageDio3dTransitCycles_DAT | 11.91 |
| maxDio3dTransitCycles_DAT | 4247 |
| sllcTransactions | 1068923 |
| sllcFlitsIn_REQ | 213812 |
| sllcFlitsIn_SNP | 213181 |
| sllcFlitsIn_RSP | 426993 |
| sllcFlitsIn_DAT | 859643 |
| sllcPldUtil | 0.2749 |
| sllcTxBlockedCycles | 76210 |
| averageSllcTransitCycles_REQ | 19.116 |
| averageSllcTransitCycles_RSP | 19.076 |
| averageSllcTransitCycles_DAT | 27.678 |
| maxSllcTransitCycles_DAT | 13478 |
| ringHops | 0 |
| topFlitInjections | 4667533 |
| topFlitEjections | 4667562 |
| topEjectFailures | 3114 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 15 |
| topEtagHits | 75 |
| topHighwayValidUtilAvg | 0.0921 |
| die0_EjectFailures | 360534 |
| die7_EjectFailures | 325698 |
| botEjectFailures | 686232 |
| botDetourFlits | 106008 |
| botL1SwapEntries | 12753 |
| botL2SwapEntries | 1343 |
| botItagIssued | 4267 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1295 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 167.2 | 428.081 | 1730.4 | 2943.2 | 8944.8 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.968 | 49.2 | 90.4 | 238.0 |
| s2_coc_fwd_ns | 849671 | 0.0 | 3.6 | 9.411 | 44.4 | 164.8 | 2535.2 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.36 | 21.807 | 40.48 | 47.4 | 54.34 |
| s5_ha_mem_ns | 850941 | 9.45 | 520.97 | 851.304 | 2842.27 | 3831.39 | 5464.37 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 81.35 | 242.369 | 1108.25 | 1996.08 | 8363.38 |
| s6a_bot_ret_ns | 850941 | 6.12 | 32.09 | 129.706 | 684.83 | 1627.74 | 8356.98 |
| s6a_local_ns | 638943 | 6.12 | 25.73 | 69.529 | 277.7 | 1169.66 | 3768.4 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 40.59 | 202.678 | 979.11 | 1862.04 | 7929.67 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 40.86 | 93.053 | 360.54 | 1050.56 | 7880.58 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 15.343 | 16.68 | 58.94 | 7493.77 |
| s6a_remote_ns | 211998 | 26.14 | 107.13 | 311.074 | 1280.48 | 2201.45 | 8356.98 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.123 | 4.8 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.761 | 3.6 | 4.0 | 6.8 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.885 | 13.6 | 17.2 | 64.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.54 | 238.56 | 28.99 | 54.74 |
| 4000 | 168860 | 608.43 | 402.84 | 145.78 | 517.19 |
| 6000 | 201990 | 362.39 | 669.86 | 197.37 | 1121.13 |
| 8000 | 150410 | 478.56 | 1153.58 | 99.51 | 488.3 |
| 10000 | 193218 | 513.44 | 925.88 | 125.38 | 700.32 |
| 12000 | 129972 | 121.88 | 1269.12 | 50.23 | 84.55 |
| 14000 | 3611 | 14.1 | 839.91 | 23.68 | 43.13 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 149 | 2311 | 230.29 | 8356.98 |
| 7 | 143 | 2252 | 348.5 | 8300.76 |
| 7 | 153 | 2252 | 206.06 | 8297.85 |
| 7 | 145 | 2252 | 209.11 | 8281.82 |
| 7 | 159 | 2252 | 175.05 | 8250.82 |
| 7 | 164 | 2252 | 183.91 | 8187.27 |
| 7 | 158 | 2252 | 176.91 | 8181.62 |
| 7 | 146 | 2252 | 246.68 | 8176.07 |
| 7 | 144 | 2252 | 174.48 | 8160.5 |
| 7 | 148 | 2252 | 262.64 | 8159.98 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 10 | 44126 | 725 | 105639 | 135237 |
| 0 | 9 | 40248 | 810 | 110159 | 142209 |
| 7 | 19 | 36354 | 429 | 64661 | 278281 |
| 7 | 10 | 35888 | 659 | 88567 | 149324 |
| 7 | 9 | 34412 | 819 | 101556 | 138155 |
| 7 | 20 | 32444 | 453 | 62173 | 264399 |
| 0 | 20 | 31886 | 244 | 83783 | 223631 |
| 0 | 6 | 29419 | 791 | 97284 | 127233 |
| 0 | 5 | 28174 | 594 | 82769 | 128949 |
| 7 | 6 | 26490 | 639 | 69691 | 127667 |

