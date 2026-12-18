# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 18806.8 (1) | 638.6 / 3000.4 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13386.4 (1) | 17.426 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 21607.272 (1) | 1476.532 / 2552.4 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635529/641802/56316/11444 | 846925.2 vs 846926.0 | 11564.0 vs 9336.5 | 423419/11444 vs 423420/9157 | 869411 vs 865630 | 133813/1027469 |
| d07 | 469/1117938/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44416 vs 32820 | 0/19512 |
| ll17 | 2581057/1145/59201/92 | 860362.0 vs 860362.2 | 226.8 vs 316.2 | 1720360/92 vs 1720363/98 | 1720520 vs 1720552 | 0/0 |
