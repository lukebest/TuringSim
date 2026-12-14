# SoC Paired Calibration Report: bl00_full

## ESL Log Coverage

| Log Kind | Files |
| --- | ---: |
| coc | 96 |
| dio3d | 96 |
| ha | 564 |
| hbmc | 376 |
| l2 | 190 |
| ring_debug | 1297 |
| sllc | 56 |

## Cross-Simulator Counters

- Moon ring hops: 156799240 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads: 1008809 vs ESL HA req/rsp seen (cached): 1062069/5404293 (plain=531006, snp=531063, retry=3238092)
- Moon L2 hit/miss: 917459/92550 vs ESL L2 hit/miss (cached): 10904/0
- Moon HBM reads: 92190 vs ESL DRAM cmds: READ=92201
- Routing channel check [reused_from_cache]: 92790/92790 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 4139.105 / 11093.6

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| Population_Variance | 83889.94 |
| READ_NO_SNP | 1015920 |
| READ_ONCE | 1800 |
| Total_delay_req_cnt_in_PQ | 924608 |
| WRITE_NO_SNP_FULL | 1200 |
| bypass_bw | 8 |
| coalesce_fail | 4074050 |
| coalesce_rate | 1.24 |
| coalesce_succ | 6580 |
| doze_bypass | 516 |
| full | 1054227 |
| hint_bypass | 173016 |
| input_req_bank0 | 1019885 |
| input_req_bank1 | 1020430 |
| interval_bypass_bw | 8 |
| interval_input_req_bw | 533.2 |
| interval_rx_Rd_bw | 359.3 |
| rd_miss_or_uc | 2215290 |
| rsc_cnfl_bypass | 9028 |
| rx_128B_Rd_req | 1440 |
| rx_256B_Rd_req | 1013760 |
| rx_64B_Rd_req | 2520 |
| rx_64B_Wr_req | 1200 |
| rx_Rd_bw | 359.2 |
| rx_coalescable_req | 1017720 |

### dio3d

| Metric | Sum |
| --- | ---: |
| pipeBufRxFlitCnt | 5998540 |
| pipeBufTxFlitCnt | 5998540 |
| rxBufRxFlitCnt | 5998540 |
| rxBufTxFlitCnt | 5998540 |
| txBufRxFlitCnt | 5998540 |
| txBufTxFlitCnt | 5998540 |

### hbmc

| Metric | Sum |
| --- | ---: |
| Active_cnt | 92185 |
| Bank0_FuncPbr | 1446 |
| Bank10_FuncPbr | 1134 |
| Bank11_FuncPbr | 1132 |
| Bank12_FuncPbr | 1131 |
| Bank13_FuncPbr | 1130 |
| Bank14_FuncPbr | 1130 |
| Bank15_FuncPbr | 1130 |
| Bank16_FuncPbr | 1130 |
| Bank17_FuncPbr | 1130 |
| Bank18_FuncPbr | 1130 |
| Bank19_FuncPbr | 1130 |
| Bank1_FuncPbr | 1413 |
| Bank20_FuncPbr | 1130 |
| Bank21_FuncPbr | 1130 |
| Bank22_FuncPbr | 1130 |
| Bank23_FuncPbr | 1130 |
| Bank24_FuncPbr | 1130 |
| Bank25_FuncPbr | 1130 |
| Bank26_FuncPbr | 1130 |
| Bank27_FuncPbr | 1130 |
| Bank28_FuncPbr | 1130 |
| Bank29_FuncPbr | 1130 |
| Bank2_FuncPbr | 1377 |
| Bank30_FuncPbr | 1130 |

### l2

| Metric | Sum |
| --- | ---: |
| Interval_Rx_ha_snp_cnt | 40661 |
| Interval_Tx_ha_rdrsp_cnt | 42875 |
| Interval_Tx_noc_dat_cnt | 42875 |
| Total_Rx_ha_dat_cnt | 739856 |
| Total_Rx_ha_snp_cnt | 7373899 |
| Total_Tx_ha_rdrsp_cnt | 7373869 |
| Total_Tx_ha_wrrsp_cnt | 739856 |
| Total_Tx_noc_dat_cnt | 7373869 |
| Total_Tx_noc_dat_nocredit_cnt | 485282 |
| Total_wr_dat_fifo_ready_for_ha_cnt | 739856 |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 1149912 |
| Cycle_CHI_Flit | 574956 |
| Cycle_DAT_Flit | 368728 |
| Cycle_REQ_Flit | 46432 |
| Cycle_RSP_Flit | 113356 |
| Cycle_SNP_Flit | 46440 |
| DAT_Flit | 737456 |
| REQ_Flit | 92864 |
| RSP_Flit | 226712 |
| SNP_Flit | 92880 |
| Total_CHI_LAT | 3742.88 |
| Total_DAT_LAT | 3795.38 |
| Total_IN_CHI_BW | 1660.05 |
| Total_IN_DAT_BW | 1503.18 |
| Total_IN_REQ_BW | 50.28 |
| Total_IN_RSP_BW | 56.33 |
| Total_IN_SNP_BW | 50.29 |
| Total_OUT_CHI_BW | 1660.05 |
| Total_OUT_DAT_BW | 1503.18 |
| Total_OUT_REQ_BW | 50.28 |
| Total_OUT_RSP_BW | 56.33 |
| Total_OUT_SNP_BW | 50.29 |
| Total_REQ_LAT | 3658.12 |
| Total_RSP_LAT | 3658.9 |
| Total_SNP_LAT | 3657.98 |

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

### ha
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : hha_core ] --------------HHA_0 alloc rsc num=<N>--------------`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : recvChiFlit ] <N> <<N> > : [TOP RXREQ(SNP)] port_0, subPort_0, [detail: task=<N>, <REQ, srcid:<HEX>, Globa`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : recvChiFlit ] <N> <<N> > : [TOP RXREQ] port_0, subPort_0, rx req ptr = <HEX> [detail: task=<N>, <REQ, srci`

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

### ring_debug
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : work_phase ] Time : <N> ManyRing_0_0_0_0Dat_sub0CS16_highWay sendFlit to direction:<N>, PayLoadInfo: "flit`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : work_phase ] Time : <N> ManyRing_0_0_0_0Dat_sub0CS17_highWay sendFlit to direction:<N>, PayLoadInfo: "flit`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : work_phase ] Time : <N> ManyRing_0_0_0_0Dat_sub0CS18_highWay sendFlit to direction:<N>, PayLoadInfo: "flit`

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

# MoonSim Calibration Baseline: bl00_full

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 27496.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1018920 |
| stimResponses | 1018920 |
| cocReadsIn | 1017720 |
| cocReadsOut | 1008809 |
| cocCoalesceSucc | 8911 |
| cocCoalesceFail | 1569 |
| cocSchdBufFull | 3705023 |
| cocLockTableFull | 821066 |
| cocTxReqBufFull | 357429 |
| cocIoStallCycles | 9240 |
| cocRateLimitStallCycles | 2217314 |
| cocBypassLockFull | 74899 |
| cocBypassSchdFull | 251590 |
| cocReschedules | 747736 |
| haReadsIn | 1008809 |
| haTagHit | 917459 |
| haTagMiss | 92550 |
| haHbmRdReqs | 92190 |
| haHbmRowHit | 697147 |
| haHbmRowMiss | 21560 |
| haHbmRowConflict | 18657 |
| dio3dTransactions | 3030027 |
| dio3dFlitsIn_REQ | 515094 |
| dio3dFlitsIn_SNP | 494915 |
| dio3dFlitsIn_DAT | 4034403 |
| dio3dCbusyMarks | 3229566 |
| sllcTransactions | 1510809 |
| ringHops | 156799240 |
| topFlitInjections | 5064632 |
| topFlitEjections | 5081760 |
| topEjectFailures | 1443340 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 9065 |
| topEtagHits | 32834 |
| topHighwayValidUtilAvg | 0.1372 |
| botEjectFailures | 38979 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.0966 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1018920 | 6.0 | 923.2 | 4139.105 | 11093.6 | 13268.4 | 17430.0 |
| s1_top_fwd_ns | 1018920 | 2.0 | 601.6 | 3831.839 | 10532.8 | 12441.2 | 14884.0 |
| s2_coc_fwd_ns | 1012656 | 0.0 | 8.4 | 80.891 | 328.4 | 463.6 | 1934.0 |
| s3_3dio_fwd_ns | 1018920 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1018920 | 4.45 | 38.91 | 41.414 | 80.34 | 92.75 | 538.61 |
| s5_ha_mem_ns | 1018920 | 18.9 | 27.25 | 40.093 | 135.67 | 217.95 | 1379.43 |
| s6_bot_3dio_coc_ret_ns | 1017720 | 11.14 | 61.14 | 76.072 | 181.38 | 361.2 | 2383.84 |
| s7_top_ret_ns | 1018920 | 2.0 | 13.2 | 66.587 | 224.8 | 1504.4 | 3560.4 |

## Address Routing Sample

| Addr | Die | Sub-Ch | HA ID | Partition | Count |
| --- | ---: | --- | ---: | ---: | ---: |
| 0x15000000 | 0 | REQ | 82 | 13 | 12 |
| 0x15400000 | 1 | REQ | 135 | 6 | 10 |
| 0x15800000 | 7 | REQ | 177 | 13 | 12 |
| 0x2100000 | 1 | REQ | 42 | 7 | 2 |
| 0x2103ec0 | 1 | REQ | 183 | 15 | 2 |
| 0x2103f00 | 1 | REQ | 183 | 15 | 2 |
| 0x2103f40 | 1 | REQ | 183 | 15 | 2 |
| 0x2103f80 | 1 | REQ | 183 | 15 | 2 |
| 0x2104000 | 1 | REQ | 72 | 12 | 2 |
| 0x2107ec0 | 1 | REQ | 119 | 4 | 2 |
| 0x2107f00 | 1 | REQ | 119 | 4 | 2 |
| 0x2107f40 | 1 | REQ | 119 | 4 | 2 |
| 0x2107f80 | 1 | REQ | 119 | 4 | 2 |
| 0x2108000 | 1 | REQ | 76 | 12 | 2 |
| 0x210bec0 | 1 | REQ | 123 | 4 | 2 |
| 0x210bf00 | 1 | REQ | 123 | 4 | 2 |
| 0x210bf40 | 1 | REQ | 123 | 4 | 2 |
| 0x210bf80 | 1 | REQ | 123 | 4 | 2 |
| 0x210c000 | 1 | REQ | 12 | 2 | 2 |
| 0x210fec0 | 1 | REQ | 153 | 9 | 2 |
| 0x210ff00 | 1 | REQ | 153 | 9 | 2 |
| 0x210ff40 | 1 | REQ | 153 | 9 | 2 |
| 0x210ff80 | 1 | REQ | 153 | 9 | 2 |
| 0x2110000 | 1 | REQ | 68 | 11 | 2 |
| 0x2113ec0 | 1 | REQ | 115 | 3 | 2 |

