Step 4D 的日志文件已不可用，但模拟器进程仍在运行。先检查实际进展，再决定是否需要重新运行。



没有模拟器在运行了：Step 4D 后台任务随日志被一起清理，lock96 已完成，其余 5 个变体没跑。按指令要求重跑整批 4D，前面已完成的结果会被覆盖重算，保证 6 行状态齐全。



4D 已完成 2/6 个变体，ll17:merge32 正在运行。





24/24 个变体全部完成，现在执行 Step 5。





ll17 的 lock/merge 六个变体与基线逐位相同，说明这些池容量参数在 ll17 上完全不起作用，正常情况下不会出现这种现象。我先核对变体配置有没有真正写进运行配置，再做 Step 6。



配置已正确写入，统计文件名也含 override，说明配置确实生效：ll17 的 lock/merge 池本来就不是瓶颈，改变容量不改变行为，因此结果与基线逐位相同。继续 Step 6。





# Round 23 · Phase 3 Iter 16 汇报

## 1. 执行状态

| Step | 退出码 | 说明 |
| --- | --- | --- |
| Step 1 | 全部 rc=0 | 54 项源码/工具检查逐条通过；cmake 配置 rc=0；强制重编 rc=0，重新编译了 TagDir、DmcStub、L2BufferStub、HaConfig、HomeAgent，并重新链接 memsim 与 simulator |
| Step 2 | rc=0 | 三个用例 `reuse=1`，复用缓存 ESL 产物，未触发 ESL 重跑 |
| Step 3 | rc=0 | 生成 SUMMARY_phase3.md |
| Step 4A | rc=0 | 6/6 变体 |
| Step 4B | rc=0 | 6/6 变体 |
| Step 4C | rc=0 | 6/6 变体 |
| Step 4D | rc=0 | 6/6 变体，**重跑过一次**，见下方说明 |
| Step 5 | rc=0 | 生成 ABLATION_r23.md，分号计数 = 0 |
| Step 6 | rc=0 | `[SAFE TO EXPORT] 32 file(s), total=603525 bytes (< 921600)` |

Step 1 补充：`ll17 found=yes`、`d07 found=yes`、`af01 found=yes`；`sim_bin_rc=0`、`esl_sim_rc=0`；三个用例缓存均存在；`df` = `Avail=664G`（Size=1007G，Used 31%）。

**Step 4D 异常与处置**：4D 第一次执行时，其输出日志所在临时目录在运行中被清理，日志丢失，随后 6 个变体中只有 `ll17:lock96` 完成并产出 REPORT，其余 5 个变体没有跑完（已无模拟器进程）。按指令“记录全部 24 行 ABL_STATUS”的要求，我把 4D 整批 6 个变体重新串行执行一遍，输出改写到 `$OUT_DIR/logs_r23/step4d.log`（目录内文件，不进入导出），因此下面贴出的 6 行是**重跑批**的状态行，`lock96` 也被覆盖重算，结果为同值。4A/4B/4C 不受影响。

**基线一致性**：本轮默认配置下 ll17 22071.6 / d07 13523.6 / af01 18214.0 与 Round 22 逐位相同，说明 `p_dir_set_mode` 新增参数默认值 0 没有改变既有行为。

## 2. 全部状态行

```
CASE_STATUS case=ll17 reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 reuse=1 stim_sys=on exit_cycle=42000 esl_rc=0 moon_rc=0 diff_rc=0
```

Step 4A：
```
ABL_STATUS case=d07 variant=mode1 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=mode2 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=mode3 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=mode1 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=mode2 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=mode3 moon_rc=0 diff_rc=0
```

Step 4B：
```
ABL_STATUS case=d07 variant=mode4 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=mode5 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=mode5_msb21 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=mode4 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=mode5 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=mode5_msb21 moon_rc=0 diff_rc=0
```

Step 4C：
```
ABL_STATUS case=ll17 variant=mode1 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=mode2 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=mode3 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=mode4 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=mode5 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=split moon_rc=0 diff_rc=0
```

Step 4D（重跑批）：
```
ABL_STATUS case=ll17 variant=lock96 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=lock192 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=merge32 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=merge96 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=merge32_lock96 moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=merge96_lock192 moon_rc=0 diff_rc=0
```

24/24 变体完成，无 SKIP。

## 3. SUMMARY_phase3.md

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 18214.0 (1) | 529.551 / 2186.0 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13523.6 (1) | 17.429 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 22071.6 (1) | 1468.045 / 2558.0 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635534/642577/58912/12926 | 846925.2 vs 846926.0 | 13038.0 vs 9336.5 | 423418/12926 vs 423420/9157 | 872503 vs 865630 | 26545/296599 |
| d07 | 469/1117934/22106/22098 | 737451.2 vs 700904.0 | 22246.8 vs 15325.9 | 44/22098 vs 45/15890 | 44403 vs 32820 | 0/0 |
| ll17 | 2581054/1147/59239/108 | 860362.0 vs 860362.2 | 239.0 vs 316.2 | 1720360/108 vs 1720363/98 | 1720528 vs 1720552 | 0/0 |
```

## 4. ABLATION_r23.md

```markdown
# Round 23 Phase 3 Config Sweep (baseline = Round 22 default global 512-set TagDir + shared lock cap 128, p_dir_set_mode=0)

Variant overrides: `mode1`=ha.p_dir_set_mode=1, `mode2`=ha.p_dir_set_mode=2, `mode3`=ha.p_dir_set_mode=3, `mode4`=ha.p_dir_set_mode=4, `mode5`=ha.p_dir_set_mode=5, `mode5_msb21`=ha.p_dir_set_mode=5 ha.p_dir_set_msb_bit=21, `split`=ha.p_ha_shared_pools=0, `lock96`=ha.p_ha_lock_capacity=96, `lock192`=ha.p_ha_lock_capacity=192, `merge32`=ha.p_merge_buffer_capacity=32, `merge96`=ha.p_merge_buffer_capacity=96, `merge32_lock96`=ha.p_merge_buffer_capacity=32 ha.p_ha_lock_capacity=96, `merge96_lock192`=ha.p_merge_buffer_capacity=96 ha.p_ha_lock_capacity=192

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |
| mode1 | 22169.2 | 19600.0 | 1314.0/1472.343/2587.6/14926.4 | 1141.47/1162.917/2060.53/4464.12 | 238.65/537.29 | 837.533 | 159.897 | 108.871 | 21.726 | 0.8157 | 6881976 | 8437144 |
| mode2 | 22146.8 | 19600.0 | 1314.0/1470.578/2588.4/15399.6 | 1142.02/1162.332/2060.53/4433.54 | 237.47/549.16 | 837.13 | 146.573 | 108.843 | 20.533 | 0.8157 | 6881984 | 8436580 |
| mode3 | 22125.6 | 19600.0 | 1314.8/1469.033/2587.6/15384.8 | 1142.02/1162.875/2058.87/4473.02 | 235.376/517.78 | 837.503 | 141.43 | 108.848 | 20.0 | 0.8155 | 6881996 | 8438835 |
| mode4 | 22017.6 | 19600.0 | 1315.2/1471.108/2597.6/14982.8 | 1142.03/1163.307/2059.98/4435.77 | 237.056/554.58 | 837.797 | 140.961 | 108.877 | 20.0 | 0.8157 | 6881884 | 8436726 |
| mode5 | 22156.4 | 19600.0 | 1314.4/1471.352/2585.2/14810.8 | 1141.47/1163.477/2062.76/4443.0 | 237.011/536.34 | 837.902 | 152.37 | 108.855 | 21.163 | 0.8154 | 6881968 | 8439574 |
| split | 21736.264 | 19600.0 | 1353.6/1479.966/2558.8/13258.8 | 1193.18/1230.717/2224.56/4857.22 | 178.862/298.9 | 882.147 | 153.748 | 106.505 | 20.83 | 0.8028 | 6882044 | 8572395 |
| lock96 | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |
| lock192 | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |
| merge32 | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |
| merge96 | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |
| merge32_lock96 | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |
| merge96_lock192 | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |
| mode1 | 414 | 5195683 | 1685879 | 1688431 | 9035 | 85518 | 1720360 | 103 | 61112 | 103 | 239 | 16 | 0 | 616 | 48048 | 1562924 | 1360151 | 0 | 0 | 88 | 90 | 5 |
| mode2 | 401 | 5195789 | 1685794 | 1688370 | 9077 | 85498 | 1720360 | 102 | 50657 | 102 | 240 | 20 | 0 | 625 | 47828 | 1562909 | 1360112 | 0 | 0 | 88 | 90 | 5 |
| mode3 | 403 | 5195674 | 1685919 | 1688496 | 9074 | 85445 | 1720360 | 103 | 49462 | 103 | 237 | 16 | 0 | 604 | 47626 | 1562911 | 1361308 | 0 | 0 | 88 | 90 | 5 |
| mode4 | 399 | 5195600 | 1685885 | 1688483 | 9094 | 85430 | 1720360 | 85 | 56121 | 85 | 249 | 12 | 0 | 615 | 48215 | 1562897 | 1360711 | 0 | 0 | 88 | 90 | 5 |
| mode5 | 394 | 5195728 | 1685846 | 1688430 | 9088 | 85538 | 1720360 | 99 | 53617 | 99 | 241 | 16 | 0 | 624 | 48687 | 1562798 | 1361220 | 0 | 0 | 88 | 90 | 5 |
| split | 301 | 5193412 | 1688331 | 1690175 | 8418 | 86322 | 1720360 | 109 | 59218 | 109 | 176 | 16 | 0 | 564 | 44310 | 1568601 | 1488683 | 0 | 0 | 44 | 47 | 3 |
| lock96 | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |
| lock192 | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |
| merge32 | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |
| merge96 | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |
| merge32_lock96 | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |
| merge96_lock192 | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |
| mode1 | 1/0/0 | 783351 | 23172 | 48 | 0 | 0 | 860618 | 1454.603 | 308796 | 877604 | 829854 |
| mode2 | 1/0/0 | 791316 | 23139 | 47 | 0 | 0 | 860616 | 1452.838 | 311093 | 886016 | 820942 |
| mode3 | 1/0/0 | 784808 | 23234 | 32 | 0 | 0 | 860611 | 1451.294 | 310805 | 882174 | 823969 |
| mode4 | 1/0/0 | 779801 | 23328 | 39 | 0 | 0 | 860606 | 1453.374 | 308479 | 880184 | 824046 |
| mode5 | 1/0/0 | 782875 | 22970 | 34 | 0 | 0 | 860617 | 1453.616 | 309224 | 877840 | 828912 |
| split | 1/0/0 | 585505 | 19171 | 26 | 0 | 0 | 860619 | 1462.284 | 310546 | 890070 | 820707 |
| lock96 | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |
| lock192 | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |
| merge32 | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |
| merge96 | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |
| merge32_lock96 | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |
| merge96_lock192 | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18214.0 | 16800.0 | 170.8/529.551/2186.0/5889.2 | 577.13/973.31/3293.19/6015.37 | 98.062/448.9 | 600.99 | 935.331 | 145.539 | 30.929 | 0.5557 | 3490268 | 6280564 |
| mode1 | 17023.6 | 16800.0 | 172.0/464.047/1835.2/5112.8 | 537.65/798.621/2340.2/4568.1 | 97.888/437.58 | 513.933 | 790.306 | 147.526 | 33.231 | 0.5833 | 3473556 | 5954599 |
| mode2 | 17305.6 | 16800.0 | 170.8/445.949/1778.8/4976.4 | 472.04/740.695/2302.4/4430.21 | 98.585/443.97 | 489.119 | 731.72 | 148.664 | 31.966 | 0.5958 | 3433736 | 5763025 |
| mode3 | 17802.8 | 16800.0 | 172.4/513.276/2079.2/6631.2 | 599.92/940.997/2858.95/5406.55 | 104.767/491.62 | 570.35 | 935.814 | 146.238 | 31.938 | 0.5693 | 3437316 | 6037440 |
| mode4 | 17608.52 | 16800.0 | 172.0/497.945/2000.0/5727.2 | 556.0/888.074/2880.64/5258.65 | 96.877/437.74 | 560.435 | 861.331 | 146.439 | 31.402 | 0.5689 | 3488656 | 6132008 |
| mode5 | 17625.6 | 16800.0 | 172.8/488.517/1978.8/6641.2 | 563.79/853.743/2547.04/5300.35 | 99.908/445.5 | 543.971 | 833.505 | 147.313 | 32.726 | 0.5701 | 3494908 | 6130174 |
| mode5_msb21 | 18096.0 | 16800.0 | 173.2/505.031/2036.0/7307.2 | 577.13/876.464/2679.37/5650.63 | 104.648/491.3 | 559.779 | 849.944 | 147.1 | 31.879 | 0.5658 | 3476060 | 6143428 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2485 | 3066739 | 421044 | 427539 | 10317 | 73075 | 423418 | 12926 | 58912 | 12926 | 256 | 208 | 374846 | 3686 | 291788 | 470782 | 654984 | 2037153 | 340622 | 88 | 128 | 62 |
| mode1 | 1834 | 3053104 | 418618 | 424017 | 9710 | 71036 | 423418 | 10830 | 50598 | 10830 | 256 | 198 | 375399 | 3654 | 296898 | 454188 | 602556 | 1891455 | 370858 | 88 | 128 | 62 |
| mode2 | 1377 | 3018847 | 413512 | 418115 | 9108 | 70162 | 423418 | 5846 | 33122 | 5846 | 256 | 192 | 379790 | 2681 | 211096 | 423778 | 555485 | 1775511 | 319742 | 88 | 128 | 62 |
| mode3 | 1694 | 3021059 | 414563 | 419606 | 9364 | 72010 | 423418 | 6301 | 29301 | 6301 | 256 | 201 | 375181 | 2670 | 212937 | 473058 | 652428 | 2038871 | 382766 | 88 | 128 | 62 |
| mode4 | 2106 | 3065790 | 420760 | 426664 | 9988 | 71819 | 423418 | 12715 | 57536 | 12715 | 256 | 206 | 374856 | 3615 | 291073 | 468153 | 634776 | 1959704 | 350610 | 88 | 128 | 62 |
| mode5 | 2049 | 3071846 | 421013 | 426834 | 9938 | 72560 | 423418 | 13498 | 59715 | 13498 | 256 | 197 | 374872 | 4189 | 334578 | 461130 | 615181 | 1949190 | 363250 | 88 | 128 | 62 |
| mode5_msb21 | 2195 | 3055279 | 418586 | 424544 | 10058 | 72837 | 423418 | 11151 | 50825 | 11151 | 256 | 204 | 374955 | 3734 | 301459 | 472469 | 629258 | 1990795 | 364856 | 88 | 128 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 573936 | 11858 | 1135 | 26545 | 296599 | 430214 | 1007.71 | 132665 | 235861 | 50616 |
| mode1 | 1/0/0 | 538771 | 12052 | 1076 | 33907 | 302143 | 429190 | 877.026 | 132250 | 228736 | 50616 |
| mode2 | 1/0/0 | 507814 | 11470 | 993 | 35979 | 262706 | 426704 | 840.874 | 131494 | 222568 | 50616 |
| mode3 | 1/0/0 | 629814 | 12426 | 1293 | 43769 | 330155 | 426966 | 975.254 | 133012 | 237370 | 50616 |
| mode4 | 1/0/0 | 544977 | 11872 | 1039 | 33670 | 286261 | 430168 | 944.654 | 132714 | 233791 | 50616 |
| mode5 | 1/0/0 | 552139 | 12150 | 944 | 32971 | 309509 | 430598 | 925.83 | 132813 | 233229 | 50616 |
| mode5_msb21 | 1/0/0 | 542837 | 11745 | 1045 | 34863 | 315158 | 429375 | 958.764 | 133070 | 236431 | 50616 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13523.6 | 14224.0 | 14.8/17.429/22.8/1854.0 | 336.94/350.083/727.8/1601.83 | 23.638/43.12 | 388.473 | 327.561 | 139.797 | 43.582 | 0.1838 | 176878 | 962456 |
| mode1 | 13577.2 | 14224.0 | 14.8/17.43/22.8/1854.0 | 337.49/350.124/729.47/1601.83 | 23.637/43.12 | 388.537 | 327.355 | 140.327 | 43.842 | 0.19 | 196250 | 1033166 |
| mode2 | 13524.8 | 14224.0 | 14.8/17.429/22.8/1854.0 | 337.49/349.604/726.14/1601.83 | 23.628/43.12 | 388.511 | 328.638 | 140.34 | 47.247 | 0.1401 | 77576 | 553798 |
| mode3 | 13622.4 | 14224.0 | 14.8/17.429/22.8/1854.0 | 336.94/349.597/725.03/1601.83 | 23.627/43.12 | 388.52 | 329.216 | 140.34 | 49.249 | 0.1038 | 36442 | 350923 |
| mode4 | 13572.516 | 14224.0 | 14.8/17.429/22.8/1854.0 | 337.49/350.19/732.81/1601.83 | 23.636/43.12 | 388.548 | 327.256 | 140.353 | 43.118 | 0.1952 | 203782 | 1043724 |
| mode5 | 13526.924 | 14224.0 | 14.8/17.429/22.8/1854.0 | 336.94/349.943/728.92/1601.83 | 23.635/43.12 | 388.499 | 327.759 | 140.34 | 44.175 | 0.1773 | 158230 | 892630 |
| mode5_msb21 | 13568.068 | 14224.0 | 14.8/17.43/22.8/1854.0 | 336.94/349.78/726.69/1601.83 | 23.632/43.12 | 388.53 | 328.357 | 140.34 | 45.834 | 0.1518 | 105998 | 698292 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2 | 164527 | 12349 | 12363 | 19 | 60360 | 44 | 22098 | 22106 | 22098 | 8 | 116 | 0 | 6291 | 490839 | 45332 | 64418 | 1078673 | 723195 | 88 | 128 | 62 |
| mode1 | 0 | 182497 | 13753 | 13766 | 22 | 60663 | 44 | 24521 | 24527 | 24521 | 8 | 101 | 0 | 6720 | 535436 | 45972 | 66088 | 1083513 | 723195 | 88 | 128 | 62 |
| mode2 | 2 | 72154 | 5420 | 5427 | 8 | 60003 | 44 | 9683 | 9691 | 9683 | 8 | 82 | 0 | 3512 | 280762 | 45257 | 63914 | 1062038 | 723195 | 88 | 128 | 62 |
| mode3 | 0 | 33931 | 2511 | 2512 | 2 | 56837 | 44 | 4545 | 4545 | 4545 | 8 | 97 | 0 | 1976 | 157459 | 44543 | 62706 | 1058663 | 723195 | 88 | 128 | 62 |
| mode4 | 1 | 189505 | 14276 | 14290 | 26 | 60377 | 44 | 25462 | 25470 | 25462 | 8 | 120 | 0 | 6686 | 529201 | 46487 | 66122 | 1080538 | 723195 | 88 | 128 | 62 |
| mode5 | 0 | 147150 | 11080 | 11089 | 12 | 60293 | 44 | 19770 | 19777 | 19770 | 8 | 107 | 0 | 5811 | 462079 | 45852 | 64571 | 1073716 | 723195 | 88 | 128 | 62 |
| mode5_msb21 | 0 | 98521 | 7477 | 7482 | 6 | 60156 | 44 | 13239 | 13248 | 13239 | 8 | 82 | 0 | 4568 | 360713 | 45114 | 63768 | 1070677 | 723195 | 88 | 128 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6396 | 76 | 0 | 0 | 0 | 380088 | 452.341 | 1088 | 0 | 107 |
| mode1 | 1/0/0 | 6669 | 63 | 0 | 0 | 0 | 381239 | 452.361 | 1088 | 0 | 107 |
| mode2 | 1/0/0 | 5586 | 37 | 0 | 0 | 0 | 373854 | 452.354 | 1088 | 0 | 107 |
| mode3 | 1/0/0 | 5510 | 43 | 0 | 0 | 0 | 371304 | 452.331 | 1088 | 0 | 107 |
| mode4 | 1/0/0 | 6832 | 83 | 0 | 0 | 0 | 381753 | 452.338 | 1088 | 0 | 107 |
| mode5 | 1/0/0 | 6245 | 67 | 0 | 0 | 0 | 378825 | 452.318 | 1088 | 0 | 107 |
| mode5_msb21 | 1/0/0 | 5798 | 46 | 0 | 0 | 0 | 375617 | 452.369 | 1088 | 0 | 107 |
```

## 5. 各用例关键摘要（Step 6 原文）

### === REPORT_ll17.md (key sections) ===

```
## Cross-Simulator Counters

- Total simulated ns: Moon 22071.6 ns vs ESL 19600.0 ns (exit cycle 49000 @ 2.5 GHz, diff 12.61%)
- Stimulus rows: total=1725640 (rd=1724920, wr=720, other=0, sys=2800), cycles=1878..42351
- Moon COC in/out (rd/wr): in=1724920/720, out=1720862/720
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 2581054/1147/59239/108 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 982/2580792 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 1720360/108 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 1468.045 / 2558.0

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 22071.6 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 1725640 |
| stimResponses | 1725640 |
| cocReadsIn | 1724920 |
| cocReadsOut | 1720862 |
| cocWritesIn | 720 |
| cocWritesOut | 720 |
| cocReadBytesIn | 220587520 |
| cocWriteBytesIn | 46080 |
| cocAvgReadResidencyNs | 1450.302 |
| cocAvgWriteResidencyNs | 7.247 |
| cocCoalesceSucc | 4058 |
| cocCoalesceFail | 51542 |
| cocSchdBufFull | 821261 |
| cocLockTableFull | 888274 |
| cocTxReqBufFull | 15293 |
| cocIoStallCycles | 276045 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 627476 |
| cocBypassSchdFull | 613244 |
| cocReschedules | 312340 |
| haReadsIn | 2581054 |
| haWritesIn | 1147 |
| haTagHit | 982 |
| haTagMiss | 2580792 |
| haEvictions | 59239 |
| haDirtyWritebacks | 108 |
| haL2bRdBytes | 61184 |
| haL2bWrBytes | 220252672 |
| haDmcRdBytes | 220204416 |
| haDmcWrBytes | 20736 |
| haHbmRdReqs | 1720360 |
| haHbmWrReqs | 108 |
| haHbmRdBytes | 220204416 |
| haHbmWrBytes | 20736 |
| haHbmRowHit | 5195964 |
| haHbmRowMiss | 1685665 |
| haHbmRowConflict | 407 |
| haHbmAct | 1688275 |
| haHbmPre | 9125 |
| haHbmRd | 6881388 |
| haHbmWr | 648 |
| haHbmRef | 85506 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 108.874 |
| haHbmAvgWriteLatencyNs | 20.611 |
| haHbmDataCycles | 6882036 |
| haHbmActiveCycles | 8434822 |
| haHbmEfficiency | 0.8159 |
| haHbmRdQueuePeak | 241 |
| haHbmWrQueuePeak | 16 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 628 |
| haHbmTdmWakeStallCycles | 49378 |
| haHbmReadLatencyCount | 1720360 |
| haHbmMaxReadLatencyNs | 476.078 |
| haRxFull | 1562886 |
| haPqFull | 1360441 |
| haLockFull | 0 |
| haMergeFull | 0 |
| haLockConflicts | 3610 |
| haPqPeak | 88 |
| haLockPeak | 90 |
| haMergePeak | 5 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 836.751 |
| haAvgWriteLatencyNs | 156.915 |
| dio3dTransactions | 4304554 |
| dio3dFlitsIn_REQ | 860639 |
| dio3dFlitsIn_SNP | 860943 |
| dio3dFlitsIn_DAT | 3442046 |
| dio3dCbusyMarks | 1847960 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.573 |
| maxDio3dTransitCycles_DAT | 18 |
| sllcTransactions | 2581481 |
| sllcFlitsIn_REQ | 430306 |
| sllcFlitsIn_SNP | 430313 |
| sllcFlitsIn_RSP | 860619 |
| sllcFlitsIn_DAT | 1720528 |
| sllcPldUtil | 0.4401 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.271 |
| averageSllcTransitCycles_RSP | 19.18 |
| averageSllcTransitCycles_DAT | 23.434 |
| maxSllcTransitCycles_DAT | 50 |
| ringHops | 0 |
| topFlitInjections | 5173754 |
| topFlitEjections | 5173760 |
| topEjectFailures | 3321 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 3 |
| topEtagHits | 124 |
| topHighwayValidUtilAvg | 0.0816 |
| die0_EjectFailures | 419040 |
| die7_EjectFailures | 374500 |
| botEjectFailures | 793540 |
| botDetourFlits | 214032 |
| botL1SwapEntries | 23007 |
| botL2SwapEntries | 54 |
| botItagIssued | 1298 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1442 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 1725640 | 6.0 | 1314.0 | 1468.045 | 2558.0 | 7785.2 | 14760.8 |
| s1_top_fwd_ns | 1725640 | 2.0 | 8.4 | 11.173 | 31.6 | 64.4 | 258.0 |
| s2_coc_fwd_ns | 1723700 | 0.0 | 3.6 | 19.985 | 13.2 | 486.8 | 12114.0 |
| s3_3dio_fwd_ns | 1725640 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 1725640 | 4.45 | 22.44 | 21.923 | 40.56 | 47.5 | 59.84 |
| s5_ha_mem_ns | 1725640 | 18.9 | 1140.91 | 1161.748 | 2058.87 | 2483.1 | 4407.97 |
| s6_bot_3dio_coc_ret_ns | 1724920 | 10.93 | 58.36 | 241.245 | 527.52 | 6388.02 | 12271.38 |
| s6a_bot_ret_ns | 1725640 | 6.13 | 52.58 | 235.484 | 521.55 | 6381.6 | 12266.18 |
| s6a_local_ns | 865161 | 6.13 | 29.24 | 188.007 | 348.77 | 6301.28 | 10398.12 |
| s6a_rem_ha_to_sllc_ns | 860479 | 4.44 | 31.13 | 237.586 | 557.11 | 6409.57 | 12204.76 |
| s6a_rem_sllc_to_3dio_ns | 860479 | 5.72 | 33.92 | 32.67 | 55.3 | 59.27 | 1144.83 |
| s6a_rem_sllc_transit_ns | 860479 | 10.56 | 11.68 | 12.962 | 17.23 | 18.34 | 27.8 |
| s6a_remote_ns | 860479 | 22.8 | 81.88 | 283.219 | 608.86 | 6452.48 | 12266.18 |
| s6b_3dio_ret_ns | 1725640 | 4.0 | 4.0 | 4.178 | 4.8 | 5.6 | 7.2 |
| s6c_coc_ret_ns | 1724920 | 0.8 | 1.6 | 1.494 | 2.0 | 2.0 | 8.0 |
| s7_top_ret_ns | 1725640 | 2.0 | 7.2 | 7.172 | 11.2 | 12.4 | 19.6 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2298 | 417.27 | 218.11 | 28.4 | 54.32 |
| 4000 | 239748 | 399.25 | 272.15 | 59.23 | 108.0 |
| 6000 | 299505 | 943.29 | 746.4 | 132.73 | 270.45 |
| 8000 | 290348 | 1394.14 | 1015.3 | 306.82 | 539.91 |
| 10000 | 296178 | 1667.53 | 1264.98 | 327.95 | 744.54 |
| 12000 | 302268 | 1996.68 | 1624.82 | 301.51 | 960.03 |
| 14000 | 268862 | 2229.54 | 1898.42 | 259.87 | 1017.79 |
| 16000 | 25833 | 2023.77 | 1715.55 | 197.47 | 571.02 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 161 | 9148 | 104.3 | 12266.18 |
| 7 | 162 | 9124 | 119.57 | 12254.0 |
| 7 | 164 | 9168 | 100.5 | 12248.84 |
| 7 | 163 | 9192 | 100.11 | 12238.3 |
| 7 | 160 | 9092 | 130.41 | 12227.59 |
| 7 | 111 | 9088 | 115.15 | 12203.39 |
| 7 | 116 | 9346 | 96.23 | 12201.21 |
| 7 | 117 | 9132 | 95.06 | 12192.6 |
| 7 | 114 | 9100 | 94.7 | 12192.1 |
| 7 | 115 | 9358 | 89.19 | 12183.22 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 14 | 84247 | 2449 | 69673 | 302834 |
| 7 | 18 | 83439 | 2401 | 68325 | 301627 |
| 0 | 20 | 73981 | 2407 | 91277 | 301593 |
| 7 | 22 | 73383 | 2645 | 71471 | 300946 |
| 0 | 16 | 71210 | 2102 | 60514 | 301716 |
| 0 | 24 | 65812 | 2349 | 62111 | 303371 |
| 0 | 22 | 49488 | 866 | 31062 | 387451 |
| 7 | 16 | 47104 | 1232 | 27609 | 386588 |
| 7 | 20 | 41628 | 758 | 25814 | 386181 |
| 0 | 12 | 41384 | 1360 | 44927 | 293792 |
```

### === REPORT_d07.md (key sections) ===

```
## Cross-Simulator Counters

- Total simulated ns: Moon 13523.6 ns vs ESL 14224.0 ns (exit cycle 35560 @ 2.5 GHz, diff 4.92%)
- Stimulus rows: total=741244 (rd=3364, wr=737880, other=0, sys=1564), cycles=1878..30782
- Moon COC in/out (rd/wr): in=3364/737880, out=435/737880
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 469/1117934/22106/22098 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 631/737718 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 44/22098 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 17.429 / 22.8

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 13523.6 |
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
| cocAvgReadResidencyNs | 452.341 |
| cocAvgWriteResidencyNs | 2.047 |
| cocCoalesceSucc | 2929 |
| cocCoalesceFail | 1088 |
| cocSchdBufFull | 107 |
| cocLockTableFull | 0 |
| cocTxReqBufFull | 2388 |
| cocIoStallCycles | 38679 |
| cocRateLimitStallCycles | 0 |
| cocBypassLockFull | 0 |
| cocBypassSchdFull | 81 |
| cocReschedules | 1088 |
| haReadsIn | 469 |
| haWritesIn | 1117934 |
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
| haHbmRowHit | 164527 |
| haHbmRowMiss | 12349 |
| haHbmRowConflict | 2 |
| haHbmAct | 12363 |
| haHbmPre | 19 |
| haHbmRd | 112 |
| haHbmWr | 176766 |
| haHbmRef | 60360 |
| haHbmWrDrains | 0 |
| haHbmAvgReadLatencyNs | 139.797 |
| haHbmAvgWriteLatencyNs | 43.582 |
| haHbmDataCycles | 176878 |
| haHbmActiveCycles | 962456 |
| haHbmEfficiency | 0.1838 |
| haHbmRdQueuePeak | 8 |
| haHbmWrQueuePeak | 116 |
| haHbmAxiStallCycles | 0 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 6291 |
| haHbmTdmWakeStallCycles | 490839 |
| haHbmReadLatencyCount | 44 |
| haHbmMaxReadLatencyNs | 243.791 |
| haRxFull | 45332 |
| haPqFull | 64418 |
| haLockFull | 1078673 |
| haMergeFull | 723195 |
| haLockConflicts | 2990 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 0 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 388.473 |
| haAvgWriteLatencyNs | 327.561 |
| dio3dTransactions | 2214911 |
| dio3dFlitsIn_REQ | 369168 |
| dio3dFlitsIn_SNP | 369147 |
| dio3dFlitsIn_DAT | 2950380 |
| dio3dCbusyMarks | 3312664 |
| dio3dTxBlockedCycles | 0 |
| averageDio3dTransitCycles_DAT | 10.0 |
| maxDio3dTransitCycles_DAT | 10 |
| sllcTransactions | 771300 |
| sllcFlitsIn_REQ | 190022 |
| sllcFlitsIn_SNP | 190066 |
| sllcFlitsIn_RSP | 380088 |
| sllcFlitsIn_DAT | 44403 |
| sllcPldUtil | 0.0577 |
| sllcTxBlockedCycles | 0 |
| averageSllcTransitCycles_REQ | 19.001 |
| averageSllcTransitCycles_RSP | 19.001 |
| averageSllcTransitCycles_DAT | 19.066 |
| maxSllcTransitCycles_DAT | 23 |
| ringHops | 0 |
| topFlitInjections | 4433648 |
| topFlitEjections | 4433648 |
| topEjectFailures | 6096 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 0 |
| topEtagHits | 11 |
| topHighwayValidUtilAvg | 0.1145 |
| die0_EjectFailures | 3186 |
| die7_EjectFailures | 3210 |
| botEjectFailures | 6396 |
| botDetourFlits | 64146 |
| botL1SwapEntries | 76 |
| botL2SwapEntries | 0 |
| botItagIssued | 0 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1245 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 741244 | 6.0 | 14.8 | 17.429 | 22.8 | 46.0 | 1854.0 |
| s1_top_fwd_ns | 741244 | 2.0 | 6.4 | 6.701 | 10.0 | 26.0 | 67.6 |
| s2_coc_fwd_ns | 739967 | 0.0 | 2.0 | 2.711 | 2.4 | 5.2 | 1381.6 |
| s3_3dio_fwd_ns | 741244 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 741244 | 4.45 | 22.37 | 21.81 | 40.48 | 47.4 | 51.87 |
| s5_ha_mem_ns | 741244 | 9.45 | 336.94 | 350.083 | 727.8 | 932.41 | 1601.83 |
| s6_bot_3dio_coc_ret_ns | 3364 | 10.93 | 34.31 | 35.561 | 61.27 | 85.44 | 101.37 |
| s6a_bot_ret_ns | 741244 | 6.12 | 23.64 | 23.638 | 43.12 | 50.15 | 94.57 |
| s6a_local_ns | 740974 | 6.12 | 23.64 | 23.626 | 43.12 | 50.13 | 56.94 |
| s6a_rem_ha_to_sllc_ns | 270 | 5.0 | 15.57 | 18.536 | 37.25 | 37.25 | 37.25 |
| s6a_rem_sllc_to_3dio_ns | 270 | 5.72 | 32.48 | 27.434 | 52.31 | 54.56 | 54.56 |
| s6a_rem_sllc_transit_ns | 270 | 10.56 | 10.57 | 10.566 | 10.57 | 10.57 | 10.57 |
| s6a_remote_ns | 270 | 31.52 | 51.4 | 56.536 | 80.7 | 94.57 | 94.57 |
| s6b_3dio_ret_ns | 741244 | 4.0 | 4.0 | 4.03 | 4.4 | 4.4 | 5.6 |
| s6c_coc_ret_ns | 3364 | 0.8 | 2.8 | 2.735 | 4.8 | 5.2 | 5.2 |
| s7_top_ret_ns | 741244 | 2.0 | 6.4 | 6.638 | 10.4 | 12.4 | 38.8 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2401 | 529.53 | 287.05 | 29.0 | 54.54 |
| 4000 | 178865 | 17.13 | 155.02 | 23.53 | 43.09 |
| 6000 | 180817 | 15.41 | 284.67 | 23.59 | 43.11 |
| 8000 | 180002 | 14.81 | 408.02 | 23.66 | 43.13 |
| 10000 | 180000 | 14.79 | 533.08 | 23.69 | 43.12 |
| 12000 | 18559 | 14.81 | 542.01 | 23.59 | 43.12 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 92 | 18 | 85.33 | 94.57 |
| 7 | 94 | 63 | 41.51 | 80.7 |
| 7 | 177 | 70 | 37.1 | 80.42 |
| 0 | 47 | 70 | 32.07 | 76.81 |
| 7 | 135 | 70 | 35.05 | 66.99 |
| 7 | 156 | 70 | 29.86 | 60.85 |
| 0 | 79 | 210 | 28.5 | 58.75 |
| 7 | 140 | 70 | 28.25 | 56.77 |
| 0 | 6 | 280 | 33.72 | 54.87 |
| 7 | 187 | 200 | 35.1 | 54.24 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 19 | 262 | 5 | 59 | 230362 |
| 0 | 21 | 262 | 2 | 26 | 234291 |
| 7 | 27 | 261 | 0 | 0 | 202214 |
| 7 | 15 | 238 | 0 | 0 | 234225 |
| 0 | 19 | 236 | 2 | 21 | 217760 |
| 0 | 13 | 230 | 0 | 0 | 231478 |
| 0 | 18 | 223 | 1 | 12 | 218724 |
| 7 | 23 | 220 | 1 | 47 | 233724 |
| 0 | 17 | 218 | 1 | 7 | 233279 |
| 7 | 26 | 214 | 0 | 0 | 174768 |
```

### === REPORT_af01.md (key sections) ===

```
## Cross-Simulator Counters

- Total simulated ns: Moon 18214.0 ns vs ESL 16800.0 ns (exit cycle 42000 @ 2.5 GHz, diff 8.42%)
- Stimulus rows: total=850941 (rd=426861, wr=424080, other=0, sys=1701), cycles=1878..36513
- Moon COC in/out (rd/wr): in=426861/424080, out=423817/424080
- Moon ring hops: 0 vs ESL ring hops (body skipped by flag): 0 (inject=0, eject=0, ejt_fail=0)
- Moon HA reads/writes/evictions/dirtyWB: 635534/642577/58912/12926 vs ESL HA req/rsp seen (skipped): 0/0 (plain=0, snp=0, retry=0)
- Moon L2 hit/miss: 879/1058735 vs ESL L2 hit/miss (skipped): 0/0
- Moon HBM reads/writes: 423418/12926 vs ESL DRAM cmds: none
- Routing channel check [skipped]: 0/0 matched (0 mismatched)
- Moon E2E mean/p95 (ns): 529.551 / 2186.0

## Summary Counters

| Metric | Value |
| --- | ---: |
| simulatedNs | 18214.0 |
| drained | 1 |
| inFlightAtEnd | 0 |
| leakedFlits | 0 |
| stimInjected | 850941 |
| stimResponses | 850941 |
| cocReadsIn | 426861 |
| cocReadsOut | 423817 |
| cocWritesIn | 424080 |
| cocWritesOut | 424080 |
| cocReadBytesIn | 108696384 |
| cocWriteBytesIn | 108426240 |
| cocAvgReadResidencyNs | 1007.71 |
| cocAvgWriteResidencyNs | 2.53 |
| cocCoalesceSucc | 3044 |
| cocCoalesceFail | 1149 |
| cocSchdBufFull | 50616 |
| cocLockTableFull | 235861 |
| cocTxReqBufFull | 54726 |
| cocIoStallCycles | 77585 |
| cocRateLimitStallCycles | 150287 |
| cocBypassLockFull | 104345 |
| cocBypassSchdFull | 7489 |
| cocReschedules | 132665 |
| haReadsIn | 635534 |
| haWritesIn | 642577 |
| haTagHit | 879 |
| haTagMiss | 1058735 |
| haEvictions | 58912 |
| haDirtyWritebacks | 12926 |
| haL2bRdBytes | 3337728 |
| haL2bWrBytes | 216812864 |
| haDmcRdBytes | 108384768 |
| haDmcWrBytes | 3303808 |
| haHbmRdReqs | 423418 |
| haHbmWrReqs | 12926 |
| haHbmRdBytes | 108384768 |
| haHbmWrBytes | 3303808 |
| haHbmRowHit | 3066739 |
| haHbmRowMiss | 421044 |
| haHbmRowConflict | 2485 |
| haHbmAct | 427539 |
| haHbmPre | 10317 |
| haHbmRd | 3387024 |
| haHbmWr | 103244 |
| haHbmRef | 73075 |
| haHbmWrDrains | 30 |
| haHbmAvgReadLatencyNs | 145.539 |
| haHbmAvgWriteLatencyNs | 30.929 |
| haHbmDataCycles | 3490268 |
| haHbmActiveCycles | 6280564 |
| haHbmEfficiency | 0.5557 |
| haHbmRdQueuePeak | 256 |
| haHbmWrQueuePeak | 208 |
| haHbmAxiStallCycles | 374846 |
| haHbmWrForward | 0 |
| haHbmTdmWakeups | 3686 |
| haHbmTdmWakeStallCycles | 291788 |
| haHbmReadLatencyCount | 423418 |
| haHbmMaxReadLatencyNs | 649.004 |
| haRxFull | 470782 |
| haPqFull | 654984 |
| haLockFull | 2037153 |
| haMergeFull | 340622 |
| haLockConflicts | 2352 |
| haPqPeak | 88 |
| haLockPeak | 128 |
| haMergePeak | 62 |
| haTxDatLimitStallCycles | 21 |
| haTxDatFull | 0 |
| haDatBufFull | 0 |
| haAvgReadLatencyNs | 600.99 |
| haAvgWriteLatencyNs | 935.331 |
| dio3dTransactions | 2331974 |
| dio3dFlitsIn_REQ | 423969 |
| dio3dFlitsIn_SNP | 423928 |
| dio3dFlitsIn_DAT | 3388202 |
| dio3dCbusyMarks | 2643586 |
| dio3dTxBlockedCycles | 296599 |
| averageDio3dTransitCycles_DAT | 11.814 |
| maxDio3dTransitCycles_DAT | 4692 |
| sllcTransactions | 1078586 |
| sllcFlitsIn_REQ | 215187 |
| sllcFlitsIn_SNP | 215027 |
| sllcFlitsIn_RSP | 430214 |
| sllcFlitsIn_DAT | 872503 |
| sllcPldUtil | 0.2699 |
| sllcTxBlockedCycles | 26545 |
| averageSllcTransitCycles_REQ | 19.11 |
| averageSllcTransitCycles_RSP | 19.073 |
| averageSllcTransitCycles_DAT | 23.618 |
| maxSllcTransitCycles_DAT | 3374 |
| ringHops | 0 |
| topFlitInjections | 4667534 |
| topFlitEjections | 4667562 |
| topEjectFailures | 2908 |
| topFlowCtrlBlocks | 0 |
| topL1SwapEntries | 0 |
| topL2SwapEntries | 0 |
| topItagIssued | 16 |
| topEtagHits | 52 |
| topHighwayValidUtilAvg | 0.0892 |
| die0_EjectFailures | 354176 |
| die7_EjectFailures | 219760 |
| botEjectFailures | 573936 |
| botDetourFlits | 107390 |
| botL1SwapEntries | 11858 |
| botL2SwapEntries | 1135 |
| botItagIssued | 3676 |
| botFlowCtrlBlocks | 0 |
| botHighwayValidUtilAvg | 0.1238 |

## Seven-Stage Latency Breakdown (ns)

| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| e2e_ns | 850941 | 6.0 | 170.8 | 529.551 | 2186.0 | 4148.8 | 5889.2 |
| s1_top_fwd_ns | 850941 | 2.0 | 9.2 | 14.948 | 48.8 | 90.0 | 257.6 |
| s2_coc_fwd_ns | 849670 | 0.0 | 3.6 | 9.418 | 44.4 | 164.8 | 1600.4 |
| s3_3dio_fwd_ns | 850941 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 | 3.6 |
| s4_bot_fwd_ns | 850941 | 4.45 | 22.36 | 21.804 | 40.47 | 47.4 | 55.76 |
| s5_ha_mem_ns | 850941 | 9.45 | 577.13 | 973.31 | 3293.19 | 4546.41 | 6015.37 |
| s6_bot_3dio_coc_ret_ns | 426861 | 10.93 | 74.72 | 179.3 | 802.36 | 1530.08 | 5311.86 |
| s6a_bot_ret_ns | 850941 | 6.12 | 31.71 | 98.062 | 448.9 | 1213.31 | 5305.46 |
| s6a_local_ns | 638943 | 6.12 | 25.38 | 53.058 | 135.28 | 853.09 | 3884.78 |
| s6a_rem_ha_to_sllc_ns | 211998 | 5.0 | 35.03 | 146.155 | 708.9 | 1373.87 | 3436.08 |
| s6a_rem_sllc_to_3dio_ns | 211998 | 5.72 | 39.81 | 74.442 | 261.4 | 818.69 | 4399.13 |
| s6a_rem_sllc_transit_ns | 211998 | 10.56 | 10.57 | 13.105 | 16.13 | 19.46 | 1875.94 |
| s6a_remote_ns | 211998 | 26.14 | 96.48 | 233.703 | 939.16 | 1680.86 | 5305.46 |
| s6b_3dio_ret_ns | 850941 | 4.0 | 4.0 | 4.125 | 4.8 | 6.4 | 7.2 |
| s6c_coc_ret_ns | 426861 | 0.8 | 2.8 | 2.763 | 3.6 | 4.0 | 6.8 |
| s7_top_ret_ns | 850941 | 2.0 | 7.6 | 7.84 | 13.2 | 17.2 | 64.0 |

## Time-Bucketed Latency (2000 ns)

| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 600 | 322.38 | 248.82 | 29.29 | 53.03 |
| 2000 | 2280 | 466.54 | 238.56 | 28.99 | 54.74 |
| 4000 | 168860 | 598.67 | 401.97 | 136.88 | 499.04 |
| 6000 | 201990 | 391.12 | 725.71 | 142.47 | 826.06 |
| 8000 | 150410 | 728.49 | 1520.58 | 72.18 | 250.88 |
| 10000 | 193218 | 735.25 | 1254.31 | 83.37 | 353.34 |
| 12000 | 129972 | 135.26 | 1078.88 | 34.01 | 65.81 |
| 14000 | 3611 | 14.1 | 493.56 | 23.56 | 43.06 |

## Top 10 Slowest HAs (s6a)

| Die | HA ID | Count | s6a Mean | s6a Max |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 143 | 2252 | 146.74 | 5305.46 |
| 0 | 49 | 2252 | 581.28 | 4740.5 |
| 0 | 48 | 2302 | 469.88 | 4713.49 |
| 0 | 50 | 2252 | 306.42 | 4620.15 |
| 0 | 52 | 2252 | 286.09 | 4585.07 |
| 7 | 147 | 2252 | 126.21 | 4566.65 |
| 7 | 146 | 2252 | 129.69 | 4534.24 |
| 0 | 57 | 2252 | 380.11 | 4451.68 |
| 0 | 51 | 2252 | 290.33 | 4378.52 |
| 7 | 159 | 2252 | 143.01 | 4033.57 |

## Top 10 Bottom Rings by Eject Failures

| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 10 | 48160 | 704 | 104810 | 136064 |
| 0 | 9 | 39108 | 847 | 109384 | 142577 |
| 0 | 20 | 33911 | 179 | 70368 | 224366 |
| 7 | 10 | 29196 | 539 | 70808 | 149294 |
| 0 | 6 | 28725 | 810 | 92263 | 127356 |
| 0 | 5 | 28004 | 673 | 90435 | 128696 |
| 0 | 19 | 27724 | 242 | 66674 | 262381 |
| 7 | 9 | 23335 | 826 | 78263 | 139187 |
| 7 | 19 | 22042 | 397 | 48010 | 281279 |
| 0 | 24 | 20115 | 183 | 48667 | 223867 |
```

## 6. 待带出文件清单

全部 32 个文件均通过 `sanitize_check.py`，无 `REMOVED_UNSAFE`。

| 文件 | 字节 | 结果 |
| --- | ---: | --- |
| SUMMARY_phase3.md | 1236 | SAFE |
| ABLATION_r23.md | 15889 | SAFE |
| REPORT_ll17.md | 17187 | SAFE |
| DIFF_ll17.json | 41635 | SAFE |
| REPORT_d07.md | 16855 | SAFE |
| DIFF_d07.json | 40439 | SAFE |
| REPORT_af01.md | 17329 | SAFE |
| DIFF_af01.json | 41728 | SAFE |
| REPORT_ll17_mode1.md | 17188 | SAFE |
| REPORT_ll17_mode2.md | 17190 | SAFE |
| REPORT_ll17_mode3.md | 17185 | SAFE |
| REPORT_ll17_mode4.md | 17184 | SAFE |
| REPORT_ll17_mode5.md | 17181 | SAFE |
| REPORT_ll17_split.md | 17188 | SAFE |
| REPORT_ll17_lock96.md | 17187 | SAFE |
| REPORT_ll17_lock192.md | 17187 | SAFE |
| REPORT_ll17_merge32.md | 17187 | SAFE |
| REPORT_ll17_merge96.md | 17187 | SAFE |
| REPORT_ll17_merge32_lock96.md | 17187 | SAFE |
| REPORT_ll17_merge96_lock192.md | 17187 | SAFE |
| REPORT_af01_mode1.md | 17321 | SAFE |
| REPORT_af01_mode2.md | 17310 | SAFE |
| REPORT_af01_mode3.md | 17323 | SAFE |
| REPORT_af01_mode4.md | 17326 | SAFE |
| REPORT_af01_mode5.md | 17318 | SAFE |
| REPORT_af01_mode5_msb21.md | 17327 | SAFE |
| REPORT_d07_mode1.md | 16847 | SAFE |
| REPORT_d07_mode2.md | 16831 | SAFE |
| REPORT_d07_mode3.md | 16834 | SAFE |
| REPORT_d07_mode4.md | 16859 | SAFE |
| REPORT_d07_mode5.md | 16852 | SAFE |
| REPORT_d07_mode5_msb21.md | 16841 | SAFE |

合计 603,525 字节 < 921,600。未包含 CSV、`*_meta.txt`、原始日志或 `logs_r23/`。

## 7. 数据要点与合规自检

**基线**：ll17 22071.6（diff 12.61%）/ d07 13523.6（4.92%）/ af01 18214.0（8.42%），与 R22 逐位相同。

**关键发现**：
- **af01 对 TagDir set 映射高度敏感，mode2 最优**：18214.0 → 17305.6（−5.0%），`haHbmRowConflict` 2485 → 1377，`haEvictions` 58912 → 33122，`haHbmEff` 0.5557 → 0.5958；mode1 17023.6 也优于基线且最快，但 `haHbmRowConflict` 1834 高于 mode2。mode3 基本无收益（17802.8），mode4/mode5 居中（17608.52 / 17625.6），mode5_msb21 比 mode5 更差（18096.0）。af01 的收益来自减少脏行回写与冲突，不是靠压缩请求量（RdReq/WrReqs 路径未变）。
- ll17 对全部 5 种 set 模式都不敏感（22017.6～22169.2，均在 ±0.5% 内），`haHbmEff` 全部约 0.8155～0.8159。ll17 的 set 映射不是限制因素。
- d07 对 set 模式在时间上不敏感（13524.8～13622.4），但 HBM 写流量差异巨大：mode3 的 `haHbmWrReqs` 从基线 22098 降到 4545、`haHbmEff` 从 0.1838 降到 0.1038；mode4 反向升到 25462、`haHbmEff` 0.1952。即 d07 的写入合并程度被 set 映射强烈改变，却几乎不反馈到仿真结束时间，说明 d07 的耗时不由 HBM 写带宽决定。
- ll17 的 lock/merge 六个变体与基线**逐位相同**，已核查 `ablate_config_ll17_*.txt` 中 override 确实写入、moon 目录内 config 与统计文件名均带该参数，且 time stamp 为本次运行，属于“该池容量在 ll17 上不构成限制”的真实结果，不是覆盖失败。
- ll17 唯一有效变体是 split（按管道切分池）：21736.264（−1.5% vs 基线），`botEjectFail` 793540 → 585505，`haPqPeak` 88 → 44，`haLockPeak` 90 → 47，但 `haHbmActiveCyc` 8434822 → 8572395、`haHbmEff` 0.8159 → 0.8028。仍是“拿 HBM 效率换返回路径顺畅”的旧模式。

**合规**：未读取、未复制或引用任何 ESL 源码；未修改 ESL 源码或 MoonSim 源码；Step 1 的 54 项检查逐条在同一 shell 直接执行，未包函数或子 shell，未使用 `set -e`；Step 2 与 Step 4A–4D 均故障隔离；本机双跑只复用缓存 `esl_AicReqStimulus_<case>.csv`；导出通过 `[SAFE TO EXPORT]`；ABLATION_r23.md 分号 = 0；汇报文本未出现挂载路径、设备名、绝对路径、用户名、主机名或内部目录树。

