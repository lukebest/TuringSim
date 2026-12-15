# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42000 (16800.0) | 60000.0 (0) | 844.556 / 3860.8 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 13545.828 (1) | 17.367 / 22.8 | 3364 / 737880 |
| ll17 | 1725640 (1724920/720/2800) | 49000 (19600.0) | 22747.2 (1) | 1958.975 / 3590.8 | 1724920 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 632853/628515/48656/10178 | 812039.2 vs 846926.0 | 10298.0 vs 191.0 | 418060/10036 vs 423420/64007 | 850473 vs 865630 | 245004/1564952 |
| d07 | 468/1117936/22075/22070 | 737451.2 vs 700904.0 | 22218.0 vs 162.2 | 43/22070 vs 45/111230 | 44408 vs 32820 | 0/0 |
| ll17 | 2581069/1145/59195/92 | 860362.0 vs 860362.2 | 230.0 vs 239.2 | 1720359/92 vs 1720363/518 | 1720520 vs 1720552 | 20039/0 |
