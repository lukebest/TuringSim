# Round 28 Phase 3 Config Sweep (512-set directory, per-pipe pools, proxy writeback L2 allocation)

Variant overrides: `sharedpools`=ha.p_ha_shared_pools=1, `pipe0`=ha.p_pipelineDepth=0 ha.p_pipeline2_delay=0

Note: baseline uses new per-pipe defaults and d07 baseline has no variant.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 23642.0 | 19488.0 | 1125.2/1866.139/6972.8/14878.4 | 10.4/10956.4 | 823.43/853.037/1516.21/3205.9 | 940.379/5766.9/11288.14 | 630.934 | 197.855 | 110.378 | 20.0 | 0.8495 | 6881708 | 8101084 |
| sharedpools | 31032.4 | 19488.0 | 5525.2/5577.397/10548.0/20358.8 | 6.4/13464.0 | 5407.1/5450.987/10414.99/14265.29 | 45.409/89.22/121.78 | 3699.06 | 283.423 | 92.396 | 20.0 | 0.5022 | 6881718 | 13701926 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 466 | 5197527 | 1683715 | 1686441 | 9807 | 85420 | 1720360 | 57 | 59281 | 107 | 252 | 12 | 0 | 1196 | 95416 | 1514572 | 1236771 | 0 | 0 | 88 | 91 | 5 |
| sharedpools | 29 | 5175205 | 1706484 | 1706770 | 3205 | 125362 | 1720361 | 58 | 59250 | 109 | 172 | 12 | 0 | 455 | 35286 | 1630843 | 2447526 | 0 | 0 | 88 | 93 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 1674557 | 44867 | 3863 | 112008 | 0 | 860618 | 1848.458 | 280246 | 782467 | 940338 |
| sharedpools | 1/0/0 | 0 | 0 | 0 | 0 | 0 | 860619 | 5560.609 | 296998 | 733105 | 1350447 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 17424.0 | 16800.4 | 164.8/364.056/1569.2/8891.6 | 44.8/989.2 | 289.12/661.041/2830.04/5096.85 | 99.165/454.99/8393.46 | 380.958 | 722.015 | 157.29 | 33.013 | 0.5872 | 3442188 | 5862397 |
| pipe0 | 17468.408 | 16800.4 | 156.0/323.356/1132.8/7471.6 | 45.6/1044.4 | 283.0/587.513/2376.34/5997.01 | 94.557/412.06/6990.76 | 330.533 | 676.841 | 161.854 | 34.63 | 0.6008 | 3442122 | 5729358 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2118 | 3026776 | 413294 | 419504 | 10195 | 70317 | 423418 | 6909 | 61788 | 13753 | 256 | 204 | 683447 | 2855 | 225747 | 138367 | 145 | 1274075 | 290529 | 88 | 192 | 62 |
| pipe0 | 1765 | 3027400 | 412957 | 418679 | 9919 | 69136 | 423417 | 6901 | 61813 | 13780 | 256 | 175 | 770864 | 2889 | 232731 | 115288 | 143 | 1094835 | 324822 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 471569 | 11689 | 836 | 35951 | 241838 | 430617 | 677.646 | 106942 | 162824 | 44952 |
| pipe0 | 1/0/0 | 529107 | 13725 | 925 | 35335 | 248118 | 430652 | 596.557 | 98867 | 145030 | 39645 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 14002.8 | 14224.4 | 14.8/17.424/22.8/1854.4 | 2.4/1380.4 | 338.05/350.189/642.18/1673.01 | 23.602/43.12/94.17 | 388.518 | 326.114 | 140.29 | 47.501 | 0.1489 | 102920 | 691133 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 95848 | 7072 | 7074 | 7 | 60410 | 44 | 12854 | 25655 | 25647 | 8 | 108 | 0 | 4487 | 359506 | 4239 | 584 | 92356 | 723200 | 88 | 192 | 62 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6517 | 81 | 0 | 0 | 0 | 381791 | 452.482 | 1074 | 0 | 107 |
