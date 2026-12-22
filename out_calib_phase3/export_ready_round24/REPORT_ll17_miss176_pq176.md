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

- Total simulated ns: Moon 25030.008 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 28.44%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1720849/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581041/1147/59377/110 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 969/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/110 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2491.292 / 8723.2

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
| simulatedNs | 25030.008 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725639 |
| stimResponses | 1725639 |
| cocReadsIn | 1724919 |
| cocReadsOut | 1720849 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587456 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 2473.781 |
| cocAvgWriteResidencyNs | 11.654 |
| cocCoalesceSucc | 4070 |
| cocCoalesceFail | 22306 |
| cocSchdBufFull | 1103768 |
| cocLockTableFull | 531783 |
| cocTxReqBufFull | 16809 |
| cocIoStallCycles | 286511 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 462836 |
| cocBypassSchdFull | 843719 |
| cocReschedules | 91253 |
| haReadsIn | 2581041 |
| haWritesIn | 1147 |
| haTagHit | 969 |
| haTagMiss | 2580792 |
| haEvictions | 59377 |
| haDirtyWritebacks | 110 |
| haL2bRdBytes | 60864 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 21248 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 110 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 21248 |
| haHbmRowHit | 5217028 |
| haHbmRowMiss | 1661766 |
| haHbmRowConflict | 3258 |
| haHbmAct | 1674186 |
| haHbmPre | 18974 |
| haHbmRd | 6881388 |
| haHbmWr | 664 |
| haHbmRef | 86399 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 142.466 |
| haHbmAvgWriteLatencyNs | 25.301 |
| haHbmDataCycles | 6882052 |
| haHbmActiveCycles | 7771268 |
| haHbmEfficiency | 0.8856 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 16 |
| haHbmAxiStallCycles | 257991 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 1589 |
| haHbmTdmWakeStallCycles | 128902 |
| haHbmReadLatencyCount | 1720360 |
| haHbmMaxReadLatencyNs | 683.09 |
| haRxFull | 1097464 |
| haPqFull | 485909 |
| haLockFull | 4042780 |
| haMergeFull | 0 |
| haLockConflicts | 4481 |
| haPqPeak | 176 |
| haLockPeak | 128 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 488.492 |
| haAvgWriteLatencyNs | 232.033 |
| dio3dTransactions | 4304515 |
| dio3dFlitsIn_REQ | 860630 |
| dio3dFlitsIn_SNP | 860939 |
| dio3dFlitsIn_DAT | 3442033 |
| dio3dCbusyMarks | 1649192 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.429 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581481 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430312 |
| sllcFlitsIn_RSP | 860619 |
| sllcFlitsIn_DAT | 1720528 |
| sllcPldUtil | 0.3881 |
| sllcTxBlockedCycles | 198080 |
| averageSllcTransitCycles_REQ | 19.222 |
| averageSllcTransitCycles_RSP | 19.147 |
| averageSllcTransitCycles_DAT | 30.069 |
| maxSllcTransitCycles_DAT | 16082 |
| ringHops | 0 |
| topFlitInjections | 5173739 |
| topFlitEjections | 5173758 |
| topEjectFailures | 3122 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 10 |
| topEtagHits | 98 |
| topHighwayValidUtilAvg | 0.072 |
| die0_EjectFailures | 823872 |
| die7_EjectFailures | 820148 |
| botEjectFailures | 1644020 |
| botDetourFlits | 214040 |
| botL1SwapEntries | 33892 |
| botL2SwapEntries | 4899 |
| botItagIssued | 6890 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1414 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 1126.0 | 2491.292 | 8723.2 | 10884.4 | 17524.0 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 11.495 | 32.8 | 68.0 | 359.6 |
| s2_coc_fwd_ns | 1723679 | 0.0 | 3.6 | 23.252 | 10.4 | 124.4 | 13014.4 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.46 | 21.962 | 40.59 | 47.55 | 61.44 |
| s5_ha_mem_ns | 1725639 | 18.9 | 565.45 | 623.513 | 1360.53 | 1606.84 | 2083.88 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.93 | 206.4 | 1799.871 | 7958.11 | 9994.0 | 13397.78 |
| s6a_bot_ret_ns | 1725639 | 6.13 | 200.31 | 1793.532 | 7952.02 | 9988.1 | 13392.58 |
| s6a_local_ns | 865160 | 6.13 | 48.72 | 1714.375 | 7900.82 | 9973.66 | 13001.15 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 215.73 | 1780.581 | 7915.22 | 9935.72 | 13086.58 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 36.53 | 75.853 | 260.56 | 772.63 | 9963.61 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.12 | 16.686 | 17.79 | 77.84 | 8941.59 |
| s6a_remote_ns | 860479 | 22.8 | 305.58 | 1873.121 | 8000.67 | 10001.6 | 13392.58 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.131 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.469 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725639 | 2.0 | 6.8 | 7.043 | 10.8 | 12.0 | 19.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239447 | 398.04 | 251.87 | 77.62 | 192.58 |
| 6000 | 297078 | 1397.14 | 635.82 | 681.42 | 5538.65 |
| 8000 | 288439 | 2865.4 | 641.87 | 2126.36 | 9221.32 |
| 10000 | 299719 | 3524.66 | 638.35 | 2811.35 | 8512.16 |
| 12000 | 305187 | 3435.47 | 749.34 | 2623.23 | 7430.99 |
| 14000 | 265855 | 2977.53 | 780.32 | 2137.76 | 6319.51 |
| 16000 | 27016 | 2391.09 | 499.96 | 1815.13 | 5670.21 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 43 | 9192 | 8042.5 | 13392.58 |
| 7 | 160 | 9092 | 7903.3 | 12335.6 |
| 0 | 36 | 9204 | 6835.36 | 12290.97 |
| 0 | 12 | 9168 | 6527.93 | 11430.43 |
| 7 | 143 | 9072 | 6253.71 | 11360.34 |
| 7 | 148 | 9168 | 5596.8 | 11111.83 |
| 0 | 30 | 9204 | 2556.5 | 10983.5 |
| 0 | 32 | 9128 | 2280.51 | 10954.54 |
| 7 | 167 | 9124 | 5861.86 | 10886.64 |
| 0 | 31 | 9112 | 5488.05 | 10852.78 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 18 | 122265 | 970 | 86747 | 384534 |
| 0 | 14 | 104574 | 1339 | 77357 | 385585 |
| 7 | 18 | 104325 | 974 | 97694 | 301028 |
| 7 | 21 | 100747 | 335 | 89193 | 391043 |
| 7 | 8 | 89659 | 63 | 78868 | 169143 |
| 7 | 14 | 88338 | 2188 | 106878 | 303298 |
| 0 | 17 | 82069 | 1999 | 65562 | 422929 |
| 7 | 23 | 80749 | 942 | 77334 | 423592 |
| 0 | 24 | 75531 | 1822 | 60590 | 303495 |
| 7 | 25 | 74385 | 824 | 82750 | 387567 |

