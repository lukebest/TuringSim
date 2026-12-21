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

- Total simulated ns: Moon 22146.8 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 12.99%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720862/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581054/1144/50657/102 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 982/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/102 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1470.578 / 2588.4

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
| simulatedNs | 22146.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720862 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 1452.838 |
| cocAvgWriteResidencyNs | 7.247 |
| cocCoalesceSucc | 4058 |
| cocCoalesceFail | 51351 |
| cocSchdBufFull | 820942 |
| cocLockTableFull | 886016 |
| cocTxReqBufFull | 15293 |
| cocIoStallCycles | 275560 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 626274 |
| cocBypassSchdFull | 614673 |
| cocReschedules | 311093 |
| haReadsIn | 2581054 |
| haWritesIn | 1144 |
| haTagHit | 982 |
| haTagMiss | 2580792 |
| haEvictions | 50657 |
| haDirtyWritebacks | 102 |
| haL2bRdBytes | 59520 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 19072 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 102 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 19072 |
| haHbmRowHit | 5195789 |
| haHbmRowMiss | 1685794 |
| haHbmRowConflict | 401 |
| haHbmAct | 1688370 |
| haHbmPre | 9077 |
| haHbmRd | 6881388 |
| haHbmWr | 596 |
| haHbmRef | 85498 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 108.843 |
| haHbmAvgWriteLatencyNs | 20.533 |
| haHbmDataCycles | 6881984 |
| haHbmActiveCycles | 8436580 |
| haHbmEfficiency | 0.8157 |
| haHbmRdQueuePeak | 240 |
| haHbmWrQueuePeak | 20 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 625 |
| haHbmTdmWakeStallCycles | 47828 |
| haHbmReadLatencyCount | 1720360 |
| haHbmMaxReadLatencyNs | 459.012 |
| haRxFull | 1562909 |
| haPqFull | 1360112 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 3581 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 837.13 |
| haAvgWriteLatencyNs | 146.573 |
| dio3dTransactions | 4304554 |
| dio3dFlitsIn_REQ | 860639 |
| dio3dFlitsIn_SNP | 860943 |
| dio3dFlitsIn_DAT | 3442046 |
| dio3dCbusyMarks | 1847565 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.571 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581472 |
| sllcFlitsIn_REQ | 430302 |
| sllcFlitsIn_SNP | 430314 |
| sllcFlitsIn_RSP | 860616 |
| sllcFlitsIn_DAT | 1720504 |
| sllcPldUtil | 0.4386 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.27 |
| averageSllcTransitCycles_RSP | 19.18 |
| averageSllcTransitCycles_DAT | 23.415 |
| maxSllcTransitCycles_DAT | 50 |
| ringHops | 0 |
| topFlitInjections | 5173754 |
| topFlitEjections | 5173760 |
| topEjectFailures | 3294 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 122 |
| topHighwayValidUtilAvg | 0.0813 |
| die0_EjectFailures | 420306 |
| die7_EjectFailures | 371010 |
| botEjectFailures | 791316 |
| botDetourFlits | 214008 |
| botL1SwapEntries | 23139 |
| botL2SwapEntries | 47 |
| botItagIssued | 1298 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1436 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1314.0 | 1470.578 | 2588.4 | 7794.0 | 15399.6 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.171 | 31.6 | 64.4 | 258.0 |
| s2_coc_fwd_ns | 1723700 | 0.0 | 3.6 | 19.95 | 13.2 | 482.8 | 12111.2 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.44 | 21.923 | 40.56 | 47.51 | 59.84 |
| s5_ha_mem_ns | 1725640 | 18.9 | 1142.02 | 1162.332 | 2060.53 | 2471.98 | 4433.54 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 58.36 | 243.231 | 555.31 | 6373.47 | 12268.58 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 52.59 | 237.47 | 549.16 | 6367.62 | 12263.38 |
| s6a_local_ns | 865161 | 6.13 | 29.24 | 190.212 | 400.35 | 6314.03 | 10396.77 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 31.14 | 239.414 | 592.69 | 6385.66 | 12203.09 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 33.76 | 32.619 | 55.28 | 59.15 | 1166.5 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.68 | 12.952 | 17.23 | 18.34 | 27.8 |
| s6a_remote_ns | 860479 | 22.8 | 81.98 | 284.985 | 639.58 | 6427.74 | 12263.38 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.177 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.494 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.172 | 11.2 | 12.4 | 50.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 399.25 | 272.15 | 59.22 | 108.0 |
| 6000 | 299505 | 942.88 | 746.41 | 132.29 | 270.87 |
| 8000 | 290348 | 1394.61 | 1015.29 | 307.54 | 524.03 |
| 10000 | 296178 | 1669.31 | 1265.18 | 328.83 | 811.96 |
| 12000 | 302268 | 2003.59 | 1626.76 | 307.14 | 1036.16 |
| 14000 | 268862 | 2235.61 | 1899.86 | 264.8 | 1072.75 |
| 16000 | 25833 | 2028.19 | 1714.52 | 200.09 | 591.94 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 161 | 9148 | 104.01 | 12263.38 |
| 7 | 162 | 9124 | 116.52 | 12251.6 |
| 7 | 164 | 9168 | 99.83 | 12247.64 |
| 7 | 163 | 9192 | 99.95 | 12236.7 |
| 7 | 160 | 9092 | 129.54 | 12224.79 |
| 7 | 116 | 9346 | 95.85 | 12201.61 |
| 7 | 111 | 9088 | 114.19 | 12198.19 |
| 7 | 117 | 9132 | 95.08 | 12186.6 |
| 7 | 114 | 9100 | 96.01 | 12186.1 |
| 7 | 115 | 9358 | 88.35 | 12174.82 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 14 | 85045 | 2464 | 69867 | 302846 |
| 7 | 18 | 83131 | 2397 | 68005 | 301630 |
| 7 | 22 | 73786 | 2649 | 69965 | 300963 |
| 0 | 20 | 72899 | 2367 | 90413 | 301571 |
| 0 | 16 | 71601 | 2119 | 60582 | 301641 |
| 0 | 24 | 66660 | 2315 | 62015 | 303333 |
| 0 | 22 | 48907 | 880 | 30446 | 387516 |
| 7 | 16 | 47760 | 1206 | 27753 | 386646 |
| 0 | 12 | 42326 | 1417 | 45326 | 293832 |
| 7 | 20 | 39339 | 828 | 25120 | 386245 |

