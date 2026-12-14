全量 ESL 已启动（CYCLES=0，超时上限 3600s）。等待期间不执行依赖步骤。



全量 ESL 完成：rows=1018920、bad=0、cycles=1898..39005、耗时 776s、exit-message=yes；日志已以 1297 个零拷贝链接汇入 esl_full/logs（109G）。现在执行 Step 4 全量 MoonSim 双跑。





主对比仍在流式解析全量日志（当前约 11 GB / 109 GB，单线程 CPU 满载）。继续等待，不启动依赖步骤。





Step 5 的主命令在最后导出校验阶段因 DIFF 超限而退出 1；报告正文已生成。按模板“贴出前必须确认已通过 sanitize_check”的要求，对已生成的 REPORT 单独做只读校验，不执行打包或后续依赖计算。





1. 执行状态
- Step 1：退出码 0（4 项 grep 全部命中；`sim` 可执行；bl00 用例与 `sq_top.toml` 存在；simulator 已存在，跳过编译；`df` Avail=908G）
- Step 2：`cfg_audit.py` 退出码 0（23 value mismatch / 7 modules）；`sanitize_check.py` 退出码 0，[SAFE TO EXPORT] 2 file(s), total=39474 B
- Step 3：退出码 0；`reuse_full=0`；rows=1018920；cycles=1898..39005；耗时=776s；exit-message=yes；CSV 行数 1018921
- Step 4：退出码 0；`stimIncludeSys=on`；已生成 `statistics_*` 与 `trace/calib_events.csv`
- Step 5：主命令退出码 1（`REPORT_bl00_full.md` 6169 B 与 `DIFF_bl00_full.json` 7243819 B 已生成；导出校验因 DIFF 超过单文件上限 262144 B 而拒绝）；可选 Ring 对比未执行
- Step 6：未执行（依赖 Step 5，按停止规则未打包）

2. `CONFIG_DIFF.md` 完整内容
（Step 6 未执行；以下正文已在 Step 2 通过 `[SAFE TO EXPORT]` 校验）

# Static Parameter Config Diff (MoonSim vs Internal)

| Module | ESL Found | Matched | Diffs | Moon-only | ESL-only |
| --- | --- | ---: | ---: | ---: | ---: |
| 3dio | YES | 48 | 0 | 0 | 6 |
| sllc | YES | 1 | 0 | 34 | 80 |
| coc | YES | 25 | 3 | 6 | 80 |
| hha | YES | 31 | 0 | 11 | 80 |
| l2buffer | YES | 0 | 0 | 44 | 0 |
| daw | YES | 6 | 0 | 22 | 43 |
| hbm | YES | 27 | 20 | 16 | 80 |

## Diffs: coc

| Key | MoonSim | Internal |
| --- | --- | --- |
| p_cache_rd_lat | 0 | 9 |
| p_lock_table_capacity | 384 | 96 |
| p_tx_req_buffer_size | 28 | 4 |

## Diffs: hbm

| Key | MoonSim | Internal |
| --- | --- | --- |
| AREF_EN | 0 | 1 |
| PBR_EN | 0 | 1 |
| PERFECT_DMC_EN | 1 | 0 |
| RL | 51 | 57 |
| STATE_LOG | 0 | 1 |
| TDM_BYP | 1 | 0 |
| TIMEOUT_PRI_RD | 256 | 256,1024,1536,2048,3072,3072,3072 |
| TIMEOUT_PRI_WR | 256 | 256,1024,1536,2048,3072,3072,3072 |
| WL | 7 | 8 |
| ZHUQUE_ENABLE | 0 | 1 |
| tCCD_L | 3 | 6 |
| tDAT_PHY | 4 | 13 |
| tDFI | 0.834 | 0.625 |
| tFAW | 12 | 8 |
| tRAS | 40 | 55 |
| tRCD | 22 | 31 |
| tREFI | 4680 | 6240 |
| tRFCpb | 200 | 96 |
| tRPpb | 23 | 32 |
| tRRD_L | 3 | 6 |

3. `REPORT_bl00_full.md` 完整内容
（以下正文已通过单独 `sanitize_check.py` 校验：[SAFE TO EXPORT] 1 file(s), total=6169 B）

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

- Moon ring hops: 123438709 vs ESL ring hops: 29957353 (inject=13575195, eject=4932535, ejt_fail=0)
- Moon HA reads: 805136 vs ESL HA req/rsp seen: 1062069/5404293
- Moon L2 hit/miss: 713786/92550 vs ESL L2 hit/miss: 10904/0
- Moon HBM reads: 92190 vs ESL DRAM cmds: READ=92201
- Moon E2E mean/p95 (ns): 4988.915 / 12764.0

## ESL Log Schemas (Sanitized)

### coc
- text: `================================================================================`
- text: `current time: <N>,`
- text: `==== PORT[<N>] ====`

### dio3d
- text: `================================================================================`
- text: `current time: <N>`
- text: `port Id : <N> <N> <N>`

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

### l2
- text: `[<N> ns] [INFO ]`
- text: `Current Time:<N>`
- text: `Total Rx ha snp cnt: <N>`

### ring_debug
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : work_phase ] Time : <N> ManyRing_0_0_0_0Dat_sub0CS16_highWay sendFlit to direction:<N>, PayLoadInfo: "flit`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : work_phase ] Time : <N> ManyRing_0_0_0_0Dat_sub0CS17_highWay sendFlit to direction:<N>, PayLoadInfo: "flit`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : work_phase ] Time : <N> ManyRing_0_0_0_0Dat_sub0CS18_highWay sendFlit to direction:<N>, PayLoadInfo: "flit`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : work_phase ] Time : <N> ManyRing_0_0_0_0Dat_sub1CS11_highWay sendFlit to direction:<N>, PayLoadInfo: "flit`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : pushFlitToOutBuffer ] Time: <N> ManyRing_0_0_0_0Dat_sub1CS12_base_Ni_2 pushFlitToOutputBuffer, direction:<`
- text: `[<N> ns] [DEBUG ] [<PATH> : <N> : tryWayToLocal ] Time : <N> ManyRing_0_0_0_0Dat_sub1CS12_highWay sendFlitToNi direction: <N>, flitID:<N>, B`

### sllc
- text: `[<N> ns] [INFO ] [LP FSM init] core=<N> is_d2d=<N> lpModeEn=<N>`
- text: `[<N> ns] [INFO ] [LP FSM init] state_num=<N> util_method=<N> stat_window=<N>`
- text: `[<N> ns] [INFO ] [LP FSM init] laneNum=<N> (per-port FSM)`
- text: `[<N> ns] [INFO ] ------------------------------OutputPMU---------------------------`
- text: `[<N> ns] [INFO ] ---- Bandwidth & Cycle Rate & Buffer Rate---- Port <N>---- Port <N>----`
- text: `[<N> ns] [INFO ] [Port:<N>] Period IN REQ BW: <N> GBps REQ Flit: <N>`

# MoonSim Calibration Baseline: bl00_full

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 31884.8 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1018920 |
| stimResponses | 1018920 |
| cocReadsIn | 1017720 |
| cocReadsOut | 805136 |
| cocCoalesceSucc | 212584 |
| cocCoalesceFail | 1876 |
| haReadsIn | 805136 |
| haTagHit | 713786 |
| haTagMiss | 92550 |
| haHbmRdReqs | 92190 |
| haHbmRowHit | 737364 |
| haHbmRowMiss | 0 |
| haHbmRowConflict | 0 |
| dio3dTransactions | 2419008 |
| dio3dFlitsIn_REQ | 406613 |
| dio3dFlitsIn_SNP | 399723 |
| dio3dFlitsIn_DAT | 3220412 |
| dio3dCbusyMarks | 2595447 |
| sllcTransactions | 1179711 |
| ringHops | 123438709 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1018920 | 7.2 | 4134.8 | 4988.915 | 12764.0 | 15342.8 | 20434.8 |
| s1_top_fwd_ns | 1018920 | 2.0 | 20.4 | 1934.775 | 6236.8 | 7647.2 | 8996.0 |
| s2_coc_fwd_ns | 942692 | 0.0 | 367.6 | 420.143 | 1206.8 | 1308.0 | 3820.4 |
| s3_3dio_fwd_ns | 1018920 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1018920 | 4.45 | 38.88 | 41.341 | 80.28 | 92.57 | 107.7 |
| s5_ha_mem_ns | 1018920 | 18.9 | 27.25 | 39.096 | 127.33 | 215.73 | 721.14 |
| s6_bot_3dio_coc_ret_ns | 1017720 | 10.95 | 67.83 | 80.789 | 205.89 | 341.27 | 653.56 |
| s7_top_ret_ns | 1018920 | 2.0 | 1964.4 | 2506.764 | 7315.2 | 9750.0 | 11623.6 |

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
未生成；可选 Ring 步骤未执行（主对比退出码 1，按规则跳过），无可执行退出码。

5. 待带出文件清单
| 文件名 | 字节数 | sanitize_check.py 校验结果 |
| --- | ---: | --- |
| CONFIG_DIFF.md | 1115 | SAFE TO EXPORT（Step 2） |
| CONFIG_DIFF.json | 38359 | SAFE TO EXPORT（Step 2） |
| REPORT_bl00_full.md | 6169 | SAFE TO EXPORT（单独校验） |
| DIFF_bl00_full.json | 7243819 | 未通过（超过 262144 B 单文件上限） |
| REPORT_ring_bl00_full.md | — | 未生成 |

Step 6 未执行，未生成新的 `export_ready`；现有 `export_ready` 仍为上一轮 12k 产物（4 个文件，时间戳 20:28–20:29），不得作为本轮结果带出。
