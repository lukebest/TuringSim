# Round 20 Phase 3 Config Sweep (baseline = new Round 20 shared-pool defaults)

Variant overrides: `split`=ha.p_ha_shared_pools=0, `miss74`=ha.p_miss_buf_capacity=74, `miss104`=ha.p_miss_buf_capacity=104, `pq112`=ha.p_protocol_que_depth=112, `ingress2`=ha.p_ingress_queue_num=2, `lock128`=ha.p_lock_table_capacity=128, `lock256`=ha.p_lock_table_capacity=256, `merge96`=ha.p_merge_buffer_capacity=96, `merge32`=ha.p_merge_buffer_capacity=32

## Case ll17

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 22104.892 | 19600.0 | 1314.0/1470.551/2567.2/15360.8 | 1142.02/1163.528/2062.2/4429.65 | 236.182/521.32 | 837.932 | 147.568 | 108.862 | 20.837 | 0.8156 | 6881924 | 8437361 |
| split | 21607.272 | 19600.0 | 1353.6/1476.532/2552.4/13240.8 | 1193.73/1231.489/2222.89/4876.68 | 174.69/297.1 | 882.679 | 144.863 | 106.515 | 21.262 | 0.8035 | 6881932 | 8564837 |
| miss74 | 23480.0 | 19600.0 | 2042.8/2084.9/3769.2/10756.8 | 1927.66/1965.281/3637.35/6874.38 | 46.661/90.76 | 1371.68 | 146.451 | 102.119 | 20.0 | 0.7287 | 6881932 | 9444654 |
| miss104 | 21599.2 | 19600.0 | 917.2/1475.855/5619.6/14519.6 | 672.21/689.55/1252.67/2649.34 | 714.434/4683.46 | 524.651 | 184.776 | 119.43 | 23.259 | 0.8739 | 6881932 | 7874858 |
| pq112 | 22148.4 | 19600.0 | 1340.8/1486.44/2637.2/14852.4 | 1166.49/1182.613/2103.9/4481.92 | 232.799/558.58 | 850.831 | 149.41 | 109.238 | 21.09 | 0.8143 | 6881924 | 8451055 |
| ingress2 | 22150.8 | 19600.0 | 1314.4/1463.824/2569.2/14338.8 | 1139.25/1160.59/2059.98/4404.63 | 232.524/528.82 | 835.966 | 147.595 | 108.859 | 20.0 | 0.8162 | 6881932 | 8431250 |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 412 | 5195573 | 1685939 | 1688537 | 9183 | 85511 | 1720360 | 91 | 242 | 20 | 0 | 613 | 47469 | 1562889 | 1361537 | 0 | 0 | 88 | 90 | 5 |
| split | 282 | 5193481 | 1688169 | 1689960 | 8333 | 86243 | 1720360 | 92 | 176 | 20 | 0 | 573 | 46337 | 1568659 | 1488442 | 0 | 0 | 44 | 47 | 3 |
| miss74 | 165 | 5188107 | 1693660 | 1694886 | 6766 | 92528 | 1720360 | 92 | 236 | 20 | 0 | 427 | 32701 | 1577407 | 1690438 | 0 | 0 | 88 | 77 | 5 |
| miss104 | 943 | 5203626 | 1677363 | 1682952 | 12510 | 82517 | 1720360 | 92 | 256 | 20 | 845 | 967 | 76311 | 1529088 | 1119950 | 0 | 0 | 88 | 106 | 5 |
| pq112 | 469 | 5195709 | 1685746 | 1688432 | 9296 | 85663 | 1720360 | 91 | 244 | 20 | 0 | 636 | 51510 | 1554369 | 1355704 | 0 | 0 | 112 | 90 | 5 |
| ingress2 | 411 | 5195605 | 1685916 | 1688494 | 9192 | 85388 | 1720360 | 92 | 240 | 20 | 0 | 598 | 46931 | 1556409 | 3094900 | 0 | 0 | 88 | 90 | 5 |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 777308 | 23130 | 19 | 0 | 0 | 860616 | 1452.812 | 309963 | 879054 | 828603 |
| split | 1/0/0 | 572737 | 18858 | 9 | 0 | 0 | 860617 | 1458.847 | 313603 | 893453 | 818063 |
| miss74 | 1/0/0 | 0 | 0 | 0 | 0 | 0 | 860617 | 2067.323 | 299469 | 818068 | 1007680 |
| miss104 | 1/0/0 | 1281189 | 29260 | 397 | 111 | 0 | 860617 | 1458.186 | 269961 | 734413 | 973453 |
| pq112 | 1/0/0 | 800726 | 23119 | 77 | 0 | 0 | 860616 | 1468.724 | 312444 | 877369 | 840536 |
| ingress2 | 1/0/0 | 811697 | 23955 | 78 | 0 | 0 | 860617 | 1446.135 | 312252 | 885816 | 820410 |

## Case af01

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 18316.4 | 16800.0 | 166.0/453.102/1968.0/6861.2 | 398.1/863.408/3358.8/6258.89 | 122.81/626.77 | 466.945 | 918.886 | 150.006 | 31.897 | 0.5644 | 3479814 | 6166044 |
| split | 18806.8 | 16800.0 | 172.8/638.6/3000.4/10048.0 | 587.69/1182.581/3580.64/6241.65 | 196.135/1076.42 | 614.216 | 1410.658 | 141.729 | 35.383 | 0.5384 | 3478490 | 6460382 |
| lock128 | 17016.4 | 16800.0 | 171.6/458.52/1852.8/5494.8 | 530.43/784.067/2268.48/4120.52 | 95.26/410.41 | 510.335 | 772.611 | 148.053 | 32.33 | 0.5917 | 3485864 | 5891504 |
| lock256 | 17808.124 | 16800.0 | 166.4/433.743/1862.4/9964.8 | 462.03/953.029/3382.7/5638.4 | 147.123/791.24 | 408.342 | 1106.375 | 151.264 | 35.369 | 0.57 | 3476150 | 6098847 |
| merge96 | n/a | n/a | n/a/n/a/n/a/n/a | n/a/n/a/n/a/n/a | n/a/n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 2670 | 3058348 | 418796 | 425748 | 10736 | 74960 | 423419 | 11610 | 256 | 203 | 449153 | 4047 | 321226 | 312918 | 272736 | 1199513 | 304830 | 88 | 192 | 62 |
| split | 1883 | 3057358 | 419249 | 424742 | 9465 | 79499 | 423419 | 11444 | 256 | 205 | 12700 | 4902 | 392104 | 446857 | 717209 | 2056224 | 374940 | 44 | 96 | 62 |
| lock128 | 1608 | 3064290 | 419966 | 425068 | 9496 | 70990 | 423418 | 12366 | 256 | 208 | 376113 | 4022 | 320205 | 448338 | 587651 | 1902680 | 362693 | 88 | 128 | 62 |
| lock256 | 1946 | 3055571 | 418633 | 424256 | 9859 | 74000 | 423419 | 11152 | 256 | 192 | 456005 | 4433 | 356288 | 316775 | 105997 | 789987 | 360235 | 88 | 256 | 62 |
| merge96 | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 533847 | 10277 | 1023 | 43373 | 303641 | 429541 | 855.121 | 126747 | 208815 | 51389 |
| split | 1/0/0 | 1196244 | 19456 | 2935 | 133813 | 1027469 | 429439 | 1225.249 | 122997 | 241320 | 49425 |
| lock128 | 1/0/0 | 532615 | 11874 | 922 | 31338 | 284418 | 429912 | 865.98 | 131857 | 226764 | 50616 |
| lock256 | 1/0/0 | 660348 | 12157 | 1184 | 73415 | 329208 | 429350 | 816.576 | 125968 | 204033 | 51352 |
| merge96 | n/a/n/a/n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a |

## Case d07

### Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 13633.6 | 14224.0 | 14.8/17.431/22.8/1854.0 | 337.49/349.858/641.07/1668.0 | 23.606/43.12 | 388.699 | 326.688 | 139.809 | 44.718 | 0.181 | 176648 | 975844 |
| split | 13386.4 | 14224.0 | 14.8/17.426/22.8/1852.8 | 198.49/210.72/470.38/1601.28 | 23.584/43.1 | 388.275 | 314.654 | 139.544 | 44.132 | 0.1806 | 176648 | 978379 |
| merge32 | n/a | n/a | n/a/n/a/n/a/n/a | n/a/n/a/n/a/n/a | n/a/n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a |

### HBM & HA Pool Counters

| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 4 | 164520 | 12124 | 12134 | 13 | 60592 | 44 | 22070 | 8 | 112 | 0 | 6356 | 504449 | 5354 | 1803 | 79660 | 723195 | 88 | 192 | 62 |
| split | 1 | 163917 | 12730 | 12737 | 14 | 60627 | 44 | 22070 | 8 | 103 | 0 | 6600 | 524416 | 4498 | 1188 | 21719 | 604474 | 44 | 96 | 62 |
| merge32 | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a |

### Ring / COC / Drain Counters

| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 6414 | 69 | 0 | 0 | 0 | 380083 | 452.627 | 1088 | 0 | 107 |
| split | 1/0/0 | 7342 | 94 | 0 | 0 | 19512 | 380092 | 452.323 | 1086 | 0 | 107 |
| merge32 | n/a/n/a/n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a |
