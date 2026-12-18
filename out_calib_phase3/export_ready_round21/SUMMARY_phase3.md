# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 17921.548 (1) | 481.982 / 1894.4 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13335.104 (1) | 17.43 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 22202.4 (1) | 1471.476 / 2582.0 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635534/639374/12006/6511 | 846925.2 vs 846926.0 | 6639.5 vs 9336.5 | 423418/6511 vs 423420/9157 | 859715 vs 865630 | 38338/321177 |
| d07 | 469/1106844/0/0 | 737451.2 vs 700904.0 | 151.0 vs 15325.9 | 44/0 vs 45/15890 | 46 vs 32820 | 0/0 |
| ll17 | 2581054/1097/6857/5 | 860362.0 vs 860362.2 | 160.5 vs 316.2 | 1720360/5 vs 1720363/98 | 1720366 vs 1720552 | 0/0 |
