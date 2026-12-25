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

- Total simulated ns: Moon 27140.8 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 61.55%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423801/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635518/641713/58912/11088 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 864/1058734 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423417/11088 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2245.186 / 11864.0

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
| Total_write_cnt | 64007 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 11121 |
| Interval_Rx_ha_snp_cnt | 93 |
| Interval_Tx_ha_dat_cnt | 96 |
| Interval_Tx_ha_wrrsp_cnt | 11175 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 11122 |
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
| CHI_Flit | 3619737 |
| Cycle_CHI_Flit | 1809871 |
| Cycle_DAT_Flit | 865574 |
| Cycle_REQ_Flit | 218618 |
| Cycle_RSP_Flit | 507018 |
| Cycle_SNP_Flit | 218661 |
| DAT_Flit | 1731148 |
| Period_CHI_LAT | 239.5 |
| Period_IN_CHI_BW | 0.16 |
| Period_IN_RSP_BW | 0.16 |
| Period_OUT_CHI_BW | 0.36 |
| Period_OUT_RSP_BW | 0.36 |
| Period_RSP_LAT | 239.5 |
| REQ_Flit | 437236 |
| RSP_Flit | 1014031 |
| SNP_Flit | 437322 |
| Total_CHI_LAT | 2253.24 |
| Total_DAT_LAT | 2342.43 |
| Total_IN_CHI_BW | 4452.34 |
| Total_IN_DAT_BW | 3693.14 |
| Total_IN_REQ_BW | 247.75 |
| Total_IN_RSP_BW | 263.69 |
| Total_IN_SNP_BW | 247.8 |
| Total_OUT_CHI_BW | 4452.34 |
| Total_OUT_DAT_BW | 3693.14 |
| Total_OUT_REQ_BW | 247.75 |
| Total_OUT_RSP_BW | 263.69 |
| Total_OUT_SNP_BW | 247.8 |
| Total_REQ_LAT | 2211.97 |
| Total_RSP_LAT | 2157.72 |
| Total_SNP_LAT | 2165.59 |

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

# MoonSim Calibration Baseline: af01

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 27140.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423801 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 4428.598 |
| cocAvgWriteResidencyNs | 2.442 |
| cocCoalesceSucc | 3060 |
| cocCoalesceFail | 1032 |
| cocSchdBufFull | 33732 |
| cocLockTableFull | 310395 |
| cocTxReqBufFull | 63649 |
| cocIoStallCycles | 76687 |
| cocRateLimitStallCycles | 153540 |
| cocBypassLockFull | 204087 |
| cocBypassSchdFull | 4210 |
| cocReschedules | 107340 |
| haReadsIn | 635518 |
| haWritesIn | 641713 |
| haTagHit | 864 |
| haTagMiss | 1058734 |
| haEvictions | 58912 |
| haDirtyWritebacks | 11088 |
| haL2bRdBytes | 2866176 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384704 |
| haDmcWrBytes | 2833280 |
| haHbmRdReqs | 423417 |
| haHbmWrReqs | 11088 |
| haHbmRdBytes | 108384704 |
| haHbmWrBytes | 2833280 |
| haHbmRowHit | 3054862 |
| haHbmRowMiss | 418709 |
| haHbmRowConflict | 1991 |
| haHbmAct | 424640 |
| haHbmPre | 9980 |
| haHbmRd | 3387022 |
| haHbmWr | 88540 |
| haHbmRef | 113716 |
| haHbmWrDrains | 2 |
| haHbmAvgReadLatencyNs | 158.311 |
| haHbmAvgWriteLatencyNs | 35.209 |
| haHbmDataCycles | 3475562 |
| haHbmActiveCycles | 8674136 |
| haHbmEfficiency | 0.4007 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 194 |
| haHbmAxiStallCycles | 768994 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 7986 |
| haHbmTdmWakeStallCycles | 644026 |
| haHbmReadLatencyCount | 423417 |
| haHbmMaxReadLatencyNs | 599.452 |
| haRxFull | 506531 |
| haPqFull | 2469 |
| haLockFull | 3988615 |
| haMergeFull | 404222 |
| haLockConflicts | 1843 |
| haPqPeak | 88 |
| haLockPeak | 192 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 18 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 2628.554 |
| haAvgWriteLatencyNs | 5279.719 |
| dio3dTransactions | 2331926 |
| dio3dFlitsIn_REQ | 423970 |
| dio3dFlitsIn_SNP | 423911 |
| dio3dFlitsIn_DAT | 3388185 |
| dio3dCbusyMarks | 2497534 |
| dio3dTxBlockedCycles | 1279151 |
| averageDio3dTransitCycles_DAT | 16.091 |
| maxDio3dTransitCycles_DAT | 10505 |
| sllcTransactions | 1075994 |
| sllcFlitsIn_REQ | 214713 |
| sllcFlitsIn_SNP | 214637 |
| sllcFlitsIn_RSP | 429350 |
| sllcFlitsIn_DAT | 869047 |
| sllcPldUtil | 0.1805 |
| sllcTxBlockedCycles | 158811 |
| averageSllcTransitCycles_REQ | 19.006 |
| averageSllcTransitCycles_RSP | 19.004 |
| averageSllcTransitCycles_DAT | 32.029 |
| maxSllcTransitCycles_DAT | 27940 |
| ringHops | 0 |
| topFlitInjections | 4667535 |
| topFlitEjections | 4667562 |
| topEjectFailures | 2640 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 17 |
| topEtagHits | 32 |
| topHighwayValidUtilAvg | 0.0598 |
| die0_EjectFailures | 1063504 |
| die7_EjectFailures | 1275697 |
| botEjectFailures | 2339201 |
| botDetourFlits | 107024 |
| botL1SwapEntries | 20112 |
| botL2SwapEntries | 16749 |
| botItagIssued | 9163 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.097 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 174.0 | 2245.186 | 11864.0 | 13364.0 | 17780.0 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.735 | 48.4 | 85.6 | 224.4 |
| s2_coc_fwd_ns | 849602 | 0.0 | 3.6 | 9.387 | 45.6 | 163.2 | 977.6 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.34 | 21.76 | 40.44 | 47.34 | 53.74 |
| s5_ha_mem_ns | 850941 | 9.45 | 5404.32 | 5627.323 | 13201.1 | 14498.25 | 16417.01 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.97 | 74.75 | 589.947 | 4104.43 | 7075.21 | 17281.66 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.7 | 304.028 | 2019.16 | 5875.29 | 17275.26 |
| s6a_local_ns | 638943 | 6.12 | 25.34 | 180.225 | 591.42 | 4682.45 | 12612.6 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 31.14 | 519.447 | 3973.73 | 6857.71 | 16935.21 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.6 | 39.64 | 139.782 | 575.78 | 2156.48 | 16256.42 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 17.929 | 13.34 | 110.64 | 15534.64 |
| s6a_remote_ns | 211998 | 26.14 | 84.68 | 677.158 | 4615.04 | 7715.75 | 17275.26 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.108 | 4.8 | 6.8 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.683 | 3.6 | 4.0 | 7.6 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.698 | 12.8 | 17.2 | 144.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 252.03 | 178.45 | 29.3 | 53.03 |
| 2000 | 2280 | 349.64 | 164.84 | 28.88 | 54.67 |
| 4000 | 168860 | 518.24 | 314.08 | 133.41 | 346.64 |
| 6000 | 201990 | 951.89 | 3236.41 | 410.02 | 2855.82 |
| 8000 | 150410 | 3784.1 | 7911.85 | 438.9 | 3658.72 |
| 10000 | 193218 | 4680.64 | 8496.93 | 400.24 | 3134.92 |
| 12000 | 129972 | 1201.72 | 9360.59 | 75.75 | 79.35 |
| 14000 | 3611 | 14.1 | 9106.1 | 23.5 | 43.04 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 139 | 2252 | 2826.08 | 17275.26 |
| 7 | 136 | 2252 | 1323.46 | 17268.52 |
| 7 | 137 | 2252 | 1007.32 | 17158.92 |
| 7 | 140 | 2322 | 1966.12 | 17157.7 |
| 7 | 125 | 2252 | 1091.76 | 17075.52 |
| 7 | 138 | 2252 | 1680.45 | 16967.1 |
| 7 | 124 | 2252 | 2263.33 | 16948.16 |
| 7 | 127 | 2252 | 1064.02 | 16849.35 |
| 7 | 128 | 2252 | 1176.91 | 16840.36 |
| 7 | 118 | 2252 | 1490.39 | 16783.64 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 18 | 128104 | 635 | 168234 | 207711 |
| 7 | 16 | 127911 | 984 | 159722 | 249460 |
| 0 | 12 | 125352 | 1642 | 172812 | 267722 |
| 0 | 11 | 120412 | 958 | 166780 | 131031 |
| 0 | 21 | 107969 | 322 | 199469 | 269067 |
| 7 | 12 | 101206 | 1007 | 116888 | 286977 |
| 0 | 8 | 95844 | 1008 | 212404 | 133041 |
| 7 | 11 | 89257 | 725 | 137732 | 142185 |
| 0 | 4 | 88342 | 611 | 172663 | 115007 |
| 0 | 7 | 87524 | 834 | 177215 | 116428 |

