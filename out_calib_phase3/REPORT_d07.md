# SoC Paired Calibration Report: d07

## ESL Log Coverage

| Log Kind | Files |
| --- | ---: |
| coc | 96 |
| dio3d | 96 |
| hbmc | 376 |
| l2 | 190 |
| sllc | 56 |

## Cross-Simulator Counters

- Total simulated ns: Moon 13528.0 ns vs ESL 14224.4 ns (exit cycle 35561 @ 2.5 GHz, diff 4.9%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=435/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 469/1117930/22106/22098 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 631/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/22098 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.424 / 22.8

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 5368.08 |
| READ_NO_SNP | 1800 |
| READ_ONCE | 1564 |
| Total_delay_req_cnt_in_PQ | 520 |
| WRITE_NO_SNP_FULL | 737880 |
| bypass_bw | 6979.8 |
| coalesce_fail | 1040 |
| coalesce_rate | 122.7 |
| coalesce_succ | 5688 |
| hint_bypass | 1475760 |
| input_req_bank0 | 1160 |
| input_req_bank1 | 2204 |
| interval_bypass_bw | 6979.8 |
| interval_rx_Wr_bw | 6979.8 |
| rx_128B_Rd_req | 1440 |
| rx_256B_Wr_req | 737280 |
| rx_64B_Rd_req | 1924 |
| rx_64B_Wr_req | 600 |
| rx_Wr_bw | 6979.8 |
| rx_coalescable_req | 3364 |
| rx_dat_subchl_0 | 1473613 |
| rx_dat_subchl_1 | 1473479 |
| rx_req | 741244 |
| rx_req_subchl_0 | 741244 |
| rx_rsp_subchl_0 | 368968 |
| rx_rsp_subchl_1 | 368912 |
| send_rsp_no_credit | 4 |
| total_input_req | 3364 |
| total_processed_req_cnt | 520 |
| total_req | 3364 |
| tx_dat_subchl_0 | 1473603 |
| tx_dat_subchl_1 | 1473466 |
| tx_req_subchl_0 | 369227 |
| tx_rsp_subchl_0 | 738139 |
| tx_rsp_subchl_1 | 261 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 4423805 |
| pipeBufTxFlitCnt | 4423700 |
| rxBufRxFlitCnt | 4423869 |
| rxBufTxFlitCnt | 4423805 |
| txBufRxFlitCnt | 4423700 |
| txBufTxFlitCnt | 4423676 |

### hbmc

| Metric | Sum |
| --- | ---: |
| Active_cnt | 15914 |
| Asref_Block_Read_cnt | 140 |
| Bank_slot_Backpress_Level | 2256 |
| Cmd_Met_Asref_cnt | 868 |
| Gbuf_write | 128 |
| Pd_Block_Read_cnt | 136 |
| Read_cnt | 92 |
| Read_with_AP | 24 |
| Row_hit | 111322 |
| Row_hit_ratio | 330.77 |
| Row_miss | 15914 |
| Row_miss_ratio | 45.23 |
| Same_row_mask_read_cnt | 3 |
| Same_row_mask_write_cnt | 1124 |
| Total_Gbuf_read | 45 |
| Total_Gbuf_write | 15890 |
| Total_RW_switch_cnt | 376 |
| Total_access | 15935 |
| Total_act_cnt | 15914 |
| Total_bg_switch_cnt | 106893 |
| Total_cmd_valid | 15935 |
| Total_read_cnt | 92 |
| Total_read_with_AP | 24 |
| Total_row_hit | 111322 |
| Total_row_hit_ratio | 330.77 |
| Total_row_miss | 15914 |
| Total_row_miss_ratio | 45.23 |
| Total_write_cnt | 111230 |
| Total_write_with_AP | 15890 |
| Write_cnt | 111230 |
| Write_with_AP | 15890 |
| inhere_latency | 18800 |
| int_cmd2dfi_average_latency | 1037.01 |
| max_latency | 1968.77 |
| min_latency | 1642.51 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 393289 |
| Interval_Rx_ha_snp_cnt | 47727 |
| Interval_Tx_ha_dat_cnt | 47493 |
| Interval_Tx_ha_wrrsp_cnt | 393281 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 393448 |
| Total_Rx_ha_dat_cnt | 5609273 |
| Total_Rx_ha_snp_cnt | 123363 |
| Total_Tx_ha_dat_cnt | 121270 |
| Total_Tx_ha_rdrsp_cnt | 1298 |
| Total_Tx_ha_wrrsp_cnt | 5608122 |
| Total_Tx_noc_dat_cnt | 1298 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 5609269 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 1718918 |
| Cycle_CHI_Flit | 859752 |
| Cycle_DAT_Flit | 32836 |
| Cycle_REQ_Flit | 188393 |
| Cycle_RSP_Flit | 450131 |
| Cycle_SNP_Flit | 188392 |
| DAT_Flit | 65450 |
| Period_CHI_LAT | 1990.8 |
| Period_DAT_LAT | 1996.89 |
| Period_IN_CHI_BW | 509.37 |
| Period_IN_DAT_BW | 459.84 |
| Period_IN_RSP_BW | 49.5 |
| Period_OUT_CHI_BW | 594.68 |
| Period_OUT_DAT_BW | 530.88 |
| Period_OUT_REQ_BW | 0.09 |
| Period_OUT_RSP_BW | 63.67 |
| Period_REQ_LAT | 36 |
| Period_RSP_LAT | 1984.57 |
| REQ_Flit | 376785 |
| RSP_Flit | 899899 |
| SNP_Flit | 376784 |
| Total_CHI_LAT | 1921.94 |
| Total_DAT_LAT | 2011.02 |
| Total_IN_CHI_BW | 944.35 |
| Total_IN_DAT_BW | 158.32 |
| Total_IN_REQ_BW | 254.19 |
| Total_IN_RSP_BW | 277.66 |
| Total_IN_SNP_BW | 254.12 |
| Total_OUT_CHI_BW | 944.35 |
| Total_OUT_DAT_BW | 158.32 |
| Total_OUT_REQ_BW | 254.19 |
| Total_OUT_RSP_BW | 277.66 |
| Total_OUT_SNP_BW | 254.12 |
| Total_REQ_LAT | 1917.74 |
| Total_RSP_LAT | 1919.15 |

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

# MoonSim Calibration Baseline: d07

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 13528.0 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 741244 |
| stimResponses | 741244 |
| cocReadsIn | 3364 |
| cocReadsOut | 435 |
| cocWritesIn | 737880 |
| cocWritesOut | 737880 |
| cocReadBytesIn | 307456 |
| cocWriteBytesIn | 188782080 |
| cocAvgReadResidencyNs | 452.471 |
| cocAvgWriteResidencyNs | 2.04 |
| cocCoalesceSucc | 2929 |
| cocCoalesceFail | 1074 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38705 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1074 |
| haReadsIn | 469 |
| haWritesIn | 1117930 |
| haTagHit | 631 |
| haTagMiss | 737718 |
| haEvictions | 22106 |
| haDirtyWritebacks | 22098 |
| haL2bRdBytes | 5695168 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3584 |
| haDmcWrBytes | 5656512 |
| haHbmRdReqs | 44 |
| haHbmWrReqs | 22098 |
| haHbmRdBytes | 3584 |
| haHbmWrBytes | 5656512 |
| haHbmRowHit | 164528 |
| haHbmRowMiss | 12350 |
| haHbmRowConflict | 0 |
| haHbmAct | 12359 |
| haHbmPre | 13 |
| haHbmRd | 112 |
| haHbmWr | 176766 |
| haHbmRef | 60355 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 140.201 |
| haHbmAvgWriteLatencyNs | 44.16 |
| haHbmDataCycles | 176878 |
| haHbmActiveCycles | 958211 |
| haHbmEfficiency | 0.1846 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 111 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 6218 |
| haHbmTdmWakeStallCycles | 493483 |
| haHbmReadLatencyCount | 44 |
| haHbmMaxReadLatencyNs | 243.791 |
| haRxFull | 45726 |
| haPqFull | 65717 |
| haLockFull | 1085209 |
| haMergeFull | 723203 |
| haLockConflicts | 2996 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 388.557 |
| haAvgWriteLatencyNs | 327.748 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3313052 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771288 |
| sllcFlitsIn_REQ | 190020 |
| sllcFlitsIn_SNP | 190064 |
| sllcFlitsIn_RSP | 380084 |
| sllcFlitsIn_DAT | 44387 |
| sllcPldUtil | 0.0576 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.065 |
| maxSllcTransitCycles_DAT | 24 |
| ringHops | 0 |
| topFlitInjections | 4433643 |
| topFlitEjections | 4433648 |
| topEjectFailures | 5808 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 10 |
| topHighwayValidUtilAvg | 0.1144 |
| die0_EjectFailures | 3279 |
| die7_EjectFailures | 3012 |
| botEjectFailures | 6291 |
| botDetourFlits | 64168 |
| botL1SwapEntries | 62 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1244 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.424 | 22.8 | 46.0 | 1854.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739971 | 0.0 | 2.0 | 2.705 | 2.4 | 5.2 | 1378.4 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.808 | 40.48 | 47.4 | 52.25 |
| s5_ha_mem_ns | 741244 | 9.45 | 338.05 | 350.34 | 730.03 | 928.52 | 1601.28 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.24 | 35.585 | 61.27 | 85.62 | 100.97 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.64 | 23.634 | 43.12 | 50.14 | 94.17 |
| s6a_local_ns | 740974 | 6.12 | 23.64 | 23.622 | 43.12 | 50.12 | 57.84 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.407 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.488 | 51.91 | 55.28 | 55.28 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.52 | 51.4 | 56.461 | 81.37 | 94.17 | 94.17 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.031 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.736 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.53 | 287.08 | 28.98 | 54.54 |
| 4000 | 178865 | 17.13 | 155.15 | 23.53 | 43.08 |
| 6000 | 180816 | 15.39 | 284.78 | 23.59 | 43.1 |
| 8000 | 180003 | 14.81 | 408.72 | 23.65 | 43.14 |
| 10000 | 180000 | 14.79 | 533.16 | 23.68 | 43.14 |
| 12000 | 18559 | 14.81 | 542.35 | 23.58 | 43.13 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 84.35 | 94.17 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 7 | 94 | 63 | 41.48 | 80.3 |
| 0 | 47 | 70 | 32.71 | 78.01 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 0 | 6 | 280 | 33.72 | 54.87 |
| 7 | 187 | 200 | 35.1 | 54.24 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 13 | 264 | 0 | 0 | 231455 |
| 7 | 19 | 234 | 2 | 33 | 230325 |
| 0 | 25 | 228 | 0 | 0 | 234424 |
| 7 | 15 | 227 | 0 | 0 | 234186 |
| 0 | 22 | 226 | 1 | 23 | 222822 |
| 0 | 17 | 218 | 0 | 0 | 233243 |
| 0 | 23 | 214 | 1 | 11 | 222698 |
| 7 | 23 | 211 | 2 | 13 | 233715 |
| 0 | 21 | 208 | 1 | 21 | 234256 |
| 0 | 14 | 208 | 0 | 0 | 221898 |

