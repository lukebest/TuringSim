# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 17424.0 (1) | 364.056 / 1569.2 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 14002.8 (1) | 17.424 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 23642.0 (1) | 1866.139 / 6972.8 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635531/642980/61788/13753 | 853760.8 vs 846926.0 | 13862.8 vs 9336.5 | 423418/6909 vs 423420/9157 | 874111 vs 865574 | 35951/241838 |
| d07 | 469/1119637/25655/25647 | 750242.8 vs 701159.1 | 25793.5 vs 15321.0 | 44/12854 vs 45/15890 | 51212 vs 32836 | 0/0 |
| ll17 | 2581041/1146/59281/107 | 860402.0 vs 860363.0 | 234.8 vs 318.0 | 1720360/57 vs 1720363/98 | 1720524 vs 1720712 | 112008/0 |
