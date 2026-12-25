# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 27140.8 (1) | 2245.186 / 11864.0 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13672.8 (1) | 16.94 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 18675.2 (1) | 727.314 / 1200.8 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635518/641713/58912/11088 | 846925.2 vs 846926.0 | 11196.0 vs 9336.5 | 423417/11088 vs 423420/9157 | 869047 vs 865574 | 158811/1279151 |
| d07 | 388/1117936/22106/22098 | 737451.2 vs 701159.1 | 22205.0 vs 15321.0 | 44/22098 vs 45/15890 | 44411 vs 32836 | 0/0 |
| ll17 | 2581048/1148/59201/110 | 860362.0 vs 860363.0 | 239.8 vs 318.0 | 1720359/110 vs 1720363/98 | 1720532 vs 1720712 | 0/0 |
