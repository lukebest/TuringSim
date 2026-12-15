# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 17506.216 (1) | 443.178 / 1725.2 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13504.4 (1) | 17.429 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 26268.4 (1) | 2488.437 / 8472.4 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635523/642152/56317/12098 | 846925.5 vs 846926.0 | 12216.2 vs 9336.5 | 423420/12098 vs 423420/9157 | 870811 vs 865630 | 67170/268478 |
| d07 | 468/1117934/22075/22070 | 737451.2 vs 700904.0 | 22217.8 vs 15325.9 | 44/22070 vs 45/15890 | 44400 vs 32820 | 0/0 |
| ll17 | 2581060/1146/59259/93 | 860362.0 vs 860362.2 | 228.5 vs 316.2 | 1720360/93 vs 1720363/98 | 1720524 vs 1720552 | 200892/0 |
