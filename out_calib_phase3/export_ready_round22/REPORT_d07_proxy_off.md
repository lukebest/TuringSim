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

- Total simulated ns: Moon 60000.0 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 321.82%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=425/737871
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 425/737871/0/0 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 350/137992 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 35/0 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.647 / 22.8

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 5368.08 |
| READ_NO_SNP | 1800 |
| READ_ONCE | 1564 |
| Total_delay_req_cnt_in_PQ | 520 |
| WRITE_NO_SNP_FULL | 737880 |
| bypass_bw | 6983.7 |
| coalesce_fail | 1040 |
| coalesce_rate | 122.7 |
| coalesce_succ | 5688 |
| hint_bypass | 1475760 |
| input_req_bank0 | 1160 |
| input_req_bank1 | 2204 |
| interval_bypass_bw | 6983.2 |
| interval_rx_Wr_bw | 6983.2 |
| rx_128B_Rd_req | 1440 |
| rx_256B_Wr_req | 737280 |
| rx_64B_Rd_req | 1924 |
| rx_64B_Wr_req | 600 |
| rx_Wr_bw | 6983.7 |
| rx_coalescable_req | 3364 |
| rx_dat_subchl_0 | 1473234 |
| rx_dat_subchl_1 | 1473135 |
| rx_req | 741244 |
| rx_req_subchl_0 | 741244 |
| rx_rsp_subchl_0 | 368968 |
| rx_rsp_subchl_1 | 368912 |
| send_rsp_no_credit | 4 |
| total_input_req | 3364 |
| total_processed_req_cnt | 520 |
| total_req | 3364 |
| tx_dat_subchl_0 | 1473221 |
| tx_dat_subchl_1 | 1473124 |
| tx_req_subchl_0 | 369227 |
| tx_rsp_subchl_0 | 738139 |
| tx_rsp_subchl_1 | 261 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 4423082 |
| pipeBufTxFlitCnt | 4422965 |
| rxBufRxFlitCnt | 4423147 |
| rxBufTxFlitCnt | 4423082 |
| txBufRxFlitCnt | 4422965 |
| txBufTxFlitCnt | 4422941 |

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
| Total_bg_switch_cnt | 107003 |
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
| int_cmd2dfi_average_latency | 1038.57 |
| max_latency | 1969.39 |
| min_latency | 1646.25 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_dat_cnt | 394512 |
| Interval_Rx_ha_snp_cnt | 47757 |
| Interval_Tx_ha_dat_cnt | 47544 |
| Interval_Tx_ha_wrrsp_cnt | 394595 |
| Interval_wr_dat_fifo_ready_for_ha_cnt | 394647 |
| Total_Rx_ha_dat_cnt | 5607232 |
| Total_Rx_ha_snp_cnt | 123385 |
| Total_Tx_ha_dat_cnt | 121309 |
| Total_Tx_ha_rdrsp_cnt | 1298 |
| Total_Tx_ha_wrrsp_cnt | 5606226 |
| Total_Tx_noc_dat_cnt | 1298 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 5607232 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 1718606 |
| Cycle_CHI_Flit | 859597 |
| Cycle_DAT_Flit | 32820 |
| Cycle_REQ_Flit | 188392 |
| Cycle_RSP_Flit | 449993 |
| Cycle_SNP_Flit | 188392 |
| DAT_Flit | 65422 |
| Period_CHI_LAT | 1991.02 |
| Period_DAT_LAT | 1996.72 |
| Period_IN_CHI_BW | 505.01 |
| Period_IN_DAT_BW | 456 |
| Period_IN_RSP_BW | 48.99 |
| Period_OUT_CHI_BW | 589.3 |
| Period_OUT_DAT_BW | 525.76 |
| Period_OUT_RSP_BW | 63.49 |
| Period_RSP_LAT | 1985.26 |
| REQ_Flit | 376784 |
| RSP_Flit | 899616 |
| SNP_Flit | 376784 |
| Total_CHI_LAT | 1921.89 |
| Total_DAT_LAT | 2010.76 |
| Total_IN_CHI_BW | 944.25 |
| Total_IN_DAT_BW | 158.33 |
| Total_IN_REQ_BW | 254.19 |
| Total_IN_RSP_BW | 277.56 |
| Total_IN_SNP_BW | 254.12 |
| Total_OUT_CHI_BW | 944.25 |
| Total_OUT_DAT_BW | 158.33 |
| Total_OUT_REQ_BW | 254.19 |
| Total_OUT_RSP_BW | 277.56 |
| Total_OUT_SNP_BW | 254.12 |
| Total_REQ_LAT | 1917.77 |
| Total_RSP_LAT | 1919.13 |
| Total_SNP_LAT | 1917.63 |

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
| simulatedNs | 60000.0 |
| drained | 0 |
| inFlightAtEnd | 33331 |
| leakedFlits | 16348 |
| stimInjected | 741244 |
| stimResponses | 740801 |
| cocReadsIn | 3364 |
| cocReadsOut | 425 |
| cocWritesIn | 737880 |
| cocWritesOut | 737871 |
| cocReadBytesIn | 307456 |
| cocWriteBytesIn | 188782080 |
| cocAvgReadResidencyNs | 576.225 |
| cocAvgWriteResidencyNs | 2.038 |
| cocCoalesceSucc | 2869 |
| cocCoalesceFail | 1083 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38674 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1004 |
| haReadsIn | 425 |
| haWritesIn | 737871 |
| haTagHit | 350 |
| haTagMiss | 137992 |
| haEvictions | 0 |
| haDirtyWritebacks | 0 |
| haL2bRdBytes | 34816 |
| haL2bWrBytes | 35319232 |
| haDmcRdBytes | 3008 |
| haDmcWrBytes | 0 |
| haHbmRdReqs | 35 |
| haHbmWrReqs | 0 |
| haHbmRdBytes | 3008 |
| haHbmWrBytes | 0 |
| haHbmRowHit | 69 |
| haHbmRowMiss | 25 |
| haHbmRowConflict | 0 |
| haHbmAct | 25 |
| haHbmPre | 0 |
| haHbmRd | 94 |
| haHbmWr | 0 |
| haHbmRef | 509 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 136.686 |
| haHbmAvgWriteLatencyNs | 0.0 |
| haHbmDataCycles | 94 |
| haHbmActiveCycles | 2407 |
| haHbmEfficiency | 0.0391 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 0 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 22 |
| haHbmTdmWakeStallCycles | 1482 |
| haHbmReadLatencyCount | 35 |
| haHbmMaxReadLatencyNs | 253.163 |
| haRxFull | 587894 |
| haPqFull | 1158421 |
| haLockFull | 1987745 |
| haMergeFull | 146301 |
| haLockConflicts | 3160 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 396.094 |
| haAvgWriteLatencyNs | 1198.434 |
| dio3dTransactions | 1451036 |
| dio3dFlitsIn_REQ | 369155 |
| dio3dFlitsIn_SNP | 369141 |
| dio3dFlitsIn_DAT | 1175384 |
| dio3dCbusyMarks | 1314581 |
| dio3dTxBlockedCycles | 18138214 |
| averageDio3dTransitCycles_DAT | 32.704 |
| maxDio3dTransitCycles_DAT | 32422 |
| sllcTransactions | 685767 |
| sllcFlitsIn_REQ | 184536 |
| sllcFlitsIn_SNP | 184693 |
| sllcFlitsIn_RSP | 91145 |
| sllcFlitsIn_DAT | 900315 |
| sllcPldUtil | 0.0806 |
| sllcTxBlockedCycles | 1623353 |
| averageSllcTransitCycles_REQ | 19.12 |
| averageSllcTransitCycles_RSP | 19.092 |
| averageSllcTransitCycles_DAT | 31.855 |
| maxSllcTransitCycles_DAT | 4938 |
| ringHops | 0 |
| topFlitInjections | 4433006 |
| topFlitEjections | 4433006 |
| topEjectFailures | 6104 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 10 |
| topHighwayValidUtilAvg | 0.0258 |
| die0_EjectFailures | 19124216 |
| die7_EjectFailures | 15652055 |
| botEjectFailures | 34776271 |
| botDetourFlits | 43953 |
| botL1SwapEntries | 21071 |
| botL2SwapEntries | 596446 |
| botItagIssued | 3401 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1192 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 740801 | 6.0 | 14.8 | 17.647 | 22.8 | 44.8 | 5691.2 |
| s1_top_fwd_ns | 740801 | 2.0 | 6.4 | 6.7 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739698 | 0.0 | 2.0 | 2.753 | 2.4 | 4.8 | 1795.2 |
| s3_3dio_fwd_ns | 740801 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 740801 | 4.45 | 48.62 | 47.514 | 90.1 | 102.83 | 151.84 |
| s5_ha_mem_ns | 52425 | 9.45 | 172.36 | 236.197 | 685.55 | 1634.64 | 15554.66 |
| s6_bot_3dio_coc_ret_ns | 2930 | 10.99 | 52.19 | 67.282 | 103.59 | 362.78 | 4196.64 |
| s6a_bot_ret_ns | 52425 | 6.12 | 23.49 | 25.094 | 46.52 | 72.41 | 4191.44 |
| s6a_local_ns | 50771 | 6.12 | 23.19 | 23.075 | 42.92 | 49.31 | 63.51 |
| s6a_rem_ha_to_sllc_ns | 1654 | 5.0 | 16.13 | 29.91 | 49.48 | 303.02 | 4067.14 |
| s6a_rem_sllc_to_3dio_ns | 1654 | 5.58 | 32.52 | 46.179 | 55.89 | 317.18 | 1916.36 |
| s6a_rem_sllc_transit_ns | 1654 | 10.56 | 10.57 | 10.975 | 15.01 | 16.12 | 17.79 |
| s6a_remote_ns | 1654 | 23.94 | 63.57 | 87.063 | 151.91 | 402.87 | 4191.44 |
| s6b_3dio_ret_ns | 421389 | 4.0 | 4.0 | 4.019 | 4.0 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 2930 | 0.8 | 2.8 | 2.745 | 4.8 | 5.2 | 7.6 |
| s7_top_ret_ns | 740801 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 332.43 | 214.31 | 48.73 | 90.12 |
| 2000 | 2211 | 612.65 | 286.11 | 52.81 | 90.08 |
| 4000 | 178865 | 17.13 | 229.04 | 23.0 | 42.9 |
| 6000 | 180566 | 15.79 | 1468.54 | 159.38 | 354.99 |
| 8000 | 180000 | 14.8 | 0.0 | 0.0 | 0.0 |
| 10000 | 180000 | 14.79 | 0.0 | 0.0 | 0.0 |
| 12000 | 18559 | 14.81 | 0.0 | 0.0 | 0.0 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 107 | 290 | 124.92 | 4191.44 |
| 0 | 47 | 60 | 402.69 | 1956.94 |
| 0 | 63 | 180 | 69.39 | 354.99 |
| 0 | 92 | 34 | 82.57 | 119.31 |
| 7 | 135 | 120 | 53.71 | 101.27 |
| 7 | 177 | 120 | 53.65 | 100.93 |
| 0 | 82 | 120 | 47.3 | 92.65 |
| 0 | 77 | 360 | 45.94 | 90.31 |
| 7 | 140 | 120 | 44.53 | 87.51 |
| 7 | 94 | 86 | 47.04 | 86.98 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 19 | 2163412 | 92 | 1143800 | 142997 |
| 0 | 24 | 2153350 | 1559 | 1139406 | 114751 |
| 0 | 22 | 2103483 | 223 | 1109774 | 148806 |
| 7 | 24 | 2088743 | 307 | 1119861 | 154150 |
| 0 | 15 | 2088639 | 252 | 1083478 | 151773 |
| 0 | 19 | 1980912 | 232 | 1108242 | 149211 |
| 0 | 17 | 1913865 | 166 | 1074847 | 159893 |
| 0 | 13 | 1824651 | 818 | 1099420 | 459009 |
| 7 | 20 | 1423031 | 313 | 1439102 | 151229 |
| 7 | 13 | 1335229 | 1057 | 1016306 | 513631 |

