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

- Total simulated ns: Moon 15033.2 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 10.52%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423817/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635534/642708/58912/13137 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 879/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/13137 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 266.903 / 908.4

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
| simulatedNs | 15033.2 |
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
| cocAvgReadResidencyNs | 483.286 |
| cocAvgWriteResidencyNs | 2.522 |
| cocCoalesceSucc | 3044 |
| cocCoalesceFail | 1149 |
| cocSchdBufFull | 52872 |
| cocLockTableFull | 166425 |
| cocTxReqBufFull | 54597 |
| cocIoStallCycles | 78450 |
| cocRateLimitStallCycles | 150023 |
| cocBypassLockFull | 46533 |
| cocBypassSchdFull | 7874 |
| cocReschedules | 121041 |
| haReadsIn | 635534 |
| haWritesIn | 642708 |
| haTagHit | 879 |
| haTagMiss | 1058735 |
| haEvictions | 58912 |
| haDirtyWritebacks | 13137 |
| haL2bRdBytes | 3391744 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3357824 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 13137 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3357824 |
| haHbmRowHit | 3069641 |
| haHbmRowMiss | 420346 |
| haHbmRowConflict | 1969 |
| haHbmAct | 426083 |
| haHbmPre | 9832 |
| haHbmRd | 3387024 |
| haHbmWr | 104932 |
| haHbmRef | 66490 |
| haHbmWrDrains | 51 |
| haHbmAvgReadLatencyNs | 147.534 |
| haHbmAvgWriteLatencyNs | 29.86 |
| haHbmDataCycles | 3491956 |
| haHbmActiveCycles | 5562687 |
| haHbmEfficiency | 0.6277 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 208 |
| haHbmAxiStallCycles | 365033 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 3204 |
| haHbmTdmWakeStallCycles | 254071 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 649.004 |
| haRxFull | 245139 |
| haPqFull | 276703 |
| haLockFull | 950831 |
| haMergeFull | 334326 |
| haLockConflicts | 2353 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 32 |
| haTxDatLimitStallCycles | 26 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 299.185 |
| haAvgWriteLatencyNs | 306.356 |
| dio3dTransactions | 2331974 |
| dio3dFlitsIn_REQ | 423969 |
| dio3dFlitsIn_SNP | 423928 |
| dio3dFlitsIn_DAT | 3388202 |
| dio3dCbusyMarks | 2660479 |
| dio3dTxBlockedCycles | 7231 |
| averageDio3dTransitCycles_DAT | 10.52 |
| maxDio3dTransitCycles_DAT | 749 |
| sllcTransactions | 1078979 |
| sllcFlitsIn_REQ | 215256 |
| sllcFlitsIn_SNP | 215089 |
| sllcFlitsIn_RSP | 430345 |
| sllcFlitsIn_DAT | 873027 |
| sllcPldUtil | 0.3272 |
| sllcTxBlockedCycles | 1715 |
| averageSllcTransitCycles_REQ | 19.149 |
| averageSllcTransitCycles_RSP | 19.106 |
| averageSllcTransitCycles_DAT | 23.385 |
| maxSllcTransitCycles_DAT | 754 |
| ringHops | 0 |
| topFlitInjections | 4667528 |
| topFlitEjections | 4667562 |
| topEjectFailures | 4896 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 21 |
| topEtagHits | 106 |
| topHighwayValidUtilAvg | 0.1082 |
| die0_EjectFailures | 58235 |
| die7_EjectFailures | 47652 |
| botEjectFailures | 105887 |
| botDetourFlits | 107340 |
| botL1SwapEntries | 5271 |
| botL2SwapEntries | 102 |
| botItagIssued | 934 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1371 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 165.2 | 266.903 | 908.4 | 1226.8 | 3232.4 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 15.004 | 49.2 | 90.8 | 262.0 |
| s2_coc_fwd_ns | 849670 | 0.0 | 3.6 | 9.392 | 44.4 | 164.8 | 1953.2 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.37 | 21.818 | 40.48 | 47.41 | 60.2 |
| s5_ha_mem_ns | 850941 | 9.45 | 236.3 | 338.669 | 928.52 | 1188.17 | 2567.61 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 64.59 | 104.603 | 338.0 | 739.01 | 2630.99 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.26 | 60.584 | 218.16 | 542.75 | 2624.59 |
| s6a_local_ns | 638943 | 6.12 | 25.21 | 32.345 | 53.68 | 230.95 | 1426.46 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 33.92 | 89.417 | 336.93 | 710.01 | 2543.7 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 38.08 | 43.334 | 72.88 | 190.32 | 1455.2 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 11.68 | 12.944 | 16.68 | 17.24 | 419.22 |
| s6a_remote_ns | 211998 | 26.14 | 89.64 | 145.696 | 421.73 | 845.25 | 2624.59 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.146 | 5.2 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.797 | 3.6 | 4.0 | 6.8 |
| s7_top_ret_ns | 850941 | 2.0 | 8.0 | 8.21 | 14.4 | 20.0 | 191.2 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.54 | 238.56 | 28.99 | 54.74 |
| 4000 | 168860 | 574.41 | 413.3 | 112.9 | 389.33 |
| 6000 | 201990 | 253.47 | 533.43 | 70.13 | 307.49 |
| 8000 | 150410 | 251.67 | 514.56 | 38.48 | 91.76 |
| 10000 | 193218 | 171.69 | 108.08 | 45.79 | 115.7 |
| 12000 | 129972 | 50.7 | 89.14 | 27.09 | 58.68 |
| 14000 | 3611 | 14.1 | 25.77 | 23.46 | 43.09 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 112 | 2252 | 146.67 | 2624.59 |
| 7 | 136 | 2252 | 209.71 | 2583.83 |
| 7 | 141 | 2252 | 118.28 | 2476.0 |
| 7 | 135 | 2322 | 122.03 | 2475.47 |
| 7 | 137 | 2252 | 248.74 | 2471.01 |
| 7 | 140 | 2322 | 112.24 | 2468.8 |
| 7 | 139 | 2252 | 129.74 | 2466.68 |
| 7 | 138 | 2252 | 125.07 | 2466.64 |
| 7 | 116 | 2422 | 106.47 | 2413.33 |
| 7 | 111 | 2252 | 114.95 | 2403.36 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 9 | 8223 | 296 | 26330 | 143607 |
| 0 | 8 | 5677 | 263 | 20263 | 145023 |
| 7 | 19 | 5631 | 307 | 11244 | 282769 |
| 7 | 14 | 5372 | 130 | 8708 | 223253 |
| 7 | 18 | 5358 | 109 | 10979 | 221158 |
| 0 | 20 | 5196 | 96 | 9188 | 223554 |
| 0 | 10 | 4881 | 166 | 20083 | 133614 |
| 7 | 9 | 4668 | 312 | 22487 | 140307 |
| 0 | 21 | 4614 | 188 | 7890 | 285175 |
| 7 | 22 | 4099 | 126 | 10405 | 223264 |

