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
