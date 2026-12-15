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

- Total simulated ns: Moon 21857.2 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 53.66%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=547/737880
- Moon ring hops: 162797562 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 581/1106844/0/0 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 746/737715 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 41/0 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/737916 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 2048.726 / 7170.8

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
| simulatedNs | 21857.2 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 741244 |
| stimResponses | 741244 |
| cocReadsIn | 3364 |
| cocReadsOut | 547 |
| cocWritesIn | 737880 |
| cocWritesOut | 737880 |
| cocReadBytesIn | 307456 |
| cocWriteBytesIn | 188782080 |
| cocAvgReadResidencyNs | 511.562 |
| cocAvgWriteResidencyNs | 10.902 |
| cocCoalesceSucc | 2817 |
| cocCoalesceFail | 1224 |
| cocSchdBufFull | 713019 |
| cocLockTableFull | 659337 |
| cocTxReqBufFull | 25076 |
| cocIoStallCycles | 509800 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 210012 |
| cocBypassSchdFull | 46527 |
| cocReschedules | 450549 |
| haReadsIn | 581 |
| haWritesIn | 1106844 |
| haTagHit | 746 |
| haTagMiss | 737715 |
| haEvictions | 0 |
| haDirtyWritebacks | 0 |
| haL2bRdBytes | 46016 |
| haL2bWrBytes | 188787520 |
| haDmcRdBytes | 3392 |
| haDmcWrBytes | 0 |
| haHbmRdReqs | 41 |
| haHbmWrReqs | 0 |
| haHbmRdBytes | 3392 |
| haHbmWrBytes | 0 |
| haHbmRowHit | 91 |
| haHbmRowMiss | 15 |
| haHbmRowConflict | 0 |
| haHbmAct | 15 |
| haHbmPre | 0 |
| haHbmRd | 106 |
| haHbmWr | 0 |
| haHbmRef | 609 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 129.042 |
| haHbmAvgWriteLatencyNs | 0.0 |
| haRxFull | 4426205 |
| haPqFull | 52146 |
| haLockFull | 1263135 |
| haMergeFull | 675969 |
| haLockConflicts | 3045 |
| haTxDatLimitStallCycles | 0 |
| haAvgReadLatencyNs | 309.896 |
| haAvgWriteLatencyNs | 735.218 |
| dio3dTransactions | 2215247 |
| dio3dFlitsIn_REQ | 369218 |
| dio3dFlitsIn_SNP | 369209 |
| dio3dFlitsIn_DAT | 2950492 |
| dio3dCbusyMarks | 2945112 |
| dio3dTxBlockedCycles | 862806 |
| averageDio3dTransitCycles_DAT | 11.44 |
| maxDio3dTransitCycles_DAT | 1365 |
| sllcTransactions | 1107028 |
| sllcFlitsIn_REQ | 184495 |
| sllcFlitsIn_SNP | 184503 |
| sllcFlitsIn_RSP | 369032 |
| sllcFlitsIn_DAT | 1474930 |
| sllcPldUtil | 0.356 |
| sllcTxBlockedCycles | 45566 |
| averageSllcTransitCycles_REQ | 19.272 |
| averageSllcTransitCycles_RSP | 19.066 |
| averageSllcTransitCycles_DAT | 21.555 |
| maxSllcTransitCycles_DAT | 197 |
| ringHops | 162797562 |
| topFlitInjections | 4429224 |
| topFlitEjections | 4433648 |
| topEjectFailures | 750566 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 2419 |
| topEtagHits | 2787 |
| topHighwayValidUtilAvg | 0.1181 |
| die0_EjectFailures | 880022 |
| die7_EjectFailures | 1184258 |
| botEjectFailures | 2064280 |
| botDetourFlits | 73902 |
| botL1SwapEntries | 25075 |
| botL2SwapEntries | 14031 |
| botItagIssued | 6320 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1508 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 1026.8 | 2048.726 | 7170.8 | 8482.0 | 10225.2 |
| s1_top_fwd_ns | 741244 | 2.0 | 993.6 | 2022.115 | 7133.2 | 8453.2 | 9930.4 |
| s2_coc_fwd_ns | 740032 | 0.0 | 3.6 | 22.771 | 13.2 | 650.0 | 6436.8 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 8.513 | 7.6 | 118.0 | 4195.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 113.71 | 388.507 | 1680.78 | 2671.3 | 11018.38 |
| s5_ha_mem_ns | 741244 | 9.45 | 101.19 | 240.091 | 792.86 | 1372.76 | 2952.91 |
| s6_bot_3dio_coc_ret_ns | 3364 | 11.02 | 34.14 | 36.299 | 62.43 | 89.27 | 217.77 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.56 | 23.56 | 43.07 | 50.06 | 212.57 |
| s6a_local_ns | 740983 | 6.12 | 23.56 | 23.548 | 43.06 | 49.88 | 179.39 |
| s6a_rem_ha_to_sllc_ns | 261 | 5.0 | 15.56 | 18.796 | 37.25 | 37.81 | 37.81 |
| s6a_rem_sllc_to_3dio_ns | 261 | 5.66 | 32.53 | 29.556 | 56.25 | 59.83 | 168.65 |
| s6a_rem_sllc_transit_ns | 261 | 10.56 | 10.57 | 10.818 | 11.68 | 15.57 | 15.57 |
| s6a_remote_ns | 261 | 31.78 | 51.4 | 59.17 | 98.01 | 112.1 | 212.57 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.024 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.4 | 2.654 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 8.4 | 13.436 | 45.2 | 95.6 | 164.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 318.68 | 245.05 | 29.35 | 53.08 |
| 2000 | 2401 | 515.26 | 274.2 | 30.17 | 55.86 |
| 4000 | 178865 | 18.69 | 195.38 | 23.54 | 43.06 |
| 6000 | 180817 | 1331.62 | 170.75 | 23.57 | 43.06 |
| 8000 | 180002 | 3556.95 | 249.33 | 23.53 | 43.06 |
| 10000 | 180000 | 3244.0 | 331.23 | 23.51 | 43.05 |
| 12000 | 18559 | 2633.59 | 368.58 | 23.5 | 43.06 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 112.87 | 212.57 |
| 0 | 81 | 225 | 36.35 | 179.39 |
| 0 | 1 | 61 | 25.19 | 87.01 |
| 7 | 94 | 63 | 42.41 | 81.27 |
| 7 | 177 | 70 | 37.16 | 80.82 |
| 0 | 47 | 70 | 31.79 | 75.92 |
| 7 | 135 | 70 | 35.24 | 68.19 |
| 7 | 156 | 70 | 29.83 | 62.05 |
| 0 | 79 | 210 | 28.49 | 58.76 |
| 7 | 140 | 70 | 28.25 | 56.77 |

## Address Routing Sample

| Addr | Die | Sub-Ch | HA ID | Partition | Count |
| --- | ---: | --- | ---: | ---: | ---: |
| 0x15000000 | 1 | REQ | 82 | 13 | 10 |
| 0x15400000 | 1 | REQ | 135 | 6 | 10 |
| 0x15800000 | 1 | REQ | 177 | 13 | 10 |
| 0x2100000 | 1 | REQ | 42 | 7 | 1 |
| 0x2103ec0 | 0 | REQ | 183 | 15 | 2 |
| 0x2103f00 | 0 | REQ | 183 | 15 | 2 |
| 0x2103f40 | 0 | REQ | 183 | 15 | 2 |
| 0x2103f80 | 0 | REQ | 183 | 15 | 2 |
| 0x2104000 | 1 | REQ | 72 | 12 | 1 |
| 0x2107ec0 | 1 | REQ | 119 | 4 | 1 |
| 0x2107f00 | 1 | REQ | 119 | 4 | 1 |
| 0x2107f40 | 1 | REQ | 119 | 4 | 1 |
| 0x2107f80 | 1 | REQ | 119 | 4 | 1 |
| 0x2108000 | 1 | REQ | 76 | 12 | 1 |
| 0x210bec0 | 1 | REQ | 123 | 4 | 1 |
| 0x210bf00 | 1 | REQ | 123 | 4 | 1 |
| 0x210bf40 | 1 | REQ | 123 | 4 | 1 |
| 0x210bf80 | 1 | REQ | 123 | 4 | 1 |
| 0x210c000 | 1 | REQ | 12 | 2 | 1 |
| 0x210fec0 | 0 | REQ | 153 | 9 | 2 |
| 0x210ff00 | 0 | REQ | 153 | 9 | 2 |
| 0x210ff40 | 0 | REQ | 153 | 9 | 2 |
| 0x210ff80 | 0 | REQ | 153 | 9 | 2 |
| 0x2110000 | 1 | REQ | 68 | 11 | 1 |
| 0x2113ec0 | 1 | REQ | 115 | 3 | 1 |

