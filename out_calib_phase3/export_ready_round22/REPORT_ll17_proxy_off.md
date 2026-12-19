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

- Total simulated ns: Moon 25803.2 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 31.65%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720888/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 1720888/720/56102/99 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 1016/1720592 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720352/99 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 3414.593 / 10370.0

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
| simulatedNs | 25803.2 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720888 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 3397.575 |
| cocAvgWriteResidencyNs | 3.416 |
| cocCoalesceSucc | 4032 |
| cocCoalesceFail | 13563 |
| cocSchdBufFull | 1347282 |
| cocLockTableFull | 595135 |
| cocTxReqBufFull | 16069 |
| cocIoStallCycles | 278093 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 364509 |
| cocBypassSchdFull | 1052817 |
| cocReschedules | 244189 |
| haReadsIn | 1720888 |
| haWritesIn | 720 |
| haTagHit | 1016 |
| haTagMiss | 1720592 |
| haEvictions | 56102 |
| haDirtyWritebacks | 99 |
| haL2bRdBytes | 63168 |
| haL2bWrBytes | 220249856 |
| haDmcRdBytes | 220203776 |
| haDmcWrBytes | 19712 |
| haHbmRdReqs | 1720352 |
| haHbmWrReqs | 99 |
| haHbmRdBytes | 220203776 |
| haHbmWrBytes | 19712 |
| haHbmRowHit | 5196370 |
| haHbmRowMiss | 1684983 |
| haHbmRowConflict | 631 |
| haHbmAct | 1688358 |
| haHbmPre | 10541 |
| haHbmRd | 6881368 |
| haHbmWr | 616 |
| haHbmRef | 87730 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 112.459 |
| haHbmAvgWriteLatencyNs | 20.0 |
| haHbmDataCycles | 6881984 |
| haHbmActiveCycles | 8133441 |
| haHbmEfficiency | 0.8461 |
| haHbmRdQueuePeak | 251 |
| haHbmWrQueuePeak | 12 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 1359 |
| haHbmTdmWakeStallCycles | 108391 |
| haHbmReadLatencyCount | 1720352 |
| haHbmMaxReadLatencyNs | 488.87 |
| haRxFull | 770213 |
| haPqFull | 1445656 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 5128 |
| haPqPeak | 88 |
| haLockPeak | 91 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 980.983 |
| haAvgWriteLatencyNs | 161.231 |
| dio3dTransactions | 4304368 |
| dio3dFlitsIn_REQ | 860650 |
| dio3dFlitsIn_SNP | 860958 |
| dio3dFlitsIn_DAT | 3442083 |
| dio3dCbusyMarks | 1705004 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.549 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2582496 |
| sllcFlitsIn_REQ | 430338 |
| sllcFlitsIn_SNP | 430494 |
| sllcFlitsIn_RSP | 860832 |
| sllcFlitsIn_DAT | 1721075 |
| sllcPldUtil | 0.3766 |
| sllcTxBlockedCycles | 215714 |
| averageSllcTransitCycles_REQ | 19.251 |
| averageSllcTransitCycles_RSP | 19.217 |
| averageSllcTransitCycles_DAT | 30.666 |
| maxSllcTransitCycles_DAT | 19253 |
| ringHops | 0 |
| topFlitInjections | 5173739 |
| topFlitEjections | 5173760 |
| topEjectFailures | 4095 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 12 |
| topEtagHits | 156 |
| topHighwayValidUtilAvg | 0.0699 |
| die0_EjectFailures | 894769 |
| die7_EjectFailures | 843029 |
| botEjectFailures | 1737798 |
| botDetourFlits | 214461 |
| botL1SwapEntries | 22236 |
| botL2SwapEntries | 4762 |
| botItagIssued | 8186 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1391 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 2280.4 | 3414.593 | 10370.0 | 12656.4 | 19521.6 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.349 | 32.0 | 66.4 | 335.2 |
| s2_coc_fwd_ns | 1723755 | 0.0 | 2.4 | 24.547 | 6.8 | 53.6 | 14986.0 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 48.76 | 47.775 | 90.55 | 103.43 | 146.6 |
| s5_ha_mem_ns | 1725264 | 18.9 | 211.83 | 979.019 | 2732.74 | 3070.79 | 3673.49 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.99 | 430.41 | 2341.107 | 9201.93 | 11600.01 | 14952.14 |
| s6a_bot_ret_ns | 1725264 | 6.19 | 424.39 | 2334.995 | 9195.53 | 11594.4 | 14946.54 |
| s6a_local_ns | 862801 | 6.19 | 265.95 | 2224.665 | 8895.2 | 11393.89 | 14466.16 |
| s6a_rem_ha_to_sllc_ns | 862463 | 4.44 | 369.19 | 2343.749 | 9389.18 | 11653.76 | 14636.14 |
| s6a_rem_sllc_to_3dio_ns | 862463 | 5.57 | 39.28 | 84.608 | 272.75 | 790.78 | 13057.86 |
| s6a_rem_sllc_transit_ns | 862463 | 10.56 | 11.12 | 17.012 | 18.35 | 72.28 | 10704.67 |
| s6a_remote_ns | 862463 | 22.81 | 517.95 | 2445.369 | 9470.59 | 11760.56 | 14946.54 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.18 | 5.2 | 6.8 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.471 | 2.0 | 2.0 | 6.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.086 | 10.8 | 12.4 | 37.2 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 332.43 | 214.31 | 48.73 | 90.12 |
| 2000 | 2298 | 487.52 | 220.26 | 41.13 | 78.64 |
| 4000 | 239748 | 895.41 | 333.67 | 466.51 | 1933.58 |
| 6000 | 299505 | 3378.55 | 792.0 | 2453.21 | 10990.74 |
| 8000 | 290348 | 4188.08 | 961.36 | 3122.24 | 10322.28 |
| 10000 | 296178 | 4363.7 | 1189.79 | 3075.68 | 9070.17 |
| 12000 | 302268 | 4032.15 | 1386.78 | 2558.69 | 7789.38 |
| 14000 | 268862 | 3239.73 | 1122.42 | 2032.54 | 6748.78 |
| 16000 | 25833 | 2563.02 | 730.75 | 1725.55 | 6170.13 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 36 | 9204 | 9601.02 | 14946.54 |
| 0 | 43 | 9192 | 9656.13 | 14610.8 |
| 0 | 30 | 9204 | 4602.35 | 14523.0 |
| 0 | 42 | 9072 | 9345.21 | 14501.6 |
| 7 | 143 | 9072 | 9146.32 | 14448.53 |
| 0 | 33 | 9168 | 3382.75 | 14348.89 |
| 0 | 44 | 9164 | 7363.22 | 14279.25 |
| 0 | 31 | 9112 | 7536.7 | 14273.96 |
| 0 | 25 | 9176 | 4673.13 | 14269.54 |
| 0 | 32 | 9128 | 3025.45 | 14198.82 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 18 | 143356 | 669 | 106796 | 384258 |
| 7 | 21 | 118630 | 182 | 101679 | 391298 |
| 0 | 14 | 104783 | 626 | 71236 | 385504 |
| 7 | 18 | 104062 | 775 | 99093 | 301540 |
| 7 | 8 | 93921 | 47 | 83037 | 168584 |
| 7 | 14 | 83590 | 2187 | 112635 | 303113 |
| 0 | 17 | 81702 | 1515 | 73318 | 422627 |
| 7 | 23 | 76291 | 267 | 68887 | 424490 |
| 0 | 13 | 74989 | 2194 | 59241 | 409645 |
| 7 | 25 | 73808 | 668 | 94587 | 388045 |

