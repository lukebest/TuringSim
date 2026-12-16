# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 17760.4 (1) | 465.74 / 1841.2 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13563.6 (1) | 17.43 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 22072.4 (1) | 1697.441 / 4792.4 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635528/642189/56316/12131 | 846925.2 vs 846926.0 | 12250.5 vs 9336.5 | 423418/12131 vs 423420/9157 | 870957 vs 865630 | 37616/278019 |
| d07 | 469/1117934/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44400 vs 32820 | 0/0 |
| ll17 | 2581079/1143/59226/90 | 860362.0 vs 860362.2 | 230.2 vs 316.2 | 1720360/90 vs 1720363/98 | 1720512 vs 1720552 | 2062/0 |
