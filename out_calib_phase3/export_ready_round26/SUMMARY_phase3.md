# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 16629.2 (1) | 445.609 / 1688.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13528.0 (1) | 17.424 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 21506.08 (1) | 1456.174 / 2716.0 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635526/642613/58912/12957 | 846925.2 vs 846926.0 | 13066.8 vs 9336.5 | 423419/12957 vs 423420/9157 | 872647 vs 865574 | 56479/293142 |
| d07 | 469/1117930/22106/22098 | 737451.2 vs 701159.1 | 22246.8 vs 15321.0 | 44/22098 vs 45/15890 | 44387 vs 32836 | 0/0 |
| ll17 | 2581060/1147/59209/110 | 860362.0 vs 860363.0 | 242.5 vs 318.0 | 1720360/110 vs 1720363/98 | 1720528 vs 1720712 | 0/0 |
