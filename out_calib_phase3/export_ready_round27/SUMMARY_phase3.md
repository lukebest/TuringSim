# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 3

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |
| af01 | 850941 (426861/424080/1701) | 42001 (16800.4) | 17856.4 (1) | 511.614 / 1987.6 | 426861 / 424080 |
| d07 | 741244 (3364/737880/1564) | 35561 (14224.4) | 13300.8 (1) | 17.429 / 22.8 | 3364 / 737880 |
| ll17 | 1725639 (1724919/720/2799) | 48720 (19488.0) | 30992.0 (1) | 5577.047 / 10546.0 | 1724919 / 720 |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
| af01 | 635534/637437/12267/2683 | 848226.2 vs 846926.0 | 2813.5 vs 9336.5 | 423418/1382 vs 423420/9157 | 851973 vs 865574 | 11214/236263 |
| d07 | 469/1106854/12/12 | 737461.2 vs 701159.1 | 163.0 vs 15321.0 | 44/2 vs 45/15890 | 86 vs 32836 | 0/0 |
| ll17 | 2581220/1096/590/1 | 860362.0 vs 860363.0 | 199.8 vs 318.0 | 1720361/1 vs 1720363/98 | 1720364 vs 1720712 | 0/0 |
