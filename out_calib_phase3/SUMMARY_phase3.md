# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 18300.74 (1) | 359.34 / 1289.2 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13525.2 (1) | 16.932 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 24170.432 (1) | 2510.714 / 8858.4 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635508/642579/58912/12891 | 846925.2 vs 846926.0 | 12996.0 vs 9336.5 | 423417/12891 vs 423420/9157 | 872509 vs 865574 | 44365/272177 |
| d07 | 388/1117926/22106/22098 | 737451.2 vs 701159.1 | 22205.8 vs 15321.0 | 44/22098 vs 45/15890 | 44371 vs 32836 | 0/0 |
| ll17 | 2581044/1148/59402/109 | 860362.0 vs 860363.0 | 237.8 vs 318.0 | 1720359/109 vs 1720363/98 | 1720532 vs 1720712 | 194390/0 |
