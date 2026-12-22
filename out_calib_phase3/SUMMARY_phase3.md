# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 18698.4 (1) | 579.72 / 2410.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13528.0 (1) | 17.424 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 21503.856 (1) | 1455.193 / 2730.8 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635522/642606/58912/12920 | 846925.2 vs 846926.0 | 13029.5 vs 9336.5 | 423418/12920 vs 423420/9157 | 872621 vs 865574 | 47936/387949 |
| d07 | 469/1117930/22106/22098 | 737451.2 vs 701159.1 | 22246.8 vs 15321.0 | 44/22098 vs 45/15890 | 44387 vs 32836 | 0/0 |
| ll17 | 2581056/1146/59213/108 | 860362.0 vs 860363.0 | 239.5 vs 318.0 | 1720360/108 vs 1720363/98 | 1720524 vs 1720712 | 0/0 |
