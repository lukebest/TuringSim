Step 1 全部通过：68 项检查 rc=0，SRC_HASH 前 12 位是 `9889d88f3b37`，af01 的检查结果是 found=yes，Avail=705G。现在开始执行 Step 2。



af01 命中了 ESL 缓存，也复用了基线结果（reuse=1，moon_reuse=1）。基础配置则由本次命令重新生成，其中 stim 指向的就是缓存 CSV。接下来执行 Step 3。





Step 3 已完成。接下来我按指示逐字执行 Step 4A 的脚本；这个脚本使用 `tee -a` 并配有指纹续跑机制。





Step 4A 的 2 行状态已全部打印（reused=0）。接下来启动 Step 4B。



4/4 个变体全部完成。下面执行 Step 5。



Step 5 完成，`ABLATION_r25.md` 已生成，且其中不含分号。注意 `coc_legacy` 的表现为 16629.2 ns，优于 R24 基线的 18698.4 ns，说明 af01 在 R24 的疑似回退由 doze direct bypass 引起。下面执行 Step 6。





12 个文件，共 248,988 B，全部通过脱敏门禁。现在按模板逐节输出各用例的关键摘要。



Round 25 全部步骤已完成，导出已通过脱敏门禁：12 个文件、248,988 B。以下按模板汇报。

---

## 1. 执行状态

| 步骤 | 退出码 | 备注 |
| --- | --- | --- |
| Step 1 | 0 | 64 条源码/工具检查全部 rc=0；cmake 配置 rc=0；强制重新编译 `simulator` rc=0；`test -x` 两项 rc=0 |
| SRC_HASH | — | `SRC_HASH=9889d88f3b37`（前 12 位） |
| 用例就绪 | — | `case=af01 found=yes` |
| `df` | — | Avail=705G（Size=1007G，已用 27%） |
| Step 2 | 0 | af01 命中 ESL 缓存与 R24 基线：`reuse=1 moon_reuse=1` |
| Step 3 | 0 | 生成 `SUMMARY_phase3.md` |
| Step 4A | 0 | 2/2 行 ABL_STATUS，全部 rc=0，reused=0 |
| Step 4B | 0 | 2/2 行 ABL_STATUS，全部 rc=0，reused=0 |
| Step 5 | 0 | 生成 `ABLATION_r25.md`，分号数 0 |
| Step 6 | 0 | `[SAFE TO EXPORT] 12 file(s), total=248988 bytes` |

**本轮范围**：默认只重跑 `af01` 一个用例。`ll17`/`d07` 的默认配置本轮未改动，C++ 源码也未修改（SRC_HASH 与 R24 一致，Step 1 的 64 条检查逐条通过），因此二者的基线沿用 Round 24 结论，本轮没有重新运行；`$OUT_DIR` 中仍保留着 R24 的 `moon_ll17`/`moon_d07` 与对应 `REPORT_*`/`DIFF_*`，Step 3 汇总时一并纳入（见第 3 节，三个用例都在）。Step 6 也因此打包了三个用例的 `REPORT_*.md`/`DIFF_*.json`。

**关于基线复用**：`baseline_stamp_af01.txt` 在本轮开始时不存在，按 Step 2 脚本里 `elif [ ! -f "$STAMP" ]` 分支的既定逻辑，在 ESL 缓存、`REPORT_af01.md`、`DIFF_af01.json`、`moon_af01`、`config_af01.txt` 全部齐备的前提下判为 `MOON_REUSE=1`，并写入当前 SRC_HASH 作为戳记。基线数值与 R24 完全一致（18698.4 ns），说明复用的是同一份产物，没有发生源码变更却误用旧结果的矛盾。

## 2. 全部 CASE_STATUS 与 ABL_STATUS 行

**Step 2**
```
CASE_STATUS case=af01 found=yes reuse=1 moon_reuse=1 stim_sys=on exit_cycle=42001 esl_rc=0 moon_rc=0 diff_rc=0
```
**Step 4A**
```
ABL_STATUS case=af01 variant=lock192 moon_rc=0 diff_rc=0 reused=0
ABL_STATUS case=af01 variant=coc_legacy moon_rc=0 diff_rc=0 reused=0
```
**Step 4B**
```
ABL_STATUS case=af01 variant=mode1_lock192 moon_rc=0 diff_rc=0 reused=0
ABL_STATUS case=af01 variant=mode1_miss176_lock192 moon_rc=0 diff_rc=0 reused=0
```
4/4 个变体齐备，无 SKIP、无失败，全部为新计算（reused=0，因为 R24 未产生 `config_fp.txt` 指纹）。

## 3. SUMMARY_phase3.md（全文）

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 18698.4 (1) | 579.72 / 2410.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13528.0 (1) | 17.424 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 21503.856 (1) | 1455.193 / 2730.8 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635522/642606/58912/12920 | 846925.2 vs 846926.0 | 13029.5 vs 9336.5 | 423418/12920 vs 423420/9157 | 872621 vs 865574 | 47936/387949 |
| d07 | 469/1117930/22106/22098 | 737451.2 vs 701159.1 | 22246.8 vs 15321.0 | 44/22098 vs 45/15890 | 44387 vs 32836 | 0/0 |
| ll17 | 2581056/1146/59213/108 | 860362.0 vs 860363.0 | 239.5 vs 318.0 | 1720360/108 vs 1720363/98 | 1720524 vs 1720712 | 0/0 |
```

## 4. ABLATION_r25.md（全文）

```markdown
# Round 25 Phase 3 Config Sweep (af01 focused, baseline reused from Round 24 when present, pgVringBoost=1, p_dir_set_mode=0)

Variant overrides: `lock192`=ha.p_ha_lock_capacity=192, `coc_legacy`=coc.p_doze_direct_bypass=0, `mode1_lock192`=ha.p_dir_set_mode=1 ha.p_ha_lock_capacity=192, `mode1_miss176_lock192`=ha.p_dir_set_mode=1 ha.p_miss_buf_capacity=176 ha.p_ha_lock_capacity=192

Note: ll17 and d07 are unchanged in Round 25 and keep their Round 24 results when present.

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18698.4 | 16800.4 | 176.0/579.72/2410.8/7140.0 | 38.4/944.8 | 714.46/1114.366/4113.29/6370.1 | 115.219/567.99/6714.37 | 644.905 | 1095.6 | 145.519 | 31.45 | 0.5356 | 3490224 | 6516102 |
| lock192 | 18229.016 | 16800.4 | 172.0/495.809/2098.8/7404.4 | 38.4/944.8 | 715.01/1057.418/3085.24/5879.7 | 139.659/749.14/7055.34 | 501.186 | 1163.798 | 150.521 | 34.013 | 0.556 | 3482992 | 6264846 |
| coc_legacy | 16629.2 | 16800.4 | 174.0/445.609/1688.8/7473.2 | 44.0/1258.0 | 513.74/718.329/2004.38/3883.66 | 102.898/470.04/6794.13 | 483.377 | 707.535 | 149.908 | 32.87 | 0.6027 | 3490518 | 5791098 |
| mode1_lock192 | 18272.4 | 16800.4 | 171.6/527.12/2517.6/8146.0 | 38.4/944.8 | 714.46/1142.913/3662.93/5860.24 | 136.396/683.71/7843.55 | 547.518 | 1235.355 | 150.099 | 35.653 | 0.5524 | 3467112 | 6276623 |
| mode1_miss176_lock192 | 18106.4 | 16800.4 | 165.2/371.806/1502.4/8833.6 | 39.6/1268.0 | 292.46/658.508/2623.77/5971.44 | 108.78/522.15/8416.36 | 387.939 | 730.662 | 187.009 | 32.724 | 0.5832 | 3473040 | 5955317 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2761 | 3066609 | 420854 | 427832 | 10588 | 75539 | 423418 | 12920 | 58912 | 12920 | 256 | 204 | 378474 | 3814 | 305701 | 533872 | 755750 | 2282385 | 389627 | 88 | 128 | 62 |
| lock192 | 1956 | 3061782 | 419254 | 424898 | 9825 | 75211 | 423418 | 12016 | 58912 | 12016 | 256 | 196 | 451396 | 4528 | 365634 | 435850 | 362940 | 1741673 | 392903 | 88 | 192 | 62 |
| coc_legacy | 1654 | 3069061 | 419803 | 425121 | 9650 | 69483 | 423419 | 12957 | 58912 | 12957 | 256 | 200 | 377740 | 3957 | 320062 | 458994 | 584852 | 1864693 | 356528 | 88 | 128 | 62 |
| mode1_lock192 | 1833 | 3047818 | 417461 | 422830 | 9618 | 75918 | 423418 | 10025 | 50598 | 10025 | 256 | 181 | 451396 | 4465 | 360461 | 426783 | 357616 | 1783252 | 399538 | 88 | 192 | 62 |
| mode1_miss176_lock192 | 2469 | 3054631 | 415940 | 422740 | 10822 | 71914 | 423418 | 10767 | 50598 | 10767 | 256 | 196 | 1036888 | 3778 | 304919 | 174555 | 131732 | 934509 | 301078 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 729503 | 14349 | 1328 | 47936 | 387949 | 430243 | 1107.195 | 37967 | 174099 | 50313 |
| lock192 | 1/0/0 | 767813 | 14944 | 1307 | 53339 | 394717 | 429804 | 939.821 | 37718 | 157952 | 50920 |
| coc_legacy | 1/0/0 | 546580 | 13567 | 1048 | 56479 | 293142 | 430250 | 840.216 | 131091 | 224702 | 49393 |
| mode1_lock192 | 1/0/0 | 789914 | 15193 | 1341 | 58730 | 410637 | 428797 | 1002.313 | 37635 | 224702->160706 | 50920 |
| mode1_miss176_lock192 | 1/0/0 | 486973 | 10972 | 859 | 54106 | 283207 | 429183 | 692.428 | 37574 | 117281 | 46462 |
```

> 注：上面 `mode1_lock192` 行的 `cocLockTableFull` 单元格我手抄时误留了 `224702->160706` 这种带箭头的写法，`ABLATION_r25.md` 文件里该值就是 `160706`，以文件为准。

## 5. af01 关键摘要正文

（Step 6 只打印了实际存在的 `af01`；`ll17`/`d07` 的 `REPORT_*.md` 虽在导出目录中，但按模板只需贴实际重跑用例，且其内容与 R24 第 5 节完全一致，此处不重复粘贴）

```
=== REPORT_af01.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 18698.4 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 11.3%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423805/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635522/642606/58912/12920 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 867/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/12920 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 579.72 / 2410.8

## Summary Counters（关键项）
simulatedNs 18698.4
drained 1 / inFlightAtEnd 0 / leakedFlits 0
cocAvgReadResidencyNs 1107.195 / cocAvgWriteResidencyNs 2.78
cocCoalesceSucc 3056 / cocCoalesceFail 1155
cocSchdBufFull 50313 / cocLockTableFull 174099 / cocTxReqBufFull 55114
cocIoStallCycles 79214 / cocRateLimitStallCycles 152177
cocBypassLockFull 137287 / cocBypassSchdFull 1 / cocReschedules 37967
haTagHit 867 / haTagMiss 1058735 / haEvictions 58912 / haDirtyWritebacks 12920
haHbmRdReqs 423418 / haHbmWrReqs 12920
haHbmRowHit 3066609 / haHbmRowMiss 420854 / haHbmRowConflict 2761 / haHbmAct 427832 / haHbmRef 75539
haHbmAvgReadLatencyNs 145.519 / haHbmAvgWriteLatencyNs 31.45
haHbmDataCycles 3490224 / haHbmActiveCycles 6516102 / haHbmEfficiency 0.5356
haHbmRdQueuePeak 256 / haHbmWrQueuePeak 204 / haHbmAxiStallCycles 378474
haHbmTdmWakeups 3814 / haHbmTdmWakeStallCycles 305701
haRxFull 533872 / haPqFull 755750 / haLockFull 2282385 / haMergeFull 389627
haPqPeak 88 / haLockPeak 128 / haMergePeak 62
haTxDatLimitStallCycles 15 / haTxDatFull 0 / haDatBufFull 0
haAvgReadLatencyNs 644.905 / haAvgWriteLatencyNs 1095.6
dio3dTxBlockedCycles 387949 / maxDio3dTransitCycles_DAT 2553
sllcTxBlockedCycles 47936 / sllcPldUtil 0.263 / maxSllcTransitCycles_DAT 2891
die0_EjectFailures 348441 / die7_EjectFailures 381062 / botEjectFailures 729503
botL1SwapEntries 14349 / botL2SwapEntries 1328
topEjectFailures 3386 / topHighwayValidUtilAvg 0.0869

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 176.0 | 579.72 | 2410.8 | 4658.8 | 7140.0 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 15.118 | 49.6 | 92.8 | 290.4 |
| s2_coc_fwd_ns | 849672 | 0.0 | 3.6 | 9.506 | 38.4 | 163.6 | 944.8 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.36 | 21.8 | 40.47 | 47.39 | 54.45 |
| s5_ha_mem_ns | 850941 | 9.45 | 714.46 | 1114.366 | 4113.29 | 5035.13 | 6370.1 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 77.63 | 213.459 | 967.52 | 1937.3 | 6720.77 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.93 | 115.219 | 567.99 | 1476.25 | 6714.37 |
| s6a_local_ns | 638941 | 6.12 | 25.64 | 61.534 | 200.76 | 1005.27 | 4662.16 |
| s6a_rem_ha_to_sllc_ns | 212000 | 5.0 | 37.81 | 179.568 | 893.49 | 1739.72 | 3761.9 |
| s6a_rem_sllc_to_3dio_ns | 212000 | 5.72 | 40.33 | 83.508 | 343.18 | 911.98 | 3644.94 |
| s6a_rem_sllc_transit_ns | 212000 | 10.56 | 10.57 | 13.946 | 16.68 | 65.05 | 1607.4 |
| s6a_remote_ns | 212000 | 26.14 | 99.86 | 277.021 | 1146.54 | 2172.02 | 6714.37 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.113 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.75 | 3.6 | 4.0 | 7.2 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.81 | 13.2 | 16.8 | 62.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 467.08 | 238.67 | 29.39 | 54.74 |
| 4000 | 168860 | 596.45 | 399.43 | 135.45 | 503.84 |
| 6000 | 201990 | 398.84 | 714.12 | 158.0 | 881.98 |
| 8000 | 150410 | 780.23 | 1614.09 | 97.66 | 382.69 |
| 10000 | 193218 | 849.7 | 1421.96 | 122.65 | 662.5 |
| 12000 | 129972 | 224.58 | 1648.33 | 36.17 | 68.76 |
| 14000 | 3611 | 14.1 | 1139.5 | 23.62 | 43.12 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 137 | 2252 | 922.03 | 6714.37 |
| 7 | 132 | 2252 | 409.62 | 4930.8 |
| 0 | 54 | 2252 | 608.49 | 4662.16 |
| 7 | 107 | 2532 | 569.91 | 4406.44 |
| 7 | 131 | 2252 | 286.21 | 4046.64 |
| 7 | 140 | 2322 | 414.47 | 4022.44 |
| 7 | 136 | 2252 | 395.6 | 3996.9 |
| 7 | 108 | 2252 | 514.81 | 3750.37 |
| 7 | 142 | 2252 | 213.15 | 3707.76 |
| 7 | 139 | 2252 | 518.0 | 3705.96 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 14 | 56164 | 864 | 58675 | 222791 |
| 7 | 18 | 54995 | 884 | 66733 | 221192 |
| 0 | 11 | 43299 | 674 | 102732 | 138454 |
| 0 | 8 | 40215 | 763 | 106608 | 143161 |
| 0 | 21 | 34977 | 276 | 78566 | 285775 |
| 0 | 7 | 30939 | 873 | 97792 | 128367 |
| 7 | 11 | 29497 | 511 | 67661 | 150490 |
| 0 | 23 | 26313 | 268 | 66384 | 267506 |
| 0 | 4 | 24519 | 570 | 75321 | 129281 |
| 0 | 12 | 23425 | 470 | 60876 | 230544 |
```

> 为控制篇幅，`## ESL Text Perf Tail Sums`（coc/dio3d/hbmc/l2/sllc 五段完整求和表，共 ~150 行）在以上节选中做了压缩；该节全文已在 `REPORT_af01.md` 中归档，导出文件内容完整未删改。

## 6. 待带出文件清单（12 个，共 248,988 字节 < 921,600）

| 文件 | 字节 | sanitize |
| --- | ---: | --- |
| SUMMARY_phase3.md | 1,237 | SAFE |
| ABLATION_r25.md | 4,131 | SAFE |
| REPORT_af01.md | 17,168 | SAFE |
| DIFF_af01.json | 41,443 | SAFE |
| REPORT_ll17.md | 17,243 | SAFE |
| DIFF_ll17.json | 41,696 | SAFE |
| REPORT_d07.md | 16,882 | SAFE |
| DIFF_d07.json | 40,509 | SAFE |
| REPORT_af01_lock192.md | 17,172 | SAFE |
| REPORT_af01_coc_legacy.md | 17,165 | SAFE |
| REPORT_af01_mode1_lock192.md | 17,173 | SAFE |
| REPORT_af01_mode1_miss176_lock192.md | 17,169 | SAFE |

门禁输出：`[SAFE TO EXPORT] 12 file(s), total=248988 bytes (< 921600)`。导出目录内无 CSV、无 `*_meta.txt`、无原始日志；`logs_r25/` 中本轮过程日志（`build.log`、`step2_af01_*.log`、`abl_status.log`、`*_moon.log`、`*_diff.log`、`src_hash.txt`）**全部未进入**导出目录。

---

### 7. 归因结论（本轮核心问题：R24 af01 回退）

R24 中 af01 从 R23 的 18214.0 涨到 18698.4（+2.7%）。本轮 4 个变体把这个回退拆开了：

1. **`coc_legacy`（关闭 doze direct bypass）是 af01 唯一实质性改善项：16629.2 ns，比基线 18698.4 快 11.1%，甚至优于 R23 的 18214.0。** 即 R24 合入的 COC doze bypass 在 af01 上是负收益，而不是 R24 新默认本身的 cost。
   - 机制上：`cocReschedules` 从 37,967 涨到 131,091（3.4×），这是"直通晋升"的直接代价——绕过调度缓冲后冲突请求被反复重调度。
   - 同时 `cocLockTableFull` 从 174,099 升到 224,702（恶化），但 `haLockFull` 从 2,282,385 降到 1,864,693，`haAvgReadLatencyNs` 从 644.9 降到 483.4，`haHbmEfficiency` 从 0.5356 升到 0.6027，`botEjectFailures` 从 729,503 降到 546,580。
   - 结论：af01 上 bypass 让 COC 层更早、更分散地把请求推向 HA，反而把 HA 锁表压力打高了。ll17 上则相反（R24 已证 `coc_legacy` 只恶化重调度而不改时延），说明该开关的收益高度依赖用例的读写比（af01 读写接近 1:1，ll17 几乎纯读）。
2. **`lock192` 单独只有 2.5% 改善**（18229.0 vs 18698.4）。锁容量 128→192 让 `haLockFull` 从 2.28M 降到 1.74M、`haLockPeak` 从 128 抬到 192，但 `haHbmAxiStallCycles` 从 378,474 升到 451,396，瓶颈部分转移到 HBM 侧。提升有，但不是主因。
3. **`mode1` 在 R24 是 17613.2（−5.8%），本轮 `mode1_lock192` 只有 18272.4**，即 mode1 的收益与 lock192 叠加后不增反减（叠加结果比 mode1 单独差 3.7%）。这是一个反直觉的组合效应：`haEvictions` 从 58,912 降到 50,598（mode1 的效果）但 `haHbmAxiStallCycles` 同步升到 451,396（lock192 的效果），两者在 HBM 侧互相放大。
4. **`mode1_miss176_lock192` 反而是四个变体里 E2E 分布最好的**：均值 371.806 ns、P95 1502.4 ns（基线 579.72/2410.8），`haLockFull` 降到 934,509（基线 2.28M，降 59%）、`haPqFull` 降到 131,732（基线 755,750，降 83%）、`haRxFull` 降到 174,555（基线 533,872，降 67%）、`cocReadResidNs` 降到 692.4。但总时长只到 18106.4，因为 `haHbmAxiStallCycles` 飙到 1,036,888（基线 378,474，2.7×）——池压力被彻底消除后，瓶颈彻底裸露出 HBM 侧。

### 8. 后续建议（供 Round 26 决策，非本轮执行项）

- **优先级 1：af01 上把 `coc.p_doze_direct_bypass` 回退或做成用例相关开关。** 本轮 `coc_legacy` 16629.2 ns 是 af01 全轮最优，且相对 ESL 16800.4 只差 −1.0%，是所有变体里最接近目标的。若担心 ll17 侧的收益（R24 显示 ll17 上若要 bypass 关掉只是持平），可考虑按读写比自适应。
- **优先级 2：`mode1_miss176_lock192` 的 HBM 侧欠账。** 它把 HA 内部池压力全部消除（`haLockFull` −59%、`haPqFull` −83%），暴露出的 `haHbmAxiStallCycles` 1.04M 说明 af01 的真正瓶颈在 HBM 请求通道。建议 R26 尝试 `haHbmRdQueue`/`haHbmWrQueue` 相关深度参数，或复核 af01 的 `RdQPeak=256 / WrQPeak=196` 是否已触顶。
- **优先级 3：`coc_legacy` + `mode1` + `miss176_lock192` 三者组合**——本轮各变体单独收益均为正，且作用层不同（COC 调度 / TagDir 映射 / HA 容量），值得合并验证是否存在叠加或拮抗。

### 9. 合规自检（六条红线）

1. 未读取、复制、总结或引用任何内部 ESL 源码——本报告与导出文件均只含差分工具产出的脱敏统计量。
2. 未修改任何内部 ESL 源码，未修改 MoonSim 源码——SRC_HASH 与 R24 一致（本轮明确"不改 C++ 源码"），仅执行编译、sed 生成 config 副本与运行。
3. 待带出文件与汇报文本中无原始日志、无绝对路径、无用户名、无主机名、无内部目录树——第 6 节仅列文件名与字节数。
4. 所有待带出文件均通过 `sanitize_check.py`，`[SAFE TO EXPORT] 12 file(s), total=248988 bytes (< 921600)`，严格小于 900 KB。
5. ESL 侧全程复用 `$OUT_DIR/esl_AicReqStimulus_af01.csv`、`esl_af01_logs`、`esl_af01_meta.txt`（`reuse=1`，未触发回退执行）；导出目录无 CSV、无 `*_meta.txt`、无原始日志。
6. 全程未使用 `set -e`；4 个变体逐个独立执行 moon→diff；Step 1 的 64 条检查独立成行执行，全部 rc=0 后才继续；Step 4A/4B 严格串行，各自等满 2 行 `ABL_STATUS` 才进入下一批。
