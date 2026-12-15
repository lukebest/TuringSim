# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 20325.2 (1) | 671.988 / 3272.4 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13527.2 (1) | 17.431 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 25264.084 (1) | 2215.234 / 7450.0 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635523/642083/56317/11964 | 846925.5 vs 846926.0 | 12081.8 vs 9336.5 | 423420/11964 vs 423420/9157 | 870533 vs 865630 | 67658/317896 |
| d07 | 469/1117940/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 15325.9 | 44/22070 vs 45/15890 | 44424 vs 32820 | 0/0 |
| ll17 | 2581069/1145/59228/92 | 860362.0 vs 860362.2 | 229.8 vs 316.2 | 1720360/92 vs 1720363/98 | 1720520 vs 1720552 | 143244/51496 |
