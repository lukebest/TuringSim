# Static Parameter Config Diff (MoonSim vs Internal)

| Module | ESL Found | Matched | Diffs | Moon-only | ESL-only |
| --- | --- | ---: | ---: | ---: | ---: |
| 3dio | YES | 48 | 0 | 0 | 6 |
| sllc | YES | 1 | 0 | 34 | 80 |
| coc | YES | 28 | 0 | 6 | 80 |
| hha | YES | 31 | 0 | 11 | 80 |
| l2buffer | YES | 32 | 6 | 6 | 45 |
| daw | YES | 6 | 0 | 22 | 43 |
| hbm | YES | 46 | 1 | 16 | 80 |

## Diffs: l2buffer

| Key | MoonSim | Internal |
| --- | --- | --- |
| bank_schd_strategy | 0 | 0 #0: RR |
| l2_compression_enable | 0 | false #compression #modify with hha.conf |
| l2_pgrant_qos_wrr_ratio | 1:1 | 1:1 #wherever sent 3 pgrants to high QoS masters |
| sub_port_cnt_list | 1,2,1,2 | 1 2 1 2 |
| tx_dat_buf_capacity | 13 | 13 # 12 + 10 |
| tx_rsp_buf_capacity | 2 | 2 #for bufferless backpress rsp |

## Diffs: hbm

| Key | MoonSim | Internal |
| --- | --- | --- |
| STATE_LOG | 0 | 1 |
