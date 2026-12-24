# Round 30 Phase 3 SLLC txPLD Packing Sweep (mode 1 default vs mode 2 stream)

Variant overrides: sllc_stream uses sllcPackMode=2 (continuous payload-unit stream across PHY cycles)

Baseline uses txPldPackMode=1 (whole-flit DAT-pair coalescing + 1-cycle control aging), keeping R29 HA/COC defaults unchanged.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 20993.2 | 19488.0 | 740.4/948.843/2005.2/12489.2 | 12.4/8938.8 | 596.04/618.709/1080.31/2646.01 | 262.87/709.14/9422.33 | 473.057 | 138.356 | 115.653 | 20.827 | 0.8871 | 6882034 | 7758243 |
| sllc_stream | 18680.0 | 19488.0 | 701.2/727.039/1200.0/4152.0 | 17.2/1874.0 | 597.7/616.848/1062.51/2560.93 | 47.629/91.47/309.71 | 471.745 | 112.452 | 115.714 | 20.0 | 0.8917 | 6882034 | 7718082 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 695 | 5202331 | 1679008 | 1683345 | 11585 | 80083 | 1720359 | 108 | 59264 | 108 | 256 | 16 | 20 | 614 | 48039 | 1479345 | 1107152 | 0 | 0 | 88 | 90 | 5 |
| sllc_stream | 704 | 5202086 | 1679244 | 1683571 | 11637 | 79218 | 1720359 | 108 | 59201 | 108 | 256 | 16 | 20 | 444 | 34645 | 1484191 | 1109086 | 0 | 0 | 88 | 90 | 5 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 536773 | 15808 | 0 | 0 | 0.4627 | 22.78 | 33 | 0 | 860620 | 930.753 | 284931 | 935849 | 545810 |
| sllc_stream | 1/0/0 | 107 | 80 | 0 | 0 | 0.52 | 19.43 | 28 | 0 | 860619 | 708.874 | 315276 | 1161083 | 162178 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18050.0 | 16800.4 | 154.8/369.553/1550.8/9854.8 | 46.4/1044.0 | 275.22/703.28/3178.09/5707.34 | 105.209/485.44/9389.76 | 377.966 | 784.15 | 160.649 | 32.643 | 0.5706 | 3489680 | 6116109 |
| sllc_stream | 17802.4 | 16800.4 | 154.0/379.299/1771.6/8586.0 | 46.0/1126.0 | 231.85/689.335/3098.03/5580.02 | 100.639/438.76/8172.41 | 397.094 | 734.179 | 160.657 | 31.512 | 0.5725 | 3491110 | 6098340 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2743 | 3068295 | 418642 | 426075 | 11080 | 73707 | 423418 | 12853 | 58912 | 12853 | 256 | 198 | 769902 | 4261 | 341929 | 151658 | 136 | 1335240 | 297942 | 88 | 192 | 62 |
| sllc_stream | 3187 | 3069397 | 418526 | 426805 | 11652 | 72789 | 423417 | 13032 | 58912 | 13032 | 256 | 209 | 772687 | 3919 | 313491 | 164967 | 127 | 1313353 | 263034 | 88 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 501662 | 10207 | 952 | 64969 | 0.2724 | 25.776 | 14182 | 284326 | 430193 | 688.947 | 91078 | 145610 | 34972 |
| sllc_stream | 1/0/0 | 446870 | 10255 | 976 | 40714 | 0.2762 | 22.446 | 13459 | 222710 | 430253 | 708.432 | 86596 | 145168 | 31756 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13554.4 | 14224.4 | 14.8/16.932/22.8/1226.0 | 2.4/908.0 | 330.27/342.71/628.28/1626.3 | 23.225/42.97/95.2 | 186.115 | 319.161 | 135.933 | 44.734 | 0.1821 | 176882 | 971501 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 164668 | 12214 | 12221 | 13 | 60583 | 44 | 22098 | 22106 | 22098 | 8 | 126 | 0 | 6347 | 502210 | 3760 | 0 | 79093 | 722806 | 58 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6002 | 66 | 0 | 0 | 0.0575 | 19.025 | 21 | 0 | 380080 | 343.929 | 1124 | 0 | 0 |
