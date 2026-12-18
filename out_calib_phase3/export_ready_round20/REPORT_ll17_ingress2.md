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

- Total simulated ns: Moon 22150.8 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 13.01%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720869/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581061/1145/59220/92 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 989/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/92 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1463.824 / 2569.2

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 50628.37 |
| READ_NO_SNP | 1722120 |
| READ_ONCE | 2800 |
| Total_delay_req_cnt_in_PQ | 996759 |
| WRITE_NO_SNP_FULL | 720 |
| coalesce_fail | 3499070 |
| coalesce_rate | 0.86 |
| coalesce_succ | 7592 |
| doze_bypass | 15062 |
| full | 15877 |
| hint_bypass | 8406 |
| input_req_bank0 | 876023 |
| input_req_bank1 | 877308 |
| interval_input_req_bw | 87.8 |
| interval_rx_Rd_bw | 87.2 |
| rd_miss_or_uc | 48726 |
| rsc_cnfl_bypass | 1441764 |
| rx_128B_Rd_req | 1721760 |
| rx_64B_Rd_req | 3160 |
| rx_64B_Wr_req | 720 |
| rx_Rd_bw | 87.6 |
| rx_coalescable_req | 1724920 |
| rx_dat_subchl_0 | 1714686 |
| rx_dat_subchl_1 | 1727687 |
| rx_req | 1725640 |
| rx_req_subchl_0 | 1725640 |
| rx_rsp_subchl_0 | 376 |
| rx_rsp_subchl_1 | 344 |
| send_dat_no_credit | 2414 |
| total_input_req | 1753331 |
| total_processed_req_cnt | 996759 |
| total_req | 1753331 |
| tx_dat_subchl_0 | 1714686 |
| tx_dat_subchl_1 | 1727687 |
| tx_req_subchl_0 | 857675 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 6161696 |
| pipeBufTxFlitCnt | 6161696 |
| rxBufRxFlitCnt | 6161696 |
| rxBufTxFlitCnt | 6161696 |
| txBufRxFlitCnt | 6161696 |
| txBufTxFlitCnt | 6161696 |

### hbmc

| Metric | Sum |
| --- | ---: |
| Active_cnt | 1720325 |
| Bank_slot_Backpress_Level | 2256 |
| Gbuf_read | 485 |
| Pd_Block_Read_cnt | 3256 |
| Read_cnt | 5161171 |
| Read_with_AP | 1720227 |
| Row_hit | 5161689 |
| Row_hit_ratio | 282 |
| Row_miss | 1720325 |
| Row_miss_ratio | 94 |
| Same_row_mask_read_cnt | 238997 |
| Same_row_mask_write_cnt | 9 |
| Total_Gbuf_read | 1720363 |
| Total_Gbuf_write | 98 |
| Total_Perf_wr_Timeout_cnt | 53 |
| Total_RW_switch_cnt | 192 |
| Total_access | 1720461 |
| Total_act_cnt | 1720325 |
| Total_bg_switch_cnt | 6856331 |
| Total_bp | 728711 |
| Total_bp_ratio | 9531.71 |
| Total_cmd_valid | 2449172 |
| Total_dummy_timeout_cnt | 19 |
| Total_fast_timeout_cnt | 58 |
| Total_read_cnt | 5161171 |
| Total_read_with_AP | 1720227 |
| Total_row_hit | 5161689 |
| Total_row_hit_ratio | 282 |
| Total_row_miss | 1720325 |
| Total_row_miss_ratio | 94 |
| Total_rw_idle_cnt | 5309 |
| Total_timeout_cnt | 58 |
| Total_write_cnt | 518 |
| Total_write_with_AP | 98 |
| Write_cnt | 518 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 19460 |
| Interval_Tx_ha_wrrsp_cnt | 19569 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 19487 |
| Total_Rx_ha_dat_cnt | 6882898 |
| Total_Rx_ha_snp_cnt | 2530 |
| Total_Tx_ha_dat_cnt | 616 |
| Total_Tx_ha_rdrsp_cnt | 1914 |
| Total_Tx_ha_wrrsp_cnt | 6882898 |
| Total_Tx_noc_dat_cnt | 1914 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 6882898 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 7127879 |
| Cycle_CHI_Flit | 3563940 |
| Cycle_DAT_Flit | 1720552 |
| Cycle_REQ_Flit | 435665 |
| Cycle_RSP_Flit | 972027 |
| Cycle_SNP_Flit | 435696 |
| DAT_Flit | 3441103 |
| Period_CHI_LAT | 136 |
| Period_DAT_LAT | 136 |
| Period_IN_CHI_BW | 0.96 |
| Period_IN_DAT_BW | 0.96 |
| Period_OUT_CHI_BW | 1.28 |
| Period_OUT_DAT_BW | 1.28 |
| REQ_Flit | 871330 |
| RSP_Flit | 1944054 |
| SNP_Flit | 871392 |
| Total_CHI_LAT | 1980.27 |
| Total_DAT_LAT | 2016.14 |
| Total_IN_CHI_BW | 7615.56 |
| Total_IN_DAT_BW | 6328.44 |
| Total_IN_REQ_BW | 425.67 |
| Total_IN_RSP_BW | 435.7 |
| Total_IN_SNP_BW | 425.64 |
| Total_OUT_CHI_BW | 7615.56 |
| Total_OUT_DAT_BW | 6328.44 |
| Total_OUT_REQ_BW | 425.67 |
| Total_OUT_RSP_BW | 435.7 |
| Total_OUT_SNP_BW | 425.64 |
| Total_REQ_LAT | 1949.79 |
| Total_RSP_LAT | 1950.51 |
| Total_SNP_LAT | 1949.82 |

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

# MoonSim Calibration Baseline: ll17

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 22150.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720869 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 1446.135 |
| cocAvgWriteResidencyNs | 5.915 |
| cocCoalesceSucc | 4051 |
| cocCoalesceFail | 51899 |
| cocSchdBufFull | 820410 |
| cocLockTableFull | 885816 |
| cocTxReqBufFull | 15585 |
| cocIoStallCycles | 275120 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 625463 |
| cocBypassSchdFull | 614248 |
| cocReschedules | 312252 |
| haReadsIn | 2581061 |
| haWritesIn | 1145 |
| haTagHit | 989 |
| haTagMiss | 2580792 |
| haEvictions | 59220 |
| haDirtyWritebacks | 92 |
| haL2bRdBytes | 58304 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 17408 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 92 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 17408 |
| haHbmRowHit | 5195605 |
| haHbmRowMiss | 1685916 |
| haHbmRowConflict | 411 |
| haHbmAct | 1688494 |
| haHbmPre | 9192 |
| haHbmRd | 6881388 |
| haHbmWr | 544 |
| haHbmRef | 85388 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 108.859 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haHbmDataCycles | 6881932 |
| haHbmActiveCycles | 8431250 |
| haHbmEfficiency | 0.8162 |
| haHbmRdQueuePeak | 240 |
| haHbmWrQueuePeak | 20 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 598 |
| haHbmTdmWakeStallCycles | 46931 |
| haHbmReadLatencyCount | 1720360 |
| haHbmMaxReadLatencyNs | 457.59 |
| haRxFull | 1556409 |
| haPqFull | 3094900 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 3689 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 835.966 |
| haAvgWriteLatencyNs | 147.595 |
| dio3dTransactions | 4304575 |
| dio3dFlitsIn_REQ | 860642 |
| dio3dFlitsIn_SNP | 860947 |
| dio3dFlitsIn_DAT | 3442053 |
| dio3dCbusyMarks | 1850484 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.571 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581475 |
| sllcFlitsIn_REQ | 430307 |
| sllcFlitsIn_SNP | 430310 |
| sllcFlitsIn_RSP | 860617 |
| sllcFlitsIn_DAT | 1720520 |
| sllcPldUtil | 0.4385 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.271 |
| averageSllcTransitCycles_RSP | 19.18 |
| averageSllcTransitCycles_DAT | 23.482 |
| maxSllcTransitCycles_DAT | 46 |
| ringHops | 0 |
| topFlitInjections | 5173760 |
| topFlitEjections | 5173760 |
| topEjectFailures | 2421 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 82 |
| topHighwayValidUtilAvg | 0.0813 |
| die0_EjectFailures | 430364 |
| die7_EjectFailures | 381333 |
| botEjectFailures | 811697 |
| botDetourFlits | 214190 |
| botL1SwapEntries | 23955 |
| botL2SwapEntries | 78 |
| botItagIssued | 1353 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1438 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1314.4 | 1463.824 | 2569.2 | 7591.2 | 14338.8 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.12 | 31.2 | 63.6 | 261.2 |
| s2_coc_fwd_ns | 1723700 | 0.0 | 3.6 | 19.939 | 13.2 | 490.4 | 12040.8 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.44 | 21.922 | 40.56 | 47.5 | 57.53 |
| s5_ha_mem_ns | 1725640 | 18.9 | 1139.25 | 1160.59 | 2059.98 | 2469.19 | 4404.63 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 58.87 | 238.283 | 534.68 | 6145.47 | 12247.36 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 53.15 | 232.524 | 528.82 | 6139.11 | 12241.76 |
| s6a_local_ns | 865161 | 6.13 | 29.29 | 184.596 | 367.7 | 6077.92 | 10355.51 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 31.69 | 235.013 | 568.24 | 6149.92 | 12198.08 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 33.93 | 32.709 | 55.31 | 59.34 | 1380.12 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.68 | 12.99 | 17.23 | 18.35 | 24.47 |
| s6a_remote_ns | 860479 | 22.8 | 82.62 | 280.712 | 617.76 | 6191.72 | 12241.76 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.178 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.494 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.171 | 11.2 | 12.4 | 26.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 398.52 | 272.35 | 58.44 | 107.92 |
| 6000 | 299505 | 935.22 | 746.03 | 125.64 | 265.22 |
| 8000 | 290348 | 1376.16 | 1013.98 | 291.29 | 522.9 |
| 10000 | 296178 | 1664.18 | 1263.57 | 324.95 | 801.43 |
| 12000 | 302268 | 1999.83 | 1623.79 | 305.58 | 1116.55 |
| 14000 | 268862 | 2231.8 | 1896.09 | 264.88 | 1131.22 |
| 16000 | 25833 | 2022.38 | 1707.87 | 198.45 | 622.91 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 162 | 9124 | 113.53 | 12241.76 |
| 7 | 164 | 9168 | 99.64 | 12239.39 |
| 7 | 160 | 9092 | 129.59 | 12234.39 |
| 7 | 163 | 9192 | 95.52 | 12225.06 |
| 7 | 161 | 9148 | 96.06 | 12219.51 |
| 7 | 165 | 9092 | 107.11 | 12206.56 |
| 7 | 111 | 9088 | 111.12 | 12032.78 |
| 7 | 113 | 9218 | 423.52 | 12024.96 |
| 7 | 135 | 9138 | 118.14 | 12023.23 |
| 7 | 117 | 9132 | 96.98 | 12021.11 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 18 | 83245 | 2403 | 68403 | 301711 |
| 7 | 14 | 82143 | 2405 | 68343 | 303041 |
| 7 | 22 | 74370 | 2648 | 71735 | 301009 |
| 0 | 20 | 73654 | 2314 | 90295 | 301477 |
| 0 | 16 | 70050 | 2120 | 60273 | 301795 |
| 0 | 24 | 65635 | 2327 | 62601 | 303585 |
| 7 | 16 | 48839 | 1306 | 28607 | 386512 |
| 0 | 22 | 48409 | 964 | 30706 | 387546 |
| 7 | 20 | 44921 | 838 | 27964 | 386223 |
| 0 | 12 | 39811 | 1390 | 41598 | 293680 |

