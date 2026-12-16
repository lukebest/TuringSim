# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 18666.8 (1) | 527.084 / 2614.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13382.4 (1) | 17.427 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 27826.688 (1) | 2501.157 / 10401.6 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635527/642870/56317/13656 | 846925.5 vs 846926.0 | 13775.0 vs 9336.5 | 423419/13656 vs 423420/9157 | 873681 vs 865630 | 92885/693662 |
| d07 | 469/1117937/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44412 vs 32820 | 0/17513 |
| ll17 | 2581060/1146/59363/93 | 860362.0 vs 860362.2 | 228.5 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 7492/0 |
