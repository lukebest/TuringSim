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

