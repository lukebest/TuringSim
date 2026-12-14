1. 执行状态
- Step 1：退出码 0（5 个 grep 均命中；cmake 配置 0；强制重编 0；simulator/ESL sim/用例检查 0；`df` Avail=754G）
- Step 2：`cfg_audit.py` 退出码 0（1 value mismatch / 7 modules）；`sanitize_check.py` 退出码 0（[SAFE TO EXPORT] 2 file(s), total=37637 B）
- Step 3：退出码 0；`reuse_full=1`；CSV 行数 1018921
- Step 4：退出码 0；`stimIncludeSys=on`；已生成 `statistics_*`、`trace/calib_events.csv` 及 detail 附加 CSV
- Step 5：主命令退出码 0（`REPORT_bl00_full.md` 16255 B；`DIFF_bl00_full.json` 39444 B ≤ 262144 B）；可选 Ring：flit 0、shim 0、event_diff 1（2515 处分歧，报告已生成）
- Step 6：退出码 0（[SAFE TO EXPORT] 5 file(s), total=96495 B）

2. `CONFIG_DIFF.md` 完整内容

# Static Parameter Config Diff (MoonSim vs Internal)

| Module | ESL Found | Matched | Diffs | Moon-only | ESL-only |
| --- | --- | ---: | ---: | ---: | ---: |
| 3dio | YES | 48 | 0 | 0 | 6 |
| sllc | YES | 1 | 0 | 34 | 80 |
| coc | YES | 28 | 0 | 6 | 80 |
| hha | YES | 31 | 0 | 11 | 80 |
| l2buffer | YES | 38 | 0 | 6 | 45 |
| daw | YES | 6 | 0 | 22 | 43 |
| hbm | YES | 46 | 1 | 16 | 80 |

## Diffs: hbm

| Key | MoonSim | Internal |
| --- | --- | --- |
| STATE_LOG | 0 | 1 |

3. `REPORT_bl00_full.md` 完整内容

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

- Moon ring hops: 89242731 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads: 1060298 vs ESL HA req/rsp seen (cached): 1062069/5404293 (plain=531006, snp=531063, retry=3238092)
- Moon L2 hit/miss: 922832/138666 vs ESL L2 hit/miss (cached): 10904/0
- Moon HBM reads: 92197 vs ESL DRAM cmds: READ=92201
- Routing channel check [reused_from_cache]: 92790/92790 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 209.224 / 606.4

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
| CHI_Flit | 574956 |
| Cycle_CHI_Flit | 287478 |
| Cycle_DAT_Flit | 184364 |
| Cycle_REQ_Flit | 23216 |
| Cycle_RSP_Flit | 56678 |
| Cycle_SNP_Flit | 23220 |
| DAT_Flit | 368728 |
| REQ_Flit | 46432 |
| RSP_Flit | 113356 |
| SNP_Flit | 46440 |
| Total_CHI_LAT | 1871.44 |
| Total_DAT_LAT | 1897.69 |
| Total_IN_CHI_BW | 824.75 |
| Total_IN_DAT_BW | 746.81 |
| Total_IN_REQ_BW | 25 |
| Total_IN_RSP_BW | 27.98 |
| Total_IN_SNP_BW | 24.97 |
| Total_OUT_CHI_BW | 824.75 |
| Total_OUT_DAT_BW | 746.81 |
| Total_OUT_REQ_BW | 25 |
| Total_OUT_RSP_BW | 27.98 |
| Total_OUT_SNP_BW | 24.97 |
| Total_REQ_LAT | 1829.06 |
| Total_RSP_LAT | 1829.45 |
| Total_SNP_LAT | 1828.99 |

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
- text: `[PORT[ <N>] REQ channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <`
- text: `[PORT[ <N>] RSP channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <`
- text: `rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <N>( <N>)|txBufTxFlitCnt: <N>(`
- text: `[PORT[ <N>] SNP channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <`
- text: `[PORT[ <N>] DAT channel]rxBufSize: <N>( <N>)|rxBufRxFlitCnt: <N>( <N>)|rxBufTxFlitCnt: <N>( <N>)|txBufSize: <N>( <N>)|txBufRxFlitCnt: <`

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
| simulatedNs | 15788.732 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1018920 |
| stimResponses | 1018920 |
| cocReadsIn | 1017720 |
| cocReadsOut | 1014189 |
| cocCoalesceSucc | 3531 |
| cocCoalesceFail | 2172 |
| cocSchdBufFull | 2750 |
| cocLockTableFull | 50416 |
| cocTxReqBufFull | 519257 |
| cocIoStallCycles | 46304 |
| cocRateLimitStallCycles | 1358704 |
| cocBypassLockFull | 21965 |
| cocBypassSchdFull | 407 |
| cocReschedules | 30623 |
| haReadsIn | 1060298 |
| haWritesIn | 1848 |
| haTagHit | 922832 |
| haTagMiss | 138666 |
| haEvictions | 0 |
| haL2bRdBytes | 235963008 |
| haL2bWrBytes | 23675072 |
| haHbmRdReqs | 92197 |
| haHbmRowHit | 697739 |
| haHbmRowMiss | 20874 |
| haHbmRowConflict | 18769 |
| haRxFull | 227929 |
| haPqFull | 49043 |
| haTxDatLimitStallCycles | 988314 |
| dio3dTransactions | 3000058 |
| dio3dFlitsIn_REQ | 507775 |
| dio3dFlitsIn_SNP | 507614 |
| dio3dFlitsIn_DAT | 4056813 |
| dio3dCbusyMarks | 4654326 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 14.55 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 186380 |
| sllcFlitsIn_REQ | 23383 |
| sllcFlitsIn_SNP | 23374 |
| sllcFlitsIn_RSP | 92866 |
| sllcFlitsIn_DAT | 185009 |
| sllcPldUtil | 0.0632 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.197 |
| averageSllcTransitCycles_RSP | 19.208 |
| averageSllcTransitCycles_DAT | 24.583 |
| maxSllcTransitCycles_DAT | 43 |
| ringHops | 89242731 |
| topFlitInjections | 5081752 |
| topFlitEjections | 5081760 |
| topEjectFailures | 33353 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 6 |
| topEtagHits | 512 |
| topHighwayValidUtilAvg | 0.1147 |
| die0_EjectFailures | 17379 |
| die7_EjectFailures | 4635 |
| botEjectFailures | 22014 |
| botDetourFlits | 19170 |
| botL1SwapEntries | 1219 |
| botL2SwapEntries | 0 |
| botItagIssued | 91 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1043 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1018920 | 7.6 | 159.6 | 209.224 | 606.4 | 1013.6 | 1919.6 |
| s1_top_fwd_ns | 1018920 | 2.0 | 7.2 | 7.608 | 12.0 | 32.8 | 80.4 |
| s2_coc_fwd_ns | 1017543 | 0.0 | 11.6 | 31.547 | 122.8 | 161.6 | 894.0 |
| s3_3dio_fwd_ns | 1018920 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1018920 | 4.45 | 22.4 | 24.536 | 41.1 | 122.5 | 694.74 |
| s5_ha_mem_ns | 1018920 | 18.9 | 38.92 | 81.299 | 383.64 | 731.69 | 1296.04 |
| s6_bot_3dio_coc_ret_ns | 1017720 | 10.97 | 42.7 | 46.967 | 75.76 | 197.22 | 650.63 |
| s6a_bot_ret_ns | 1018920 | 6.16 | 34.0 | 38.072 | 66.45 | 190.16 | 644.23 |
| s6a_local_ns | 972559 | 6.16 | 33.06 | 33.57 | 57.3 | 68.07 | 642.8 |
| s6a_rem_ha_to_sllc_ns | 46361 | 5.0 | 40.59 | 82.165 | 256.87 | 353.62 | 610.49 |
| s6a_rem_sllc_to_3dio_ns | 46361 | 5.66 | 37.26 | 36.753 | 60.13 | 71.19 | 135.71 |
| s6a_rem_sllc_transit_ns | 46361 | 10.56 | 14.46 | 13.588 | 16.68 | 17.79 | 23.36 |
| s6a_remote_ns | 46361 | 26.37 | 97.09 | 132.506 | 311.09 | 409.44 | 644.23 |
| s6b_3dio_ret_ns | 1018920 | 4.0 | 6.0 | 5.708 | 7.2 | 7.2 | 7.2 |
| s6c_coc_ret_ns | 1017720 | 0.8 | 3.2 | 3.168 | 4.0 | 4.4 | 8.4 |
| s7_top_ret_ns | 1018920 | 2.0 | 11.6 | 12.9 | 24.0 | 38.0 | 186.4 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 329.37 | 256.16 | 29.35 | 53.08 |
| 2000 | 2400 | 452.4 | 223.51 | 29.32 | 54.24 |
| 4000 | 93240 | 665.81 | 448.55 | 82.55 | 263.78 |
| 6000 | 161215 | 216.09 | 45.13 | 33.01 | 56.37 |
| 8000 | 220317 | 153.45 | 44.83 | 33.85 | 57.48 |
| 10000 | 222842 | 151.39 | 43.91 | 33.89 | 57.63 |
| 12000 | 222600 | 151.27 | 43.21 | 33.74 | 57.46 |
| 14000 | 95706 | 143.84 | 39.36 | 33.08 | 57.06 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 137 | 5418 | 44.06 | 644.23 |
| 0 | 48 | 5544 | 55.33 | 642.8 |
| 7 | 186 | 5284 | 37.16 | 637.24 |
| 7 | 187 | 5652 | 40.74 | 599.65 |
| 0 | 29 | 5456 | 47.09 | 543.8 |
| 0 | 49 | 5352 | 44.33 | 543.51 |
| 7 | 135 | 5378 | 41.59 | 541.94 |
| 7 | 124 | 5372 | 43.87 | 531.33 |
| 7 | 106 | 5414 | 40.08 | 519.9 |
| 7 | 133 | 5406 | 34.66 | 516.66 |

## Address Routing Sample

| Addr | Die | Sub-Ch | HA ID | Partition | Count |
| --- | ---: | --- | ---: | ---: | ---: |
| 0x15000000 | 1 | REQ | 82 | 13 | 10 |
| 0x15400000 | 1 | REQ | 135 | 6 | 10 |
| 0x15800000 | 1 | REQ | 177 | 13 | 10 |
| 0x2100000 | 1 | REQ | 42 | 7 | 2 |
| 0x2103ec0 | 0 | REQ | 183 | 15 | 4 |
| 0x2103f00 | 0 | REQ | 183 | 15 | 4 |
| 0x2103f40 | 0 | REQ | 183 | 15 | 4 |
| 0x2103f80 | 0 | REQ | 183 | 15 | 4 |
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
| 0x210fec0 | 0 | REQ | 153 | 9 | 4 |
| 0x210ff00 | 0 | REQ | 153 | 9 | 4 |
| 0x210ff40 | 0 | REQ | 153 | 9 | 4 |
| 0x210ff80 | 0 | REQ | 153 | 9 | 4 |
| 0x2110000 | 1 | REQ | 68 | 11 | 2 |
| 0x2113ec0 | 1 | REQ | 115 | 3 | 2 |

4. `REPORT_ring_bl00_full.md` 状态
已生成；event_diff 退出码 1（2515 处分歧），以下为前 40 行。

# 同机差分诊断报告：bl00_full_win

- 验收状态：FAIL (2515 处事件偏差)
- 事件规模：内部 708 条 / 外部 2000 条
- 偏差特征：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0xa0208/REQ（事件 ARRIVE）：外部第 0 拍多出 ARRIVE（第 1 次），内部未触发。

## 一、故障摘要（可直接粘贴给内部弱 agent）

```text
探针编号：bl00_full_win
偏差现象：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0xa0208/REQ（事件 ARRIVE）：外部第 0 拍多出 ARRIVE（第 1 次），内部未触发。
首条偏差事务：0xa0208/REQ / 事件 ARRIVE
涉及节点：内部 NONE / 外部 d10_r0_cs4
```

## 二、最早的 10 条事件级偏差

| 序号 | 周期(内/外) | 事务 | 事件 | 节点(内/外) | 类型 | eject(内/外) |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | - / 0 | 0xa0208/REQ | ARRIVE | NONE / d10_r0_cs4 | EXTRA_IN_EXT | - / 0 |
| 2 | 2 / - | 0x70206/RSP | ARRIVE | ManyRing_0_0_7_12Rsp_sub0CS33_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 3 | - / 2 | 0xa0208/REQ | ARRIVE | NONE / d10_r0_cs4 | EXTRA_IN_EXT | - / 0 |
| 4 | - / 2 | 0xa0208/REQ | ARRIVE | NONE / d10_r0_cs6 | EXTRA_IN_EXT | - / 0 |
| 5 | - / 3 | 0xa0208/REQ | ARRIVE | NONE / d10_r0_cs3 | EXTRA_IN_EXT | - / 0 |
| 6 | 4 / - | 0x70206/RSP | ARRIVE | ManyRing_0_0_7_12Rsp_sub0CS34_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 7 | - / 4 | 0xa0208/REQ | ARRIVE | NONE / d10_r0_cs4 | EXTRA_IN_EXT | - / 0 |
| 8 | - / 4 | 0xa0208/REQ | ARRIVE | NONE / d10_r0_cs6 | EXTRA_IN_EXT | - / 0 |
| 9 | - / 4 | 0xa0208/REQ | ARRIVE | NONE / d10_r0_cs8 | EXTRA_IN_EXT | - / 0 |
| 10 | - / 5 | 0x80208/REQ | ARRIVE | NONE / d8_r0_cs4 | EXTRA_IN_EXT | - / 0 |

### 首条偏差事务 0xa0208/REQ 的里程碑对比

| 事件 | 内部周期 | 外部周期 | 差(外-内) |
| --- | --- | --- | --- |

## 三、分通道宏观指标对比

| 通道 | 指标 | 内部 | 外部 | 差(外-内) |
| --- | --- | --- | --- | --- |
| ALL | 事务数 | 141.0 | 239.0 | +98.0 |

5. 待带出文件清单
| 文件名 | 字节数 | sanitize_check.py 校验结果 |
| --- | ---: | --- |
| CONFIG_DIFF.md | 479 | SAFE TO EXPORT |
| CONFIG_DIFF.json | 37158 | SAFE TO EXPORT |
| REPORT_bl00_full.md | 16255 | SAFE TO EXPORT |
| DIFF_bl00_full.json | 39444 | SAFE TO EXPORT |
| REPORT_ring_bl00_full.md | 3159 | SAFE TO EXPORT |

合计 5 个文件，96495 字节，严格小于 900 KB。
