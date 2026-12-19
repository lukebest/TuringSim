Round 22 已收到。开始执行 Step 1。



47/47 项检查全部通过。继续强制重编并确认环境。





Step 1 全部通过。Step 2 在后台启动，我会等它打印出 3 行 CASE_STATUS。





Step 2 三个用例全部成功。Step 3。





Step 3 rc=0。现在启动 Step 4A（6 个变体，串行执行），并等待 6 行 ABL_STATUS。





Step 4A 的 6 行 ABL_STATUS 均已返回，且全部 rc=0。现在启动 Step 4B（6 个变体）。



Step 4B 的 6 行状态全部 rc=0。现在启动 Step 4C（6 个变体）。



18/18 个变体全部完成。现在执行 Step 5。





Step 5 的 rc=0，生成文本中不含分号。现在执行 Step 6。





# Round 22 · Phase 3 Iter 15 汇报

## 1. 执行状态

| Step | 退出码 | 说明 |
| --- | --- | --- |
| Step 1 | 全部 rc=0 | 47 项检查逐条通过；重新编译了 TagDir、L2BufferStub、DmcStub、HaConfig、HomeAgent，并重新链接 memsim 与 simulator |
| Step 2 | rc=0 | 三个用例 `reuse=1`，直接复用 ESL 缓存产物 |
| Step 3 | rc=0 | 已生成 SUMMARY_phase3.md |
| Step 4A | rc=0 | 6/6 个变体完成 |
| Step 4B | rc=0 | 6/6 个变体完成 |
| Step 4C | rc=0 | 6/6 个变体完成 |
| Step 5 | rc=0 | 已生成 ABLATION_r22.md，分号计数 = 0 |
| Step 6 | rc=0 | `[SAFE TO EXPORT] 26 file(s), total=497661 bytes (< 921600)` |

Step 1 补充：`ll17`、`d07`、`af01` 均为 `found=yes`；`sim_bin_rc=0`、`esl_sim_rc=0`；三个用例的缓存 CSV 与日志目录均存在；`df` 的 `Avail=681G`（Size=1007G，Used 29%）。

Step 4 执行方式：4A、4B、4C 三批严格串行，每批都等到该批全部 `ABL_STATUS` 打印完毕才进入下一批；同一 shell 内执行，未使用 `set -e`。由于单批运行时间超过工具前台单次等待上限（600 秒），命令被工具转入后台继续运行；我仍是逐批等待全部行数到齐后才发起下一批，没有并发，也没有提前结束本轮。

## 2. 全部状态行

```
CASE_STATUS case=ll17 reuse=1 stim_sys=on exit_cycle=49000 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=d07 reuse=1 stim_sys=on exit_cycle=35560 esl_rc=0 moon_rc=0 diff_rc=0
CASE_STATUS case=af01 reuse=1 stim_sys=on exit_cycle=42000 esl_rc=0 moon_rc=0 diff_rc=0
```

Step 4A：
```
ABL_STATUS case=ll17 variant=slice moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=slice moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=slice moon_rc=0 diff_rc=0
ABL_STATUS case=ll17 variant=proxy_off moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=proxy_off moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=proxy_off moon_rc=0 diff_rc=0
```

Step 4B：
```
ABL_STATUS case=af01 variant=merge24 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=merge32 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=merge40 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=merge48 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=merge32_lock96 moon_rc=0 diff_rc=0
ABL_STATUS case=af01 variant=merge32_lock192 moon_rc=0 diff_rc=0
```

Step 4C：
```
ABL_STATUS case=d07 variant=merge24 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=merge48 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=merge96 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=merge48_lock192 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=merge96_lock192 moon_rc=0 diff_rc=0
ABL_STATUS case=d07 variant=merge96_lock96 moon_rc=0 diff_rc=0
```

18/18 个变体完成，没有出现 SKIP。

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

## 4. ABLATION_r22.md

```markdown
# Round 22 Phase 3 Config Sweep (baseline = Round 22 global 512-set TagDir hash-fix + shared lock cap 128 defaults)

Variant overrides: `slice`=ha.p_dir_global_set_en=0, `proxy_off`=ha.p_proxy_l2_cache_en=0, `merge24`=ha.p_merge_buffer_capacity=24, `merge32`=ha.p_merge_buffer_capacity=32, `merge40`=ha.p_merge_buffer_capacity=40, `merge48`=ha.p_merge_buffer_capacity=48, `merge96`=ha.p_merge_buffer_capacity=96, `merge32_lock96`=ha.p_merge_buffer_capacity=32 ha.p_ha_lock_capacity=96, `merge32_lock192`=ha.p_merge_buffer_capacity=32 ha.p_ha_lock_capacity=192, `merge48_lock192`=ha.p_merge_buffer_capacity=48 ha.p_ha_lock_capacity=192, `merge96_lock192`=ha.p_merge_buffer_capacity=96 ha.p_ha_lock_capacity=192, `merge96_lock96`=ha.p_merge_buffer_capacity=96 ha.p_ha_lock_capacity=96

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 22071.6 | 19600.0 | 1314.0/1468.045/2558.0/14760.8 | 1140.91/1161.748/2058.87/4407.97 | 235.484/521.55 | 836.751 | 156.915 | 108.874 | 20.611 | 0.8159 | 6882036 | 8434822 |
| slice | 22202.4 | 19600.0 | 1314.8/1471.476/2582.0/14942.4 | 1142.02/1164.218/2065.54/4422.43 | 236.51/528.55 | 838.407 | 141.869 | 108.881 | 20.0 | 0.816 | 6881408 | 8433083 |
| proxy_off | 25803.2 | 19600.0 | 2280.4/3414.593/10370.0/19521.6 | 211.83/979.019/2732.74/3673.49 | 2334.995/9195.53 | 980.983 | 161.231 | 112.459 | 20.0 | 0.8461 | 6881984 | 8133441 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 407 | 5195964 | 1685665 | 1688275 | 9125 | 85506 | 1720360 | 108 | 59239 | 108 | 241 | 16 | 0 | 628 | 49378 | 1562886 | 1360441 | 0 | 0 | 88 | 90 | 5 |
| slice | 409 | 5195274 | 1685725 | 1688343 | 9127 | 85360 | 1720360 | 5 | 6857 | 5 | 241 | 4 | 0 | 603 | 46911 | 1562903 | 1361629 | 0 | 0 | 88 | 90 | 5 |
| proxy_off | 631 | 5196370 | 1684983 | 1688358 | 10541 | 87730 | 1720352 | 99 | 56102 | 99 | 251 | 12 | 0 | 1359 | 108391 | 770213 | 1445656 | 0 | 0 | 88 | 91 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 793540 | 23007 | 54 | 0 | 0 | 860619 | 1450.302 | 312340 | 888274 | 821261 |
| slice | 1/0/0 | 779034 | 22992 | 33 | 0 | 0 | 860569 | 1453.74 | 309137 | 878880 | 827555 |
| proxy_off | 1/0/0 | 1737798 | 22236 | 4762 | 215714 | 0 | 860832 | 3397.575 | 244189 | 595135 | 1347282 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18214.0 | 16800.0 | 170.8/529.551/2186.0/5889.2 | 577.13/973.31/3293.19/6015.37 | 98.062/448.9 | 600.99 | 935.331 | 145.539 | 30.929 | 0.5557 | 3490268 | 6280564 |
| slice | 17921.548 | 16800.0 | 172.4/481.982/1894.4/6358.8 | 557.12/854.049/2874.52/5384.86 | 102.058/461.6 | 532.827 | 851.853 | 148.621 | 23.802 | 0.5918 | 3439080 | 5811497 |
| proxy_off | 60000.0 | 16800.0 | 28.0/1745.201/9917.6/52382.0 | 1133.13/4038.557/14926.93/53504.43 | 888.337/4946.74 | 3463.268 | 5746.549 | 161.662 | 21.891 | 0.3581 | 2293228 | 6403420 |
| merge24 | 15755.6 | 16800.0 | 167.6/287.667/968.0/3204.0 | 447.58/517.984/1206.52/2439.17 | 56.054/193.63 | 332.414 | 504.421 | 146.34 | 34.074 | 0.6169 | 3489356 | 5656203 |
| merge32 | 15033.2 | 16800.0 | 165.2/266.903/908.4/3232.4 | 236.3/338.669/928.52/2567.61 | 60.584/218.16 | 299.185 | 306.356 | 147.534 | 29.86 | 0.6277 | 3491956 | 5562687 |
| merge40 | 15039.244 | 16800.0 | 166.0/288.382/1027.2/3312.4 | 240.2/360.548/1095.32/2852.28 | 67.214/249.48 | 319.491 | 326.13 | 148.081 | 30.082 | 0.6294 | 3492788 | 5549428 |
| merge48 | 17505.6 | 16800.0 | 168.8/451.983/1983.6/5239.6 | 452.02/781.634/2870.07/6704.25 | 84.003/342.25 | 515.889 | 720.118 | 145.742 | 29.379 | 0.5651 | 3491244 | 6178565 |
| merge32_lock96 | 14965.296 | 16800.0 | 166.4/279.934/949.2/3068.0 | 242.42/333.599/911.84/2357.44 | 57.522/201.87 | 319.619 | 277.402 | 144.063 | 29.9 | 0.6269 | 3497084 | 5578093 |
| merge32_lock192 | 15039.6 | 16800.0 | 164.0/244.903/858.4/3333.2 | 206.83/331.814/952.98/3025.2 | 62.124/231.68 | 269.215 | 328.978 | 152.622 | 30.383 | 0.6289 | 3487684 | 5545474 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2485 | 3066739 | 421044 | 427539 | 10317 | 73075 | 423418 | 12926 | 58912 | 12926 | 256 | 208 | 374846 | 3686 | 291788 | 470782 | 654984 | 2037153 | 340622 | 88 | 128 | 62 |
| slice | 3434 | 3022660 | 412986 | 421125 | 11466 | 70330 | 423418 | 6511 | 12006 | 6511 | 256 | 206 | 381011 | 1830 | 145182 | 460562 | 616777 | 1926889 | 364039 | 88 | 128 | 62 |
| proxy_off | 728 | 2016200 | 276300 | 278871 | 5567 | 121322 | 286317 | 371 | 3462 | 371 | 256 | 90 | 404910 | 10724 | 895257 | 635326 | 1631703 | 2617291 | 213373 | 88 | 128 | 62 |
| merge24 | 1626 | 3066913 | 420817 | 425836 | 9367 | 68763 | 423418 | 12812 | 58912 | 12812 | 256 | 202 | 357478 | 4274 | 339897 | 328907 | 404367 | 1399580 | 410521 | 88 | 128 | 24 |
| merge32 | 1969 | 3069641 | 420346 | 426083 | 9832 | 66490 | 423418 | 13137 | 58912 | 13137 | 256 | 208 | 365033 | 3204 | 254071 | 245139 | 276703 | 950831 | 334326 | 88 | 128 | 32 |
| merge40 | 1970 | 3070454 | 420364 | 426103 | 9917 | 66334 | 423418 | 13241 | 58912 | 13241 | 256 | 208 | 369737 | 3149 | 254904 | 255496 | 292715 | 957200 | 280415 | 88 | 128 | 40 |
| merge48 | 3470 | 3068047 | 419727 | 427982 | 11351 | 71886 | 423418 | 13048 | 58912 | 13048 | 256 | 207 | 374297 | 3243 | 259228 | 414126 | 541264 | 1700559 | 316872 | 88 | 128 | 48 |
| merge32_lock96 | 1924 | 3073441 | 421719 | 427217 | 9703 | 66502 | 423418 | 13778 | 58912 | 13778 | 256 | 202 | 327712 | 3267 | 259136 | 314516 | 359206 | 1183872 | 330799 | 88 | 96 | 32 |
| merge32_lock192 | 2013 | 3066598 | 419073 | 425088 | 10115 | 66453 | 423418 | 12603 | 58912 | 12603 | 256 | 209 | 450260 | 3206 | 257253 | 134760 | 130794 | 278158 | 339901 | 88 | 192 | 32 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 573936 | 11858 | 1135 | 26545 | 296599 | 430214 | 1007.71 | 132665 | 235861 | 50616 |
| slice | 1/0/0 | 578032 | 12041 | 1136 | 38338 | 321177 | 427011 | 912.834 | 132193 | 228218 | 50616 |
| proxy_off | 0/12029/12949 | 14378598 | 46757 | 337632 | 1117101 | 4689415 | 392471 | 4331.233 | 168128 | 456413 | 66398 |
| merge24 | 1/0/0 | 62201 | 3555 | 18 | 1240 | 50 | 430151 | 524.758 | 120842 | 170351 | 50475 |
| merge32 | 1/0/0 | 105887 | 5271 | 102 | 1715 | 7231 | 430345 | 483.286 | 121041 | 166425 | 52872 |
| merge40 | 1/0/0 | 184501 | 7167 | 248 | 9293 | 41116 | 430381 | 526.187 | 123280 | 175749 | 50796 |
| merge48 | 1/0/0 | 390569 | 9512 | 668 | 21836 | 152475 | 430296 | 852.737 | 131673 | 219979 | 51880 |
| merge32_lock96 | 1/0/0 | 87189 | 4728 | 42 | 1367 | 6600 | 430626 | 509.351 | 119737 | 169139 | 49162 |
| merge32_lock192 | 1/0/0 | 118122 | 5801 | 61 | 2126 | 7683 | 430084 | 439.388 | 119232 | 159638 | 51691 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13523.6 | 14224.0 | 14.8/17.429/22.8/1854.0 | 336.94/350.083/727.8/1601.83 | 23.638/43.12 | 388.473 | 327.561 | 139.797 | 43.582 | 0.1838 | 176878 | 962456 |
| slice | 13335.104 | 14224.0 | 14.8/17.43/22.8/1854.0 | 336.94/349.528/726.14/1601.83 | 23.623/43.12 | 388.523 | 329.688 | 140.34 | 0.0 | 0.0381 | 112 | 2939 |
| proxy_off | 60000.0 | 14224.0 | 14.8/17.647/22.8/5691.2 | 172.36/236.197/685.55/15554.66 | 25.094/46.52 | 396.094 | 1198.434 | 136.686 | 0.0 | 0.0391 | 94 | 2407 |
| merge24 | 20398.4 | 14224.0 | 14.8/18.042/22.8/7587.2 | 3135.28/3153.42/5981.44/7836.82 | 23.363/43.01 | 494.935 | 2163.416 | 141.825 | 47.321 | 0.1541 | 176872 | 1147620 |
| merge48 | 13924.464 | 14224.0 | 14.8/17.433/22.8/1850.8 | 426.45/472.156/978.56/1746.95 | 23.619/43.12 | 388.619 | 393.405 | 140.264 | 43.988 | 0.1823 | 176872 | 970036 |
| merge96 | 13489.2 | 14224.0 | 14.8/17.427/22.8/1857.6 | 257.99/263.532/626.61/1606.28 | 23.636/43.12 | 388.739 | 315.662 | 139.937 | 44.141 | 0.1839 | 176872 | 961569 |
| merge48_lock192 | 14006.0 | 14224.0 | 14.8/17.433/22.8/1850.8 | 435.34/468.668/876.26/2304.06 | 23.591/43.1 | 389.003 | 390.344 | 140.29 | 44.597 | 0.1806 | 176872 | 979616 |
| merge96_lock192 | 13409.608 | 14224.0 | 14.8/17.427/22.8/1857.6 | 258.54/263.471/530.42/1606.28 | 23.601/43.12 | 388.626 | 315.042 | 139.887 | 44.207 | 0.1812 | 176872 | 976259 |
| merge96_lock96 | 13465.2 | 14224.0 | 14.8/17.43/22.8/1880.0 | 214.62/263.428/671.64/1626.85 | 23.654/43.13 | 390.444 | 316.006 | 139.748 | 43.768 | 0.1831 | 176872 | 966187 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2 | 164527 | 12349 | 12363 | 19 | 60360 | 44 | 22098 | 22106 | 22098 | 8 | 116 | 0 | 6291 | 490839 | 45332 | 64418 | 1078673 | 723195 | 88 | 128 | 62 |
| slice | 0 | 77 | 35 | 35 | 0 | 613 | 44 | 0 | 0 | 0 | 8 | 0 | 0 | 33 | 2498 | 44800 | 62871 | 1054918 | 723195 | 88 | 128 | 62 |
| proxy_off | 0 | 69 | 25 | 25 | 0 | 509 | 35 | 0 | 0 | 0 | 8 | 0 | 0 | 22 | 1482 | 587894 | 1158421 | 1987745 | 146301 | 88 | 128 | 62 |
| merge24 | 0 | 165265 | 11607 | 11621 | 17 | 85849 | 44 | 22098 | 22106 | 22098 | 8 | 95 | 0 | 7454 | 593942 | 616269 | 981532 | 2954103 | 733107 | 88 | 128 | 24 |
| merge48 | 1 | 164849 | 12022 | 12032 | 12 | 61149 | 44 | 22098 | 22106 | 22098 | 8 | 106 | 0 | 6251 | 489427 | 153060 | 205862 | 1392464 | 727027 | 88 | 128 | 48 |
| merge96 | 0 | 164138 | 12734 | 12744 | 15 | 60298 | 44 | 22098 | 22106 | 22098 | 8 | 114 | 0 | 6355 | 504687 | 28463 | 44656 | 1090707 | 688708 | 88 | 128 | 96 |
| merge48_lock192 | 1 | 164903 | 11968 | 11976 | 16 | 61291 | 44 | 22098 | 22106 | 22098 | 8 | 118 | 0 | 6317 | 496946 | 27479 | 13274 | 354403 | 727027 | 88 | 192 | 48 |
| merge96_lock192 | 0 | 164417 | 12455 | 12464 | 15 | 60578 | 44 | 22098 | 22106 | 22098 | 8 | 105 | 0 | 6459 | 505689 | 4255 | 569 | 18569 | 688821 | 88 | 192 | 96 |
| merge96_lock96 | 0 | 163926 | 12946 | 12956 | 14 | 60266 | 44 | 22098 | 22106 | 22098 | 8 | 115 | 0 | 6496 | 516276 | 179621 | 248653 | 1835274 | 688711 | 88 | 96 | 96 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6396 | 76 | 0 | 0 | 0 | 380088 | 452.341 | 1088 | 0 | 107 |
| slice | 1/0/0 | 5137 | 36 | 0 | 0 | 0 | 368998 | 452.355 | 1088 | 0 | 107 |
| proxy_off | 0/33331/16348 | 34776271 | 21071 | 596446 | 1623353 | 18138214 | 91145 | 576.225 | 1004 | 0 | 107 |
| merge24 | 1/0/0 | 319 | 0 | 0 | 0 | 0 | 380080 | 569.602 | 1089 | 0 | 107 |
| merge48 | 1/0/0 | 5173 | 37 | 0 | 0 | 0 | 380078 | 452.361 | 1089 | 0 | 107 |
| merge96 | 1/0/0 | 7564 | 89 | 0 | 0 | 228 | 380097 | 452.378 | 1086 | 0 | 107 |
| merge48_lock192 | 1/0/0 | 4954 | 55 | 0 | 0 | 0 | 380076 | 452.149 | 1089 | 0 | 107 |
| merge96_lock192 | 1/0/0 | 7399 | 70 | 0 | 0 | 93 | 380101 | 452.382 | 1085 | 0 | 107 |
| merge96_lock96 | 1/0/0 | 7064 | 81 | 0 | 0 | 216 | 380093 | 453.175 | 1087 | 0 | 107 |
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

| 文件 | 字节 | sanitize |
| --- | ---: | --- |
| SUMMARY_phase3.md | 1236 | SAFE |
| ABLATION_r22.md | 13436 | SAFE |
| REPORT_ll17.md | 17187 | SAFE |
| DIFF_ll17.json | 41635 | SAFE |
| REPORT_d07.md | 16855 | SAFE |
| DIFF_d07.json | 40439 | SAFE |
| REPORT_af01.md | 17329 | SAFE |
| DIFF_af01.json | 41728 | SAFE |
| REPORT_ll17_slice.md | 17168 | SAFE |
| REPORT_d07_slice.md | 16774 | SAFE |
| REPORT_af01_slice.md | 17330 | SAFE |
| REPORT_ll17_proxy_off.md | 17251 | SAFE |
| REPORT_af01_proxy_off.md | 17436 | SAFE |
| REPORT_d07_proxy_off.md | 16971 | SAFE |
| REPORT_af01_merge24.md | 17279 | SAFE |
| REPORT_af01_merge32.md | 17289 | SAFE |
| REPORT_af01_merge40.md | 17314 | SAFE |
| REPORT_af01_merge48.md | 17320 | SAFE |
| REPORT_af01_merge32_lock96.md | 17291 | SAFE |
| REPORT_af01_merge32_lock192.md | 17294 | SAFE |
| REPORT_d07_merge24.md | 16844 | SAFE |
| REPORT_d07_merge48.md | 16854 | SAFE |
| REPORT_d07_merge96.md | 16854 | SAFE |
| REPORT_d07_merge48_lock192.md | 16846 | SAFE |
| REPORT_d07_merge96_lock192.md | 16846 | SAFE |
| REPORT_d07_merge96_lock96.md | 16853 | SAFE |

共 26 个文件、497,661 字节 < 921,600，无 `REMOVED_UNSAFE`，未包含 CSV、`*_meta.txt` 或原始日志。

## 7. 数据要点与合规自检

**基线变化（相对 R21）**：ll17 22202.4 → 22071.6（−0.6%，diff 13.28% → 12.61%）；af01 17921.548 → 18214.0（+1.6%，diff 6.68% → 8.42%）；d07 13335.104 → 13523.6（+1.4%，diff 6.25% → 4.92%）。全局 512-set 加哈希修正对 ll17 略有收益、对 af01/d07 略有回退，整体接近持平，不是明显改进。

**关键发现**：
- **af01 merge32 是明确的容量最优点**：15033.2 ns，低于 ESL 16800（−10.5%），P95 908.4，`haHbmEff` 0.5557 → 0.6277，`botEjectFail` 573936 → 105887，`dio3dTxBlocked` 296599 → 7231。相邻点中 merge24 为 15755.6、merge40 为 15039.244、merge48 为 17505.6，曲线呈明显谷形，40 与 32 基本同分，48 起恶化。
- af01 的锁容量在 merge32 下不构成限制：merge32_lock96 为 14965.296、merge32_lock192 为 15039.6，与 merge32 的 15033.2 同档；`haLockFull` 在 lock192 时仅 278158，说明锁已不是瓶颈。
- af01 `slice`（3-slice）17921.548 优于 global 18214.0（−1.6%），即本轮全局哈希修正后 af01 仍偏好在 3-slice 下运行。ll17 则相反（global 22071.6 vs slice 22202.4）。
- **d07 的最优点在 merge96 附近**：merge24 20398.4（恶化）、merge48 13924.464、merge96 13489.2、merge96_lock192 13409.608（本轮最快）、merge96_lock96 13465.2。锁表在 d07 上影响很小，`haLockFull` 在 lock192 下即降到 18569。
- **proxy_off 在三用例上都不可用**：ll17 25803.2、af01 与 d07 均触顶 60000.0 ns 未完成排空（af01 `drained=0`、`inFlightAtEnd=12029`、`leakedFlits=12949`；d07 `inFlightAtEnd=33331`、`leakedFlits=16348`）。这三条是仿真未收敛的结果，不能作为性能对比数据使用，只说明 `p_proxy_l2_cache_en=1` 是必要配置，不能关闭。
- d07 在 global 下 HBM 写流量为 22098（slice 下为 0），与 R21 观察一致：tag/dir 布局改变脏行回写时机。

**合规**：未读取、未复制或引用任何 ESL 源码；未修改 ESL 源码或 MoonSim 源码；Step 1 的 47 项检查逐条在同一 shell 直接执行，未包函数或子 shell；未使用 `set -e`；Step 2 与 Step 4A/4B/4C 均有故障隔离，无 SKIP；本机双跑只复用缓存 `esl_AicReqStimulus_<case>.csv`；导出通过 `[SAFE TO EXPORT]`；ABLATION_r22.md 分号 = 0；汇报文本不含挂载路径、设备名、绝对路径、用户名、主机名或内部目录树。
