# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 1

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| d07 | 741244 (3364/737880/1564) | 35560 (14224.0) | 21857.2 (1) | 2048.726 / 7170.8 | 3364 / 737880 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| d07 | 581/1106844/0/0 | 737451.2 vs 700904.0 | 179.8 vs 162.2 | 41/0 vs 45/111230 | 1474930 vs 32820 | 45566/862806 |
