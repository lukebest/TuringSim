# SoC Paired Calibration Report: ll17

## ESL Log Coverage

| Log Kind | Files |
| --- | ---: |
| coc | 96 |
| dio3d | 96 |
| hbmc | 376 |
| l2 | 190 |
| sllc | 56 |

## Cross-Simulator Counters

- Total simulated ns: Moon 31032.4 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 59.24%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1721028/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581220/1147/59250/109 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 1147/2580793 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720361/58 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 5577.397 / 10548.0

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

# MoonSim Calibration Baseline: ll17

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 31032.4 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725639 |
| stimResponses | 1725639 |
| cocReadsIn | 1724919 |
| cocReadsOut | 1721028 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587456 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 5560.609 |
| cocAvgWriteResidencyNs | 5.744 |
| cocCoalesceSucc | 3891 |
| cocCoalesceFail | 21069 |
| cocSchdBufFull | 1350447 |
| cocLockTableFull | 733105 |
| cocTxReqBufFull | 7816 |
| cocIoStallCycles | 278817 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 457176 |
| cocBypassSchdFull | 1010564 |
| cocReschedules | 296998 |
| haReadsIn | 2581220 |
| haWritesIn | 1147 |
| haTagHit | 1147 |
| haTagMiss | 2580793 |
| haEvictions | 59250 |
| haDirtyWritebacks | 109 |
| haL2bRdBytes | 72000 |
| haL2bWrBytes | 220263168 |
| haDmcRdBytes | 220204480 |
| haDmcWrBytes | 10496 |
| haHbmRdReqs | 1720361 |
| haHbmWrReqs | 58 |
| haHbmRdBytes | 220204480 |
| haHbmWrBytes | 10496 |
| haHbmRowHit | 5175205 |
| haHbmRowMiss | 1706484 |
| haHbmRowConflict | 29 |
| haHbmAct | 1706770 |
| haHbmPre | 3205 |
| haHbmRd | 6881390 |
| haHbmWr | 328 |
| haHbmRef | 125362 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 92.396 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haHbmDataCycles | 6881718 |
| haHbmActiveCycles | 13701926 |
| haHbmEfficiency | 0.5022 |
| haHbmRdQueuePeak | 172 |
| haHbmWrQueuePeak | 12 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 455 |
| haHbmTdmWakeStallCycles | 35286 |
| haHbmReadLatencyCount | 1720361 |
| haHbmMaxReadLatencyNs | 375.948 |
| haRxFull | 1630843 |
| haPqFull | 2447526 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 3969 |
| haPqPeak | 88 |
| haLockPeak | 93 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 3699.06 |
| haAvgWriteLatencyNs | 283.423 |
| dio3dTransactions | 4305052 |
| dio3dFlitsIn_REQ | 860687 |
| dio3dFlitsIn_SNP | 861061 |
| dio3dFlitsIn_DAT | 3442212 |
| dio3dCbusyMarks | 971584 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.249 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581481 |
| sllcFlitsIn_REQ | 430305 |
| sllcFlitsIn_SNP | 430314 |
| sllcFlitsIn_RSP | 860619 |
| sllcFlitsIn_DAT | 1720528 |
| sllcPldUtil | 0.313 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.054 |
| averageSllcTransitCycles_RSP | 19.033 |
| averageSllcTransitCycles_DAT | 19.228 |
| maxSllcTransitCycles_DAT | 33 |
| ringHops | 0 |
| topFlitInjections | 5173696 |
| topFlitEjections | 5173758 |
| topEjectFailures | 6816 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 32 |
| topEtagHits | 268 |
| topHighwayValidUtilAvg | 0.0582 |
| die0_EjectFailures | 0 |
| die7_EjectFailures | 0 |
| botEjectFailures | 0 |
| botDetourFlits | 214366 |
| botL1SwapEntries | 0 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.0938 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 5525.2 | 5577.397 | 10548.0 | 11591.6 | 20358.8 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 12.212 | 35.2 | 82.4 | 426.0 |
| s2_coc_fwd_ns | 1723901 | 0.0 | 2.4 | 29.759 | 6.4 | 217.6 | 13464.0 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.38 | 21.835 | 40.5 | 47.41 | 51.83 |
| s5_ha_mem_ns | 1725639 | 18.9 | 5407.1 | 5450.987 | 10414.99 | 11296.25 | 14265.29 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.93 | 48.77 | 50.934 | 94.7 | 102.4 | 127.38 |
| s6a_bot_ret_ns | 1725639 | 6.12 | 43.14 | 45.409 | 89.22 | 96.88 | 121.78 |
| s6a_local_ns | 865169 | 6.12 | 26.76 | 26.15 | 46.54 | 54.26 | 72.09 |
| s6a_rem_ha_to_sllc_ns | 860470 | 4.44 | 25.02 | 22.748 | 38.92 | 40.59 | 73.95 |
| s6a_rem_sllc_to_3dio_ns | 860470 | 5.72 | 33.39 | 31.377 | 54.09 | 56.21 | 67.51 |
| s6a_rem_sllc_transit_ns | 860470 | 10.56 | 10.56 | 10.648 | 11.12 | 11.68 | 18.35 |
| s6a_remote_ns | 860470 | 22.8 | 64.34 | 64.773 | 93.08 | 103.66 | 121.78 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.063 | 4.4 | 4.8 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.452 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725639 | 2.0 | 6.8 | 6.893 | 10.8 | 11.6 | 16.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239447 | 802.0 | 682.39 | 45.45 | 89.58 |
| 6000 | 297078 | 2614.02 | 2491.59 | 45.42 | 89.22 |
| 8000 | 288439 | 4469.45 | 4347.8 | 45.42 | 89.17 |
| 10000 | 299719 | 6305.97 | 6172.88 | 45.42 | 89.22 |
| 12000 | 305187 | 8246.7 | 8131.18 | 45.47 | 89.18 |
| 14000 | 265855 | 10053.15 | 9910.99 | 45.44 | 89.15 |
| 16000 | 27016 | 10592.62 | 10422.51 | 45.56 | 89.73 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 29 | 9168 | 58.2 | 121.78 |
| 7 | 187 | 9392 | 56.73 | 120.21 |
| 7 | 165 | 9092 | 56.88 | 119.02 |
| 7 | 135 | 9138 | 56.41 | 116.8 |
| 0 | 5 | 9200 | 59.41 | 114.58 |
| 7 | 111 | 9088 | 56.85 | 114.21 |
| 0 | 83 | 9184 | 58.11 | 111.32 |
| 7 | 99 | 9232 | 56.55 | 110.78 |
| 0 | 93 | 9108 | 56.66 | 109.69 |
| 0 | 3 | 9232 | 53.04 | 109.21 |

