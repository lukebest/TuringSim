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

- Total simulated ns: Moon 24170.432 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 24.03%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1720852/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581044/1148/59402/109 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 973/2580791 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720359/109 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2510.714 / 8858.4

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
| simulatedNs | 24170.432 |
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
| cocAvgReadResidencyNs | 2493.336 |
| cocAvgWriteResidencyNs | 4.983 |
| cocCoalesceSucc | 4067 |
| cocCoalesceFail | 16820 |
| cocSchdBufFull | 1159932 |
| cocLockTableFull | 627934 |
| cocTxReqBufFull | 20880 |
| cocIoStallCycles | 284226 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 408427 |
| cocBypassSchdFull | 907668 |
| cocReschedules | 236327 |
| haReadsIn | 2581044 |
| haWritesIn | 1148 |
| haTagHit | 973 |
| haTagMiss | 2580791 |
| haEvictions | 59402 |
| haDirtyWritebacks | 109 |
| haL2bRdBytes | 60864 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204352 |
| haDmcWrBytes | 20992 |
| haHbmRdReqs | 1720359 |
| haHbmWrReqs | 109 |
| haHbmRdBytes | 220204352 |
| haHbmWrBytes | 20992 |
| haHbmRowHit | 5202124 |
| haHbmRowMiss | 1679160 |
| haHbmRowConflict | 758 |
| haHbmAct | 1683535 |
| haHbmPre | 11637 |
| haHbmRd | 6881386 |
| haHbmWr | 656 |
| haHbmRef | 86045 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 115.802 |
| haHbmAvgWriteLatencyNs | 24.544 |
| haHbmDataCycles | 6882042 |
| haHbmActiveCycles | 7830819 |
| haHbmEfficiency | 0.8788 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 16 |
| haHbmAxiStallCycles | 20 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 1523 |
| haHbmTdmWakeStallCycles | 124011 |
| haHbmReadLatencyCount | 1720359 |
| haHbmMaxReadLatencyNs | 536.368 |
| haRxFull | 1475634 |
| haPqFull | 1104754 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 2707 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 470.35 |
| haAvgWriteLatencyNs | 205.643 |
| dio3dTransactions | 4304524 |
| dio3dFlitsIn_REQ | 860637 |
| dio3dFlitsIn_SNP | 860935 |
| dio3dFlitsIn_DAT | 3442036 |
| dio3dCbusyMarks | 1630292 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.414 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581484 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430313 |
| sllcFlitsIn_RSP | 860620 |
| sllcFlitsIn_DAT | 1720532 |
| sllcPldUtil | 0.4019 |
| sllcTxBlockedCycles | 194390 |
| averageSllcTransitCycles_REQ | 19.204 |
| averageSllcTransitCycles_RSP | 19.142 |
| averageSllcTransitCycles_DAT | 29.878 |
| maxSllcTransitCycles_DAT | 16530 |
| ringHops | 0 |
| topFlitInjections | 5173756 |
| topFlitEjections | 5173758 |
| topEjectFailures | 1975 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 1 |
| topEtagHits | 78 |
| topHighwayValidUtilAvg | 0.0744 |
| die0_EjectFailures | 862033 |
| die7_EjectFailures | 828532 |
| botEjectFailures | 1690565 |
| botDetourFlits | 214111 |
| botL1SwapEntries | 36117 |
| botL2SwapEntries | 3948 |
| botItagIssued | 7228 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1471 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 1043.2 | 2510.714 | 8858.4 | 10910.0 | 17723.2 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 11.369 | 32.4 | 65.2 | 259.2 |
| s2_coc_fwd_ns | 1723591 | 0.0 | 3.2 | 22.874 | 8.4 | 59.2 | 13330.8 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.45 | 21.942 | 40.58 | 47.53 | 56.12 |
| s5_ha_mem_ns | 1725639 | 9.45 | 587.14 | 614.711 | 1082.54 | 1483.96 | 2724.96 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.97 | 224.9 | 1828.62 | 8116.43 | 10220.76 | 13669.44 |
| s6a_bot_ret_ns | 1725639 | 6.14 | 218.87 | 1822.276 | 8110.08 | 10215.02 | 13663.84 |
| s6a_local_ns | 865160 | 6.14 | 51.42 | 1743.278 | 8080.38 | 10192.66 | 13221.17 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 237.41 | 1806.907 | 8046.44 | 10165.9 | 13501.35 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.6 | 37.04 | 78.217 | 259.74 | 776.79 | 10400.27 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.12 | 16.579 | 17.79 | 64.5 | 9190.68 |
| s6a_remote_ns | 860479 | 22.8 | 316.74 | 1901.703 | 8137.18 | 10241.04 | 13663.84 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.126 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.468 | 2.0 | 2.0 | 6.4 |
| s7_top_ret_ns | 1725639 | 2.0 | 6.8 | 7.047 | 10.8 | 12.0 | 22.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2298 | 339.61 | 167.99 | 28.41 | 54.25 |
| 4000 | 239447 | 363.21 | 208.23 | 86.99 | 223.06 |
| 6000 | 297078 | 1556.18 | 499.23 | 964.55 | 9174.23 |
| 8000 | 288439 | 2978.9 | 580.07 | 2313.72 | 9650.61 |
| 10000 | 299719 | 3446.45 | 631.61 | 2743.68 | 8722.15 |
| 12000 | 305187 | 3375.05 | 802.87 | 2508.24 | 7449.43 |
| 14000 | 265855 | 2987.22 | 912.56 | 2015.3 | 6272.91 |
| 16000 | 27016 | 2442.63 | 660.82 | 1709.05 | 5650.64 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 160 | 9092 | 8662.31 | 13663.84 |
| 0 | 31 | 9112 | 6997.84 | 12220.35 |
| 0 | 43 | 9192 | 7190.8 | 12098.22 |
| 7 | 167 | 9124 | 7022.07 | 12057.0 |
| 7 | 155 | 9148 | 7642.76 | 11997.46 |
| 0 | 12 | 9168 | 6473.9 | 11463.44 |
| 0 | 7 | 9096 | 6179.52 | 11350.32 |
| 0 | 36 | 9204 | 6301.45 | 11266.57 |
| 0 | 30 | 9204 | 2412.69 | 11150.42 |
| 7 | 143 | 9072 | 6174.7 | 11147.32 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 18 | 117449 | 1287 | 84696 | 384612 |
| 0 | 14 | 109278 | 1150 | 77126 | 385309 |
| 0 | 17 | 98166 | 2287 | 73959 | 422790 |
| 7 | 8 | 97189 | 35 | 79575 | 168748 |
| 7 | 18 | 96816 | 507 | 85994 | 301568 |
| 7 | 21 | 91025 | 166 | 78033 | 392005 |
| 7 | 23 | 90577 | 698 | 80013 | 423319 |
| 7 | 14 | 90317 | 2207 | 113754 | 303295 |
| 0 | 24 | 82783 | 1998 | 66539 | 303448 |
| 0 | 13 | 80092 | 2821 | 60790 | 408123 |

