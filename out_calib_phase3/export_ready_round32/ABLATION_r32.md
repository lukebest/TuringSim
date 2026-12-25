# Round 32 Phase 3 HBM Queue Depth Sweep (SLLC mode 3 segmented default + COC subchannel restored)

Variant overrides: hbm_q512 uses hbm.rd_queue_depth=512 hbm.wr_queue_depth=512 hbm.wr_drain_high=384 hbm.wr_drain_low=128

Baseline uses txPldPackMode=3 (per-lane 769b fixed priority with 152b segmented DAT) and Coc id modulo subchannel restored, keeping R29 HA/COC defaults unchanged.

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18644.904 | 19488.0 | 702.0/726.779/1201.2/4064.0 | 17.2/1866.4 | 598.81/616.556/1063.63/2607.08 | 47.719/91.58/289.96 | 471.552 | 112.446 | 115.711 | 20.0 | 0.892 | 6882042 | 7715294 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 702 | 5202562 | 1678778 | 1683155 | 11605 | 79205 | 1720359 | 109 | 59201 | 109 | 256 | 16 | 20 | 452 | 35550 | 1483471 | 1108700 | 0 | 0 | 88 | 90 | 5 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 152 | 105 | 0 | 0 | 0.521 | 19.764 | 31 | 0 | 860619 | 708.612 | 318127 | 1165222 | 159654 |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13551.6 | 14224.4 | 14.8/16.932/22.8/1226.0 | 2.4/908.0 | 330.27/342.673/627.17/1626.3 | 23.225/42.97/95.2 | 186.115 | 319.135 | 135.933 | 44.563 | 0.1815 | 176882 | 974327 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 0 | 164686 | 12196 | 12204 | 13 | 60579 | 44 | 22098 | 22106 | 22098 | 8 | 146 | 0 | 6362 | 504108 | 3779 | 0 | 78801 | 722806 | 58 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 5977 | 62 | 0 | 0 | 0.0575 | 19.039 | 22 | 0 | 380081 | 343.929 | 1124 | 0 | 0 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s2 COC P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95/Max | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 17607.408 | 16800.4 | 154.0/335.823/1319.6/6255.6 | 46.4/1085.6 | 230.19/596.055/2624.88/5763.49 | 85.494/330.63/5939.03 | 359.16 | 643.377 | 160.906 | 32.159 | 0.5862 | 3491656 | 5956190 |
| hbm_q512 | 17204.8 | 16800.4 | 154.4/318.471/1291.6/4886.8 | 45.6/1096.4 | 232.41/550.769/2322.97/4417.98 | 88.263/359.18/4369.63 | 332.327 | 611.918 | 161.532 | 32.484 | 0.5923 | 3490886 | 5893539 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2729 | 3070328 | 418599 | 426073 | 11050 | 71094 | 423418 | 13100 | 58912 | 13100 | 256 | 208 | 772684 | 3882 | 312349 | 148746 | 116 | 1190162 | 264640 | 88 | 192 | 62 |
| hbm_q512 | 3057 | 3070948 | 416881 | 425080 | 11940 | 70784 | 423417 | 13004 | 58912 | 13004 | 477 | 272 | 0 | 3943 | 320305 | 143972 | 120 | 1133010 | 274510 | 88 | 192 | 62 |

### Ring / SLLC / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcPldUtil | sllcAvgDatCyc | sllcMaxDatCyc | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 340807 | 8648 | 673 | 20896 | 0.2793 | 21.093 | 5377 | 202603 | 430295 | 621.642 | 84443 | 134262 | 32059 |
| hbm_q512 | 1/0/0 | 400993 | 9638 | 844 | 24649 | 0.2858 | 21.42 | 3837 | 221940 | 430236 | 587.025 | 86265 | 135600 | 30186 |
