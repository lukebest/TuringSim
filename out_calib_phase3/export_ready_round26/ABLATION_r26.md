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
