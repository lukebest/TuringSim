收到修订版：Step 4 改回 `$OUT_DIR/esl_AicReqStimulus_bl00_full.csv`，与红线 5 一致。先确认并终止刚才使用 `.bak` 的后台 MoonSim 进程，避免污染 `moon_full`。



主对比在 `--skip-ring-debug` 下仍以 HA 日志为主要耗时（已运行约 32 分钟，CPU 满载，持续读取）。继续等待完成。





Step 5 主对比成功：REPORT 10,181 B，DIFF 24,644 B（≤262,144），退出码 0。现在执行早窗 Ring 逐 flit 对比。





可选 Ring 步骤的 `flit_to_canonical` 已占满 28 GB 内存并耗尽 19/20 GB swap，输出文件仍未生成，机器进入换页抖动。按 Step 5 “可选步骤失败即跳过”的规则终止该可选进程，保留主对比结果，继续 Step 6。





1. 执行状态
- Step 1：退出码 0（4 个 grep 均 0；cmake 配置 0；强制重编 0；simulator 可执行 0；ESL sim/用例检查 0；`df` Avail=753G）
- Step 2：`cfg_audit.py` 退出码 0（1 value mismatch / 7 modules）；`sanitize_check.py` 退出码 0（[SAFE TO EXPORT] 2 file(s), total=37318 B）
- Step 3：退出码 0；`reuse_full=1`；CSV 行数 1018921
- Step 4：退出码 0；`stimIncludeSys=on`；已生成 `statistics_*` 与 `trace/calib_events.csv`
- Step 5：主命令退出码 0（`REPORT_bl00_full.md` 10181 B；`DIFF_bl00_full.json` 24644 B ≤ 262144 B）；可选 Ring 对比因内存耗尽终止，无正常退出码
- Step 6：退出码 0（[SAFE TO EXPORT] 4 file(s), total=72143 B）

2. `CONFIG_DIFF.md` 完整内容

# Static Parameter Config Diff (MoonSim vs Internal)

| Module | ESL Found | Matched | Diffs | Moon-only | ESL-only |
| --- | --- | ---: | ---: | ---: | ---: |
| 3dio | YES | 48 | 0 | 0 | 6 |
| sllc | YES | 1 | 0 | 34 | 80 |
| coc | YES | 28 | 0 | 6 | 80 |
| hha | YES | 31 | 0 | 11 | 80 |
| l2buffer | YES | 0 | 0 | 44 | 0 |
| daw | YES | 6 | 0 | 22 | 43 |
| hbm | YES | 46 | 1 | 16 | 80 |

## Unparsed Hint: l2buffer

- `######## log ########`
- `log_enable,false`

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

- Moon ring hops: 157234372 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads: 1010414 vs ESL HA req/rsp seen: 1062069/5404293 (plain=531006, snp=531063, retry=3238092)
- Moon L2 hit/miss: 919064/92550 vs ESL L2 hit/miss: 10904/0
- Moon HBM reads: 92190 vs ESL DRAM cmds: READ=92201
- Routing channel check: 92790/92790 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 4154.629 / 10881.6

## ESL Text Perf Tail Sums

### coc

| Metric | Sum |
| --- | ---: |
| total_processed_req_cnt | 924608 |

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

### l2

| Metric | Sum |
| --- | ---: |

### sllc

| Metric | Sum |
| --- | ---: |
| CHI_Flit | 286276 |
| Cycle_CHI_Flit | 287478 |
| Cycle_DAT_Flit | 184364 |
| Cycle_REQ_Flit | 23216 |
| Cycle_RSP_Flit | 56678 |
| Cycle_SNP_Flit | 23220 |
| Total_CHI_LAT | 1871.44 |
| Total_DAT_LAT | 1897.69 |
| Total_IN_CHI_BW | 412.11 |
| Total_OUT_CHI_BW | 412.11 |
| Total_REQ_LAT | 1829.06 |
| Total_RSP_LAT | 1829.45 |
| Total_SNP_LAT | 1828.99 |

## ESL Log Schemas (Sanitized)

### coc
- text: `================================================================================`
- text: `current time: <N>,`
- text: `==== PORT[<N>] ====`

### coc_tail
- text: `<N> ~ <N> : <N>% <N>( <N>)| <N> ~ <N> : <N>% <N>( <N>)| <N> ~ <N> : <N>% <N>( <N>)| <N> ~ <N> : <N>% <N>( <N>)| <N> ~ <N> : <N>% <N>( <N>)|`
- text: `> <N> : <N>% <N>( <N>)| > <N> :<N>% <N>( <N>)| > <N> :<N>% <N>( <N>)| > <N> : <N>% <N>( <N>)| > <N> : <N>% <N>( <N>)|`
- text: `avg: <N>( <N>) max: <N>|avg: <N>(<N>) max: -<N>|avg: <N>( <N>) max: <N>|avg: <N>( <N>) max: <N>|avg: <N>( <N>) max: <N>|`
- text: `==== COALESCE WINDOW ====`
- text: `total replaced req cnt : <N>( <N>)|avg replaced req coalesce cnt in full window : <N>( <N>)|avg replaced req coalesce cnt in extra window : `
- text: `total processed req cnt: <N>( <N>)|avg processed req coalesce cnt in full window : <N>( <N>)|avg processed req coalesce cnt in extra window:`
- text: `==== PI Monitor ====`
- text: `PI Backpress cnt : <N>( <N>)|Integrator NonZero cnt : <N>( <N>)|`
- text: `==== L1.<N> Set Visited Times (Interval) ====`
- text: `pipe[<N>]: <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <N> <`
- text: `==== L1.<N> Set Visited Times (Total) ====`
- text: `==== SCH ====`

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
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : chiTxDat ] <N> <<N> > : [TOP TXDAT] succ, Port_0, subPort_0, [detail: task=<N>, <DAT, srcid:<HEX>, Global_`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : chiTxSkyrosBufSnp ] <N> <<N> > : [TOP TXSNP] succ, Port_3, subPort_0, [detail: task=<N>, <SNP, srcid:<HEX>`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : chiTxSkyrosBufSnp ] <N> <<N> > : [TOP TXSNP] succ, Port_4, subPort_0, [detail: task=<N>, <SNP, srcid:<HEX>`

### hbmc
- text: `[<N> ns] [INFO ] ======================================== START ========================================`
- text: `-------------------- Base Message -----------------------------------------------------`
- text: `hbm3 12800Mbps, x32, DMC Data Width: <N>, CKR: <N>`

### hbmc_tail
- text: `========================================= END =========================================`

### l2
- text: `[<N> ns] [INFO ]`
- text: `Current Time:<N>`
- text: `Total Rx ha snp cnt: <N>`

### l2_tail
- text: `Interval Bank <N> wr dispatch fail <N>`
- text: `Interval Bank <N> rd succ <N>`
- text: `Interval Bank <N> wr succ <N>`
- text: `-----------------------`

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
| simulatedNs | 27015.484 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1018920 |
| stimResponses | 1018920 |
| cocReadsIn | 1017720 |
| cocReadsOut | 1010414 |
| cocCoalesceSucc | 7306 |
| cocCoalesceFail | 1565 |
| cocSchdBufFull | 3643985 |
| cocLockTableFull | 4976076 |
| cocTxReqBufFull | 351754 |
| cocIoStallCycles | 277241 |
| cocRateLimitStallCycles | 2025279 |
| cocBypassLockFull | 94926 |
| cocBypassSchdFull | 223926 |
| cocReschedules | 4882715 |
| haReadsIn | 1010414 |
| haTagHit | 919064 |
| haTagMiss | 92550 |
| haHbmRdReqs | 92190 |
| haHbmRowHit | 697345 |
| haHbmRowMiss | 21583 |
| haHbmRowConflict | 18436 |
| dio3dTransactions | 3034842 |
| dio3dFlitsIn_REQ | 515876 |
| dio3dFlitsIn_SNP | 495738 |
| dio3dFlitsIn_DAT | 4040801 |
| dio3dCbusyMarks | 3241303 |
| sllcTransactions | 1514469 |
| ringHops | 157234372 |
| topFlitInjections | 5064045 |
| topFlitEjections | 5081760 |
| topEjectFailures | 1452949 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 9297 |
| topEtagHits | 32980 |
| topHighwayValidUtilAvg | 0.1402 |
| botEjectFailures | 44477 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.0985 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1018920 | 6.0 | 907.2 | 4154.629 | 10881.6 | 13347.2 | 17323.2 |
| s1_top_fwd_ns | 1018920 | 2.0 | 578.8 | 3852.514 | 10378.8 | 12698.4 | 14590.4 |
| s2_coc_fwd_ns | 1013981 | 0.0 | 8.4 | 79.115 | 295.2 | 377.6 | 1980.8 |
| s3_3dio_fwd_ns | 1018920 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1018920 | 4.45 | 38.91 | 41.424 | 80.34 | 92.78 | 538.61 |
| s5_ha_mem_ns | 1018920 | 18.9 | 27.25 | 40.097 | 135.66 | 217.39 | 1377.76 |
| s6_bot_3dio_coc_ret_ns | 1017720 | 11.0 | 61.19 | 75.171 | 165.88 | 367.12 | 2065.66 |
| s7_top_ret_ns | 1018920 | 2.0 | 13.2 | 63.563 | 201.6 | 1468.8 | 3514.4 |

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

4. `REPORT_ring_bl00_full.md` 状态
未生成；可选 Ring 的 `flit_to_canonical` 在 750:3200 ns 窗口处理时 RSS 约 28 GB、swap 19/20 GB 耗尽，进程被终止，无正常退出码。

5. 待带出文件清单
| 文件名 | 字节数 | sanitize_check.py 校验结果 |
| --- | ---: | --- |
| CONFIG_DIFF.md | 554 | SAFE TO EXPORT |
| CONFIG_DIFF.json | 36764 | SAFE TO EXPORT |
| REPORT_bl00_full.md | 10181 | SAFE TO EXPORT |
| DIFF_bl00_full.json | 24644 | SAFE TO EXPORT |
| REPORT_ring_bl00_full.md | — | 未生成 |

合计 4 个文件，72143 字节，严格小于 900 KB。
