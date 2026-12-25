# Round 31 Phase 3 HBM Queue Depth Sweep (SLLC stream default + COC ioPortId subchannel)

Variant overrides: hbm_q512 uses hbm.rd_queue_depth=512 hbm.wr_queue_depth=512 hbm.wr_drain_high=384 hbm.wr_drain_low=128

Baseline uses txPldPackMode=2 (multi-lane continuous stream, 1-lane whole-flit) and Coc ioSubChannel aligned to daw.ioPortId, keeping R29 HA/COC defaults unchanged.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18675.2 | 19488.0 | 701.2/727.314/1200.8/4129.6 | 17.2/1870.0 | 597.7/617.074/1063.07/2711.05 | 47.683/91.48/421.55 | 471.884 | 107.6 | 115.716 | 20.0 | 0.8915 | 6882050 | 7719265 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 705 | 5202370 | 1678975 | 1683355 | 11723 | 79226 | 1720359 | 110 | 59201 | 110 | 256 | 16 | 20 | 443 | 34461 | 1483625 | 1108573 | 0 | 0 | 88 | 90 | 5 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 121 | 98 | 0 | 0 | 0.5201 | 19.433 | 28 | 0 | 860620 | 709.152 | 315262 | 1159920 | 162832 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13672.8 | 14224.4 | 14.8/16.94/22.8/1226.0 | 2.4/902.4 | 340.82/354.569/706.12/1878.72 | 23.232/42.97/209.94 | 186.039 | 327.246 | 136.034 | 46.249 | 0.1821 | 176876 | 971379 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 165031 | 11845 | 11857 | 20 | 60648 | 44 | 22098 | 22106 | 22098 | 8 | 133 | 0 | 6257 | 486140 | 4920 | 0 | 177585 | 722538 | 71 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 12290 | 29 | 0 | 0 | 0.057 | 19.032 | 21 | 0 | 380090 | 345.827 | 1124 | 0 | 0 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 27140.8 | 16800.4 | 174.0/2245.186/11864.0/17780.0 | 45.6/977.6 | 5404.32/5627.323/13201.1/16417.01 | 304.028/2019.16/17275.26 | 2628.554 | 5279.719 | 158.311 | 35.209 | 0.4007 | 3475562 | 8674136 |
| hbm_q512 | 25500.0 | 16800.4 | 173.2/1835.021/10565.2/16435.6 | 45.6/1037.2 | 3503.91/4593.636/11646.53/15038.69 | 248.805/1573.18/16052.34 | 2151.423 | 4340.599 | 159.332 | 35.966 | 0.4261 | 3475928 | 8156690 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1991 | 3054862 | 418709 | 424640 | 9980 | 113716 | 423417 | 11088 | 58912 | 11088 | 256 | 194 | 768994 | 7986 | 644026 | 506531 | 2469 | 3988615 | 404222 | 88 | 192 | 62 |
| hbm_q512 | 2408 | 3056705 | 416815 | 423619 | 10864 | 105098 | 423418 | 11134 | 58912 | 11134 | 477 | 208 | 0 | 7687 | 616568 | 490201 | 936 | 3810070 | 404361 | 88 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 2339201 | 20112 | 16749 | 158811 | 0.1805 | 32.029 | 27940 | 1279151 | 429350 | 4428.598 | 107340 | 310395 | 33732 |
| hbm_q512 | 1/0/0 | 1941125 | 19519 | 9403 | 137970 | 0.1921 | 30.226 | 27223 | 1102024 | 429367 | 3610.86 | 105004 | 292664 | 33469 |
