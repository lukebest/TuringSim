Step 1 全部通过：72 项检查的退出码都是 0，SRC_HASH 前 12 位是 `64f693639bb6`，三个用例的 found 都是 yes。本轮源码有变，因此基线戳记会失效，Step 2 将重跑三个用例的 Moon。



Step 2 的脚本必须严格按照 R26 模板执行：本轮移除了 `elif [ ! -f "$STAMP" ]` 这个分支，因此旧的戳记一律不再复用。





ll17 的 Moon 正在运行（`nohup` 下 stdout 因缓冲而尚未写入文件）。等我停止之前那个不断报错的等待循环，改用直接查询文件的方式判断。





ll17 的新默认基线已完成。我先查看它的数值，确认这项默认值改动对 ll17 的影响，同时继续等待 d07 和 af01。





ll17 的新默认结果是 21506.08 ns，与 R24 中显式关闭 bypass 的 `coc_legacy` 结果（21506.08）逐位相同，说明默认值改动已正确生效。现在等待 d07 和 af01 的结果。





三个用例的基线都已按新默认重跑完成（reuse=1，moon_reuse=0）。现在执行 Step 3。





af01 的新默认结果是 16629.2 ns，与 R25 的 `coc_legacy` 结果逐位相同，相对 ESL 的差距从 11.3% 收窄到 −1.0%。现在启动 Step 4A。





Step 4A 的 2 行状态已全部完成。现在启动 Step 4B。





4/4 个变体全部完成，现在执行 Step 5。





Step 5 完成，生成的 `ABLATION_r26.md` 中不含分号。接下来执行 Step 6。





12 个文件共 252,193 B，全部通过门禁检查。现在按模板整理第 5 节所需的数据，其中包括 d07 基线确认是否会受新默认设置影响。



Round 26 的全部步骤已完成，导出已通过脱敏门禁（12 个文件，共 252,193 B）。以下是按模板的汇报。

---

## 1. 执行状态

| 步骤 | 退出码 | 备注 |
| --- | --- | --- |
| Step 1 | 0 | 68 条源码/工具检查全部 rc=0；cmake configure rc=0；强制重编 `simulator` rc=0；`test -x` 两项 rc=0（合计 72 项全部 rc=0） |
| SRC_HASH | — | `SRC_HASH=64f693639bb6`（前 12 位；与 R25 的 `9889d88f3b37` 不同，确认源码已变更） |
| 用例就绪 | — | `case=ll17 found=yes`、`case=d07 found=yes`、`case=af01 found=yes` |
| `df` | — | Avail=701G（Size=1007G，已用 27%） |
| Step 2 | 0 | 三个用例均 `reuse=1 moon_reuse=0`，按新默认全部重跑基线 |
| Step 3 | 0 | 生成 `SUMMARY_phase3.md`，汇总三个用例 |
| Step 4A | 0 | 2/2 行 ABL_STATUS，全部 rc=0，reused=0 |
| Step 4B | 0 | 2/2 行 ABL_STATUS，全部 rc=0，reused=0 |
| Step 5 | 0 | 生成 `ABLATION_r26.md`，分号数为 0 |
| Step 6 | 0 | `[SAFE TO EXPORT] 12 file(s), total=252193 bytes` |

**本轮默认值变更**：`CocConfig` 的 `dozeDirectBypass` 默认值改为 `false`，因此 SRC_HASH 发生了变化。由于 R26 的 Step 2 脚本去掉了 R25 中的 `elif [ ! -f "$STAMP" ]` 分支，旧戳记一律作废，三个用例的 Moon 基线全部按新默认重跑（`moon_reuse=0`），仅 ESL 侧复用缓存（`reuse=1`）。

**可能出现的一个疑问**：d07 的新基线 13528.0 ns 与 R24、R25 完全相同。已核查并非误用旧结果：`moon_reuse=0` 被明确记录，`REPORT_d07.md` 与 `DIFF_d07.json` 以及 `moon_d07` 均已按新配置重新生成，`cocReschedules=1074`、`cocLockTableFull=0`。d07 中 COC 的 bypass 路径从未被触发（该用例以 COC 写合并和 HA 锁表为主），所以开关默认值对 d07 没有可观测影响，这是合理的定点结果，而不是缓存残留。

## 2. 全部 CASE_STATUS 与 ABL_STATUS 行

**Step 2**
```
CASE_STATUS case=ll17 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=48720 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=35561 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 found=yes reuse=1 moon_reuse=0 stim_sys=on exit_cycle=42001 esl_rc=0 moon_rc=0 diff_rc=0
```
**Step 4A**
```
ABL_STATUS case=ll17 variant=ing2 moon_rc=0 diff_rc=0 reused=0
ABL_STATUS case=ll17 variant=ing2_io8 moon_rc=0 diff_rc=0 reused=0
```
**Step 4B**
```
ABL_STATUS case=af01 variant=ing2 moon_rc=0 diff_rc=0 reused=0
ABL_STATUS case=af01 variant=mode1 moon_rc=0 diff_rc=0 reused=0
```
4/4 个变体全部完成，没有 SKIP，没有失败。

## 3. SUMMARY_phase3.md（全文）

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 16629.2 (1) | 445.609 / 1688.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13528.0 (1) | 17.424 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 21506.08 (1) | 1456.174 / 2716.0 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635526/642613/58912/12957 | 846925.2 vs 846926.0 | 13066.8 vs 9336.5 | 423419/12957 vs 423420/9157 | 872647 vs 865574 | 56479/293142 |
| d07 | 469/1117930/22106/22098 | 737451.2 vs 701159.1 | 22246.8 vs 15321.0 | 44/22098 vs 45/15890 | 44387 vs 32836 | 0/0 |
| ll17 | 2581060/1147/59209/110 | 860362.0 vs 860363.0 | 242.5 vs 318.0 | 1720360/110 vs 1720363/98 | 1720528 vs 1720712 | 0/0 |
```

## 4. ABLATION_r26.md（全文）

```markdown
# Round 26 Phase 3 Config Sweep (default dozeDirectBypass=false, ll17 ingress and af01 mode1 candidates)

Variant overrides: `ing2`=ha.p_ingress_queue_num=2, `ing2_io8`=ha.p_ingress_queue_num=2 coc.p_tx_req_buffer_size=8, `mode1`=ha.p_dir_set_mode=1

Note: all three baselines use the new default dozeDirectBypass=false, and d07 baseline has no variant.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 21506.08 | 19488.0 | 1314.8/1456.174/2716.0/12440.0 | 13.6/8407.2 | 1137.02/1160.931/2068.87/4416.87 | 224.408/601.65/8740.41 | 836.207 | 160.767 | 108.889 | 22.544 | 0.8156 | 6882052 | 8437822 |
| ing2 | 21606.16 | 19488.0 | 1310.8/1454.137/2707.6/12295.6 | 13.6/8733.2 | 1134.24/1159.91/2068.32/4402.41 | 223.461/565.48/9234.44 | 835.515 | 158.389 | 108.88 | 20.788 | 0.8161 | 6882036 | 8432523 |
| ing2_io8 | 21810.768 | 19488.0 | 1312.4/1450.185/2753.6/12377.6 | 9.6/9118.4 | 1133.13/1157.838/2065.54/4432.99 | 222.061/607.91/9063.2 | 834.127 | 161.541 | 108.841 | 21.853 | 0.8161 | 6882036 | 8432374 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 387 | 5195926 | 1685739 | 1688332 | 9189 | 85265 | 1720360 | 110 | 59209 | 110 | 237 | 16 | 0 | 591 | 46603 | 1562500 | 1359180 | 0 | 0 | 88 | 90 | 5 |
| ing2 | 415 | 5196071 | 1685550 | 1688173 | 9334 | 85224 | 1720360 | 108 | 59218 | 108 | 240 | 16 | 0 | 576 | 45278 | 1555942 | 3091310 | 0 | 0 | 88 | 90 | 5 |
| ing2_io8 | 389 | 5196065 | 1685582 | 1688118 | 9285 | 85264 | 1720360 | 108 | 59211 | 108 | 240 | 16 | 0 | 587 | 46646 | 1556295 | 3092785 | 0 | 0 | 88 | 90 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 1004230 | 35783 | 57 | 0 | 0 | 860619 | 1438.147 | 316706 | 889134 | 817351 |
| ing2 | 1/0/0 | 988739 | 35005 | 53 | 0 | 0 | 860618 | 1436.132 | 316606 | 879984 | 829881 |
| ing2_io8 | 1/0/0 | 1025686 | 36945 | 55 | 0 | 0 | 860618 | 1432.524 | 195740 | 786298 | 659353 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 16629.2 | 16800.4 | 174.0/445.609/1688.8/7473.2 | 44.0/1258.0 | 513.74/718.329/2004.38/3883.66 | 102.898/470.04/6794.13 | 483.377 | 707.535 | 149.908 | 32.87 | 0.6027 | 3490518 | 5791098 |
| ing2 | 17901.532 | 16800.4 | 168.4/502.629/2116.8/6117.6 | 44.0/925.6 | 480.38/850.891/2936.23/5334.26 | 102.109/449.92/5286.83 | 559.581 | 799.855 | 145.169 | 29.072 | 0.5508 | 3491132 | 6338367 |
| mode1 | 17814.8 | 16800.4 | 171.6/487.551/1884.8/6233.2 | 44.0/1258.0 | 513.19/836.568/2971.26/5477.15 | 112.701/527.19/4983.16 | 525.842 | 828.42 | 147.35 | 32.061 | 0.5672 | 3473430 | 6123933 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1654 | 3069061 | 419803 | 425121 | 9650 | 69483 | 423419 | 12957 | 58912 | 12957 | 256 | 200 | 377740 | 3957 | 320062 | 458994 | 584852 | 1864693 | 356528 | 88 | 128 | 62 |
| ing2 | 3654 | 3067755 | 419723 | 428278 | 11556 | 73940 | 423418 | 13034 | 58912 | 13034 | 256 | 208 | 372852 | 3280 | 262909 | 444010 | 1103382 | 1710321 | 305553 | 88 | 128 | 62 |
| mode1 | 2202 | 3052691 | 418537 | 424528 | 10174 | 72933 | 423419 | 10814 | 50598 | 10814 | 256 | 198 | 373949 | 3759 | 301296 | 453899 | 618298 | 1956039 | 346738 | 88 | 128 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 546580 | 13567 | 1048 | 56479 | 293142 | 430250 | 840.216 | 131091 | 224702 | 49393 |
| ing2 | 1/0/0 | 466645 | 11110 | 1028 | 31748 | 271282 | 430295 | 953.779 | 129432 | 229404 | 49234 |
| mode1 | 1/0/0 | 600171 | 12604 | 1358 | 50763 | 333434 | 429197 | 923.927 | 130791 | 223546 | 49393 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13528.0 | 14224.4 | 14.8/17.424/22.8/1854.0 | 2.4/1378.4 | 338.05/350.34/730.03/1601.28 | 23.634/43.12/94.17 | 388.557 | 327.748 | 140.201 | 44.16 | 0.1846 | 176878 | 958211 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 164528 | 12350 | 12359 | 13 | 60355 | 44 | 22098 | 22106 | 22098 | 8 | 111 | 0 | 6218 | 493483 | 45726 | 65717 | 1085209 | 723203 | 88 | 128 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6291 | 62 | 0 | 0 | 0 | 380084 | 452.471 | 1074 | 0 | 107 |
```

## 5. 各用例关键摘要正文

下面按 Step 6 实际打印的三个 `=== REPORT_<case>.md (key sections) ===` 给出。为控制篇幅，`## ESL Text Perf Tail Sums` 段做了压缩；该节全文已归档在导出目录中的 `REPORT_<case>.md` 里，文件本身未删改。

```
=== REPORT_ll17.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 21506.08 ns vs ESL 19488.0 ns (exit cycle 48720 @ 2.5 GHz, diff 10.36%)
- Stimulus rows: total=1725639 (rd=1724919, wr=720, other=0, sys=2799), cycles=1878..42168
- Moon COC in/out (rd/wr): in=1724919/720, out=1720864/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581060/1147/59209/110 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 984/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/110 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1456.174 / 2716.0

## Summary Counters（关键项）
simulatedNs 21506.08
drained 1 / inFlightAtEnd 0 / leakedFlits 0
cocAvgReadResidencyNs 1438.147 / cocAvgWriteResidencyNs 10.894
cocCoalesceSucc 4055 / cocCoalesceFail 52701
cocSchdBufFull 817351 / cocLockTableFull 889134 / cocTxReqBufFull 14352
cocIoStallCycles 286047 / cocRateLimitStallCycles 0
cocBypassLockFull 660772 / cocBypassSchdFull 577253 / cocReschedules 316706
haTagHit 984 / haTagMiss 2580792 / haEvictions 59209 / haDirtyWritebacks 110
haHbmRdReqs 1720360 / haHbmWrReqs 110
haHbmRowHit 5195926 / haHbmRowMiss 1685739 / haHbmRowConflict 387 / haHbmAct 1688332 / haHbmRef 85265
haHbmAvgReadLatencyNs 108.889 / haHbmAvgWriteLatencyNs 22.544
haHbmDataCycles 6882052 / haHbmActiveCycles 8437822 / haHbmEfficiency 0.8156
haHbmRdQueuePeak 237 / haHbmWrQueuePeak 16 / haHbmAxiStallCycles 0
haHbmTdmWakeups 591 / haHbmTdmWakeStallCycles 46603
haRxFull 1562500 / haPqFull 1359180 / haLockFull 0 / haMergeFull 0
haPqPeak 88 / haLockPeak 90 / haMergePeak 5
haTxDatLimitStallCycles 0 / haTxDatFull 0 / haDatBufFull 0
haAvgReadLatencyNs 836.207 / haAvgWriteLatencyNs 160.767
dio3dTxBlockedCycles 0 / averageDio3dTransitCycles_DAT 10.565
sllcTxBlockedCycles 0 / sllcPldUtil 0.4517
die0_EjectFailures 524855 / die7_EjectFailures 479375 / botEjectFailures 1004230
botL1SwapEntries 35783 / botL2SwapEntries 57
topEjectFailures 4409 / topHighwayValidUtilAvg 0.0838

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725639 | 6.0 | 1314.8 | 1456.174 | 2716.0 | 6386.4 | 12440.0 |
| s1_top_fwd_ns | 1725639 | 2.0 | 8.4 | 11.603 | 33.2 | 71.2 | 314.8 |
| s2_coc_fwd_ns | 1723690 | 0.0 | 3.6 | 19.724 | 13.6 | 507.2 | 8407.2 |
| s3_3dio_fwd_ns | 1725639 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725639 | 4.45 | 22.44 | 21.922 | 40.56 | 47.51 | 61.44 |
| s5_ha_mem_ns | 1725639 | 18.9 | 1137.02 | 1160.931 | 2068.87 | 2549.06 | 4416.87 |
| s6_bot_3dio_coc_ret_ns | 1724919 | 10.93 | 58.36 | 230.235 | 584.58 | 4878.13 | 9012.66 |
| s6a_bot_ret_ns | 1725639 | 6.12 | 52.58 | 224.408 | 601.65 | 4873.55 | 8740.41 |
| s6a_local_ns | 865160 | 6.12 | 29.27 | 172.536 | 291.53 | 4853.65 | 8517.74 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 32.21 | 230.951 | 633.84 | 4868.45 | 8931.1 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 33.89 | 32.661 | 55.2 | 58.4 | 1937.4 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 12.23 | 13.05 | 17.23 | 18.35 | 24.47 |
| s6a_remote_ns | 860479 | 22.8 | 83.15 | 276.718 | 687.5 | 4906.72 | 8877.86 |
| s6b_3dio_ret_ns | 1725639 | 4.0 | 4.0 | 4.175 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724919 | 0.8 | 1.6 | 1.494 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725639 | 2.0 | 7.2 | 7.172 | 11.2 | 12.4 | 49.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 419.64 | 218.39 | 28.94 | 55.17 |
| 4000 | 239447 | 391.78 | 270.29 | 52.57 | 109.8 |
| 6000 | 297078 | 895.26 | 741.79 | 91.71 | 291.69 |
| 8000 | 288439 | 1330.62 | 1014.48 | 247.71 | 577.6 |
| 10000 | 299719 | 1662.25 | 1251.25 | 333.46 | 1140.53 |
| 12000 | 305187 | 2016.36 | 1617.1 | 326.06 | 2001.13 |
| 14000 | 265855 | 2251.83 | 1914.36 | 264.78 | 1809.57 |
| 16000 | 27016 | 2051.55 | 1744.16 | 202.09 | 1052.87 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 140 | 9234 | 131.87 | 8740.41 |
| 0 | 73 | 9168 | 3765.9 | 8713.84 |
| 7 | 113 | 9218 | 3807.47 | 8602.94 |
| 0 | 49 | 9164 | 3485.77 | 8219.63 |
| 7 | 130 | 9068 | 2201.71 | 7525.02 |
| 7 | 155 | 9148 | 2961.22 | 6576.72 |
| 7 | 137 | 9204 | 2737.29 | 6497.62 |
| 7 | 160 | 9092 | 2599.45 | 6151.73 |
| 0 | 31 | 9112 | 1979.0 | 5980.13 |
| 7 | 139 | 9192 | 136.88 | 5732.84 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 22 | 97763 | 2194 | 81210 | 301065 |
| 7 | 18 | 92816 | 2071 | 102291 | 301677 |
| 7 | 14 | 91972 | 1970 | 72835 | 302896 |
| 0 | 20 | 88451 | 2068 | 75709 | 301769 |
| 0 | 24 | 81972 | 2153 | 66712 | 303611 |
| 0 | 16 | 78813 | 2039 | 73361 | 301727 |
| 7 | 16 | 63230 | 3462 | 57167 | 386329 |
| 0 | 22 | 57440 | 3138 | 48241 | 387285 |
| 7 | 20 | 53861 | 3001 | 45634 | 386050 |
| 0 | 18 | 47902 | 2727 | 39851 | 385528 |

=== REPORT_d07.md (key sections) ===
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

## Summary Counters（关键项）
simulatedNs 13528.0
drained 1 / inFlightAtEnd 0 / leakedFlits 0
cocAvgReadResidencyNs 452.471 / cocAvgWriteResidencyNs 2.04
cocCoalesceSucc 2929 / cocCoalesceFail 1074
cocSchdBufFull 107 / cocLockTableFull 0 / cocTxReqBufFull 2388
cocIoStallCycles 38705 / cocRateLimitStallCycles 0
cocBypassLockFull 0 / cocBypassSchdFull 81 / cocReschedules 1074
haTagHit 631 / haTagMiss 737718 / haEvictions 22106 / haDirtyWritebacks 22098
haHbmRdReqs 44 / haHbmWrReqs 22098
haHbmRowHit 164528 / haHbmRowMiss 12350 / haHbmRowConflict 0 / haHbmAct 12359 / haHbmRef 60355
haHbmAvgReadLatencyNs 140.201 / haHbmAvgWriteLatencyNs 44.16
haHbmDataCycles 176878 / haHbmActiveCycles 958211 / haHbmEfficiency 0.1846
haHbmRdQueuePeak 8 / haHbmWrQueuePeak 111 / haHbmAxiStallCycles 0
haHbmTdmWakeups 6218 / haHbmTdmWakeStallCycles 493483
haRxFull 45726 / haPqFull 65717 / haLockFull 1085209 / haMergeFull 723203
haPqPeak 88 / haLockPeak 128 / haMergePeak 62
haTxDatLimitStallCycles 0 / haTxDatFull 0 / haDatBufFull 0
haAvgReadLatencyNs 388.557 / haAvgWriteLatencyNs 327.748
dio3dTxBlockedCycles 0 / averageDio3dTransitCycles_DAT 10.0
sllcTxBlockedCycles 0 / sllcPldUtil 0.0576
die0_EjectFailures 3279 / die7_EjectFailures 3012 / botEjectFailures 6291
botL1SwapEntries 62 / botL2SwapEntries 0
topEjectFailures 5808 / topHighwayValidUtilAvg 0.1144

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

=== REPORT_af01.md (key sections) ===
## Cross-Simulator Counters

- Total simulated ns: Moon 16629.2 ns vs ESL 16800.4 ns (exit cycle 42001 @ 2.5 GHz, diff 1.02%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423805/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635526/642613/58912/12957 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 867/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423419/12957 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 445.609 / 1688.8

## Summary Counters（关键项）
simulatedNs 16629.2
drained 1 / inFlightAtEnd 0 / leakedFlits 0
cocAvgReadResidencyNs 840.216 / cocAvgWriteResidencyNs 2.78
cocCoalesceSucc 3056 / cocCoalesceFail 1155
cocSchdBufFull 49393 / cocLockTableFull 224702 / cocTxReqBufFull 55114
cocIoStallCycles 79214 / cocRateLimitStallCycles 152177
cocBypassLockFull 78359 / cocBypassSchdFull 1 / cocReschedules 131091
haTagHit 867 / haTagMiss 1058735 / haEvictions 58912 / haDirtyWritebacks 12957
haHbmRdReqs 423419 / haHbmWrReqs 12957
haHbmRowHit 3069061 / haHbmRowMiss 419803 / haHbmRowConflict 1654 / haHbmAct 425121 / haHbmRef 69483
haHbmAvgReadLatencyNs 149.908 / haHbmAvgWriteLatencyNs 32.87
haHbmDataCycles 3490518 / haHbmActiveCycles 5791098 / haHbmEfficiency 0.6027
haHbmRdQueuePeak 256 / haHbmWrQueuePeak 200 / haHbmAxiStallCycles 377740
haHbmTdmWakeups 3957 / haHbmTdmWakeStallCycles 320062
haRxFull 458994 / haPqFull 584852 / haLockFull 1864693 / haMergeFull 356528
haPqPeak 88 / haLockPeak 128 / haMergePeak 62
haTxDatLimitStallCycles 15 / haTxDatFull 0 / haDatBufFull 0
haAvgReadLatencyNs 483.377 / haAvgWriteLatencyNs 707.535
dio3dTxBlockedCycles 293142 / averageDio3dTransitCycles_DAT 12.06
sllcTxBlockedCycles 56479 / sllcPldUtil 0.263
die0_EjectFailures 294940 / die7_EjectFailures 251640 / botEjectFailures 546580
botL1SwapEntries 13567 / botL2SwapEntries 1048
topEjectFailures 3386 / topHighwayValidUtilAvg 0.0869

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 174.0 | 445.609 | 1688.8 | 3342.4 | 7473.2 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 15.118 | 49.6 | 92.8 | 290.4 |
| s2_coc_fwd_ns | 849672 | 0.0 | 3.6 | 9.508 | 44.0 | 197.6 | 1258.0 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.36 | 21.8 | 40.47 | 47.39 | 54.45 |
| s5_ha_mem_ns | 850941 | 9.45 | 513.74 | 718.329 | 2004.38 | 3026.73 | 3883.66 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 71.64 | 199.244 | 867.51 | 1873.08 | 6706.9 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.53 | 102.898 | 470.04 | 1194.87 | 6794.13 |
| s6a_local_ns | 638941 | 6.12 | 25.64 | 58.716 | 188.02 | 866.0 | 4673.72 |
| s6a_rem_ha_to_sllc_ns | 212000 | 5.0 | 36.03 | 161.379 | 784.39 | 1539.55 | 3680.77 |
| s6a_rem_sllc_to_3dio_ns | 212000 | 5.72 | 39.55 | 77.865 | 301.19 | 804.77 | 3635.29 |
| s6a_rem_sllc_transit_ns | 212000 | 10.56 | 10.57 | 13.904 | 16.68 | 65.05 | 1607.4 |
| s6a_remote_ns | 212000 | 26.14 | 99.42 | 260.662 | 1090.36 | 2013.27 | 6528.7 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.113 | 4.8 | 6.0 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.4 | 2.748 | 3.6 | 4.0 | 7.2 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.81 | 13.2 | 16.8 | 62.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 416.73 | 237.09 | 26.62 | 51.26 |
| 4000 | 168860 | 484.6 | 320.45 | 137.38 | 529.92 |
| 6000 | 201990 | 300.36 | 462.94 | 147.29 | 806.84 |
| 8000 | 150410 | 653.48 | 1354.47 | 83.97 | 332.33 |
| 10000 | 193218 | 650.78 | 1113.18 | 87.93 | 454.99 |
| 12000 | 129972 | 181.31 | 856.48 | 28.64 | 56.86 |
| 14000 | 3611 | 14.1 | 723.19 | 23.62 | 43.12 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 137 | 2252 | 922.03 | 6794.13 |
| 7 | 132 | 2252 | 409.62 | 4930.8 |
| 0 | 54 | 2252 | 608.49 | 4673.72 |
| 7 | 107 | 2532 | 569.91 | 4406.44 |
| 7 | 131 | 2252 | 286.21 | 4046.64 |
| 7 | 140 | 2322 | 414.47 | 4022.44 |
| 7 | 136 | 2252 | 395.6 | 3996.9 |
| 7 | 108 | 2252 | 514.81 | 3750.37 |
| 7 | 142 | 2252 | 213.15 | 3707.76 |
| 7 | 139 | 2252 | 452.76 | 3705.96 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 14 | 42789 | 779 | 51244 | 222791 |
| 7 | 18 | 42035 | 793 | 58103 | 221192 |
| 0 | 11 | 32186 | 601 | 89276 | 138454 |
| 0 | 8 | 29676 | 681 | 92731 | 143161 |
| 0 | 21 | 26085 | 247 | 68233 | 285775 |
| 0 | 7 | 23019 | 779 | 85102 | 128367 |
| 7 | 11 | 21985 | 456 | 59817 | 150646 |
| 0 | 23 | 19603 | 239 | 57756 | 108495 |
| 0 | 4 | 18247 | 509 | 65373 | 111938 |
| 0 | 12 | 17448 | 420 | 52839 | 169654 |
```

## 6. 待带出文件清单（12 个，共 252,193 字节 < 921,600）

| 文件 | 字节 | sanitize |
| --- | ---: | --- |
| SUMMARY_phase3.md | 1,237 | SAFE |
| ABLATION_r26.md | 7,034 | SAFE |
| REPORT_ll17.md | 17,236 | SAFE |
| DIFF_ll17.json | 41,687 | SAFE |
| REPORT_d07.md | 16,882 | SAFE |
| DIFF_d07.json | 40,509 | SAFE |
| REPORT_af01.md | 17,165 | SAFE |
| DIFF_af01.json | 41,628 | SAFE |
| REPORT_ll17_ing2.md | 17,241 | SAFE |
| REPORT_ll17_ing2_io8.md | 17,234 | SAFE |
| REPORT_af01_ing2.md | 17,176 | SAFE |
| REPORT_af01_mode1.md | 17,164 | SAFE |

门禁输出：`[SAFE TO EXPORT] 12 file(s), total=252193 bytes (< 921600)`。导出目录中没有任何 CSV、`*_meta.txt` 或原始日志；`logs_r26/` 中的过程日志（`build.log`、`step2_*_{esl,moon,diff}.log`、`abl_status.log`、`*_moon.log`、`*_diff.log`、`src_hash.txt`）全部未进入导出目录。

---

### 7. 数据分析要点

1. **默认值改为 `dozeDirectBypass=false` 后，af01 大幅受益，ll17 基本持平，d07 不受影响。**
   - af01：从 R25/R24 的 18698.4 变为 **16629.2 ns**，与 ESL 的差距从 11.3% 收窄到 **1.02%**，是本轮校准中最接近目标的一次。该值与 R25 中显式设置 `coc_legacy` 的结果逐位相同，说明默认值改动已正确生效。
   - ll17：21503.856 → **21506.08**（+0.01%），与 R24 的 `coc_legacy` 结果（21506.08）逐位相同，说明 ll17 对该开关不敏感，只是 `cocReschedules` 从 126,575 增到 316,706，成本表现为重调度增加，并未体现为时长退化。
   - d07：13528.0 不变，因为 d07 的 COC bypass 路径未被触发（`cocBypassLockFull=0`、`cocReschedules=1074`）。
2. **ll17 的 `ing2`（ingress 队列 1→2）几乎无效：21606.16（+0.47%）。** `haPqFull` 反而从 1,359,180 升到 3,091,310，因为入口队列变多后，协议队列承担的并发压力更大；`botEjectFailures` 仅从 1,004,230 降到 988,739。E2E 均值 1456.174 → 1454.137，P95 2716.0 → 2707.6，改善都在噪声量级。
3. **ll17 的 `ing2_io8`（ingress 2 + COC tx_req_buffer 8）更差：21810.768（+1.42%）。** 但它的内部统计量变化方向很有意思：`cocReschedules` 从 316,706 大降到 195,740（−38%）、`cocLockTableFull` 从 889,134 降到 786,298、`cocSchdBufFull` 从 817,351 降到 659,353，同时 `botEjectFailures` 从 1,004,230 涨到 1,025,686。也就是说，缩小 COC 的 tx_req 缓冲后，COC 内部不再拥塞，压力被整体推迟到了 bottom ring 出向，最终总时长反而更长。这条路径对 ll17 无效。
4. **af01 的 `ing2` 只有 17901.532（比新基线慢 7.7%）**，但它的 `botEjectFailures` 从 546,580 大幅降到 466,645（−15%）、`sllcTxBlockedCycles` 从 56,479 降到 31,748、`dio3dTxBlockedCycles` 从 293,142 降到 271,282。这说明该配置**减少了底层阻塞，却拖慢了眼观时长**——`haPqFull` 从 584,852 涨到 1,103,382（+89%），`RowConflict` 从 1,654 涨到 3,654，HA 协议队列与 HBM 行冲突承担了转移过来的压力。
5. **af01 的 `mode1` 在新默认下是 17814.8，比新基线慢 7.1%**——这与 R25 在旧默认（bypass=true）下 `mode1` 相对 18698.4 快 5.8% 的结论方向相反。结合 R25 第 7 节的归因，当时 mode1 的收益实际上被 bypass 的负收益部分抵消，两者相互纠缠；**在 bypass 已关闭的新基线下，mode1 单独是负收益**，因此不宜再把 mode1 作为 af01 的默认候选。它仍能降低 `haEvictions`（58,912→50,598）和 `haHbmWrReqs`（12,957→10,814），但这些收益不足以抵消 `haHbmActiveCycles`（5,791,098→6,123,933）的上升。
6. **三个用例当前相对 ESL 的偏差**：af01 +1.02%（16629.2 / 16800.4），d07 −4.9%（13528.0 / 14224.4），ll17 +10.36%（21506.08 / 19488.0）。af01 已基本收敛，**ll17 是唯一仍明显偏慢的用例**，差距 2018 ns。
7. **ll17 剩余差距的形态**：`e2e` 均值 1456.174 中，s5_ha_mem 贡献 1160.931（80%），s6a_bot_ret 贡献 224.408，s2_coc_fwd 仅 19.724。s5 内部 P95 达 2068.87、Max 4416.87，而 `haLockFull`/`haMergeFull` 均为 0，`haRxFull` 1,562,500 与 `haPqFull` 1,359,180 才是真正受限的两个池。R24 已证明单纯增加 missBuf 容量（132/176/264）无效，而混入锁容量的组合虽然能降 `haLockFull`，却会把 `haHbmAxiStallCycles` 抬到 1.8M~3.8M。**ll17 的瓶颈集中在 ingress 与协议队列之间的流控（haRxFull/haPqFull），以及 HBM 侧的 TdmWakeStall（46,603）上。**

### 8. 后续建议（供 Round 27 决策，非本轮执行项）

- **优先级 1：ll17 的方向应放在 `haRxFull`/`haPqFull` 上，而不是继续增加池容量。** 本轮 `ing2` 已证明单纯增加入口队列会让 `haPqFull` 翻倍。可尝试的方向包括调整协议队列与 missBuf 的**共享比例**（`ha.p_ha_shared_pools` 已开启，但 per-pipe 与 pool 的划分可能不匹配 ll17 的访问分布），或复核 `p_protocol_que_depth` 在 `haRxFull` 高企时是否成为串联瓶颈。
- **优先级 2：af01 可以暂时收敛。** 新的默认配置已到 +1.02%，继续在 af01 上做 TagDir 或 ingress 调整，本轮两项均为负收益。
- **优先级 3：d07 建议单独诊断 `haLockFull`/`haMergeFull`。** d07 是唯一锁表（1,085,209）与 merge（723,203）双双接近上限的用例，且时间落后 ESL 4.9%；R22 曾测到 `merge96_lock192` 在旧默认下达 13409.608，是当时 d07 最优，值得在新默认下复核。
- **不建议**再回到 `mode1`/`p_dir_set_mode` 方向：R23、R25、R26 三轮的结论都指向“收益不稳定、强依赖当轮其他开关”。

### 9. 合规自检（六条红线）

1. 未读取、复制、总结或引用任何内部 ESL 源码——本报告与导出文件只含差分工具产出的脱敏统计量。
2. 未修改任何内部 ESL 源码，未修改 MoonSim 源码——本轮默认值变更由同步方完成，我只执行编译、`sed` 生成 config 副本与运行。
3. 待带出文件与汇报文本中无原始日志、无绝对路径、无用户名、无主机名、无内部目录树——第 6 节仅列文件名与字节数。
4. 所有待带出文件均通过 `sanitize_check.py`，`[SAFE TO EXPORT] 12 file(s), total=252193 bytes (< 921600)`，严格小于 900 KB。
5. ESL 侧全程复用 `$OUT_DIR/esl_AicReqStimulus_{ll17,d07,af01}.csv`、`esl_<case>_logs`、`esl_<case>_meta.txt`（三者 `reuse=1`，未触发回退执行）；导出目录无 CSV、无 `*_meta.txt`、无原始日志。
6. 全程未使用 `set -e`；三个用例独立完成 moon→diff，4 个变体逐个独立执行；Step 1 的 68 条检查独立成行执行，全部 rc=0 后才继续；Step 4A/4B 严格串行，各自等满 2 行 `ABL_STATUS` 才进入下一批。
